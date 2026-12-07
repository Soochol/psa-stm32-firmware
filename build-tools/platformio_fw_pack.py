Import("env")
import os
import re
import sys

# Write STMFW.BIN (update image: header + firmware.bin) next to firmware.bin
# after every application build. Format: Shared/fw_image.h, build-tools/fw_pack.py.
sys.path.insert(0, os.path.join(env.subst("$PROJECT_DIR"), "build-tools"))
import fw_pack  # noqa: E402


def _version():
    # STM_FW_VERSION as User/Edit/inc/version.h builds it for this env.
    path = os.path.join(env.subst("$PROJECT_DIR"), "User", "Edit", "inc", "version.h")
    base = re.search(r'#define\s+STM_FW_BASE_VERSION\s+"([^"]*)"', open(path).read()).group(1)
    flags = " ".join(str(f) for f in env.get("BUILD_FLAGS", []))
    if "PSA_SENSOR_ONLY=1" in flags:
        return base + "-so"
    if "PSA_FAST_SENSORS=1" in flags:
        return base + "-fs"
    return base


def _pack(source, target, env):
    app_bin = target[0].get_abspath()
    out = os.path.join(os.path.dirname(app_bin), "STMFW.BIN")
    with open(app_bin, "rb") as f:
        data = fw_pack.pack(f.read(), _version())
    with open(out, "wb") as f:
        f.write(data)
    print(f"Update image: {out} ({len(data)} B)")


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", _pack)
