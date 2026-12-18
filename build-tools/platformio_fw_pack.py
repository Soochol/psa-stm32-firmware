Import("env")
import os
import re
import subprocess
import sys

# After every application build, next to firmware.bin:
#   STMFW.BIN            update image (header + firmware.bin) for the SD card / OTA
#   full_0x08000000.bin  bootloader + application, for a wired flash at 0x08000000
# and a custom target, `pio run -e <env> -t upload_full` ("Upload Full" under
# Custom in the VS Code PlatformIO sidebar), that flashes the second one.
# Format and layout: Shared/fw_image.h, build-tools/fw_pack.py.
PROJECT_DIR = env.subst("$PROJECT_DIR")
sys.path.insert(0, os.path.join(PROJECT_DIR, "build-tools"))
import fw_pack  # noqa: E402

BOOT_ENV = "stm32_bootloader"
FULL_NAME = "full_0x08000000.bin"


def _version():
    # STM_FW_VERSION as User/Edit/inc/version.h builds it for this env.
    path = os.path.join(PROJECT_DIR, "User", "Edit", "inc", "version.h")
    base = re.search(r'#define\s+STM_FW_BASE_VERSION\s+"([^"]*)"', open(path).read()).group(1)
    flags = " ".join(str(f) for f in env.get("BUILD_FLAGS", []))
    if "PSA_SENSOR_ONLY=1" in flags:
        return base + "-so"
    if "PSA_PSU=1" in flags and "PSA_FAST_SENSORS=1" in flags:
        return base + "-psu-fs"
    if "PSA_FAST_SENSORS=1" in flags:
        return base + "-fs"
    if "PSA_PSU=1" in flags:
        return base + "-psu"
    return base


def _app_bin():
    return env.subst("$BUILD_DIR/${PROGNAME}.bin")


def _full_path():
    return os.path.join(env.subst("$BUILD_DIR"), FULL_NAME)


def _bootloader_bin():
    # A separate PlatformIO run, so the bootloader is built with its own env
    # (linker script, ffconf.h, flags). Incremental: about a second when
    # nothing in it changed, and always current when something did.
    cmd = [env.subst("$PYTHONEXE"), "-m", "platformio", "run", "-e", BOOT_ENV, "-d", PROJECT_DIR]
    print(f"Building {BOOT_ENV} for {FULL_NAME} ...")
    out = subprocess.run(cmd, capture_output=True, text=True)
    if out.returncode != 0:
        sys.stderr.write(out.stdout[-4000:] + out.stderr[-4000:])
        raise RuntimeError(f"{BOOT_ENV} build failed")
    return os.path.join(env.subst("$PROJECT_BUILD_DIR"), BOOT_ENV, "firmware.bin")


def _write_images():
    with open(_app_bin(), "rb") as f:
        app = f.read()
    update = os.path.join(env.subst("$BUILD_DIR"), "STMFW.BIN")
    with open(update, "wb") as f:
        f.write(fw_pack.pack(app, _version()))
    print(f"Update image: {update}")
    with open(_bootloader_bin(), "rb") as f:
        full = fw_pack.merge(f.read(), app)
    with open(_full_path(), "wb") as f:
        f.write(full)
    print(f"Full image:   {_full_path()} ({len(full)} B, flash at 0x08000000)")


def _on_bin(source, target, env):
    _write_images()


def _openocd_cmd():
    # The arguments PlatformIO's own `upload` uses (interface, target, speed),
    # with its program command pointed at the full image and 0x08000000.
    flags = [str(f) for f in env.get("UPLOADERFLAGS", [])]
    if not any(f.startswith("program ") for f in flags):
        raise RuntimeError("upload_full needs upload_protocol = stlink (OpenOCD)")
    flags = [f"program {{{_full_path()}}} 0x08000000 verify reset; shutdown;"
             if f.startswith("program ") else f for f in flags]
    pkg = env.PioPlatform().get_package_dir("tool-openocd")
    exe = os.path.join(pkg, "bin", "openocd.exe" if os.name == "nt" else "openocd")
    return [exe] + flags


def _upload_full(source, target, env):
    # firmware.bin may be up to date while the bootloader is not (the post
    # action above only runs when firmware.bin is relinked), so rebuild both.
    _write_images()
    cmd = _openocd_cmd()
    print(f"Uploading {FULL_NAME} (bootloader + application) at 0x08000000")
    if os.environ.get("PSA_UPLOAD_FULL_PRINT"):
        print(cmd)          # check the command without a board attached
        return 0
    return subprocess.run(cmd).returncode


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", _on_bin)
env.AddCustomTarget(
    name="upload_full",
    dependencies="$BUILD_DIR/${PROGNAME}.bin",
    actions=[_upload_full],
    title="Upload Full",
    description="Bootloader + application at 0x08000000 (first flash of a board, or any time)",
    always_build=True,
)
