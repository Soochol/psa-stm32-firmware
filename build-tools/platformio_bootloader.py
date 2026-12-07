Import("env")
import os

# Sources for env:stm32_bootloader. Only what the bootloader needs: its own
# code, the shared image format, startup/SystemInit, the HAL (unused parts are
# dropped by --gc-sections) and FatFs' ff.c, which picks up Bootloader/Inc/ffconf.h.
sources = [
    ("Bootloader/Src", ["+<*.c>"]),
    ("Shared", ["+<*.c>"]),
    ("Core/Startup", ["+<*.s>"]),
    ("Core/Src", ["-<*>", "+<system_stm32h7xx.c>"]),
    ("Drivers/STM32H7xx_HAL_Driver/Src", ["+<*.c>"]),
    ("Middlewares/Third_Party/FatFs/src", ["-<*>", "+<ff.c>"]),
]

for src_dir, src_filter in sources:
    env.BuildSources(
        os.path.join("$BUILD_DIR", src_dir),
        os.path.join("$PROJECT_DIR", src_dir),
        src_filter=src_filter,
    )
