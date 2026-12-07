@echo off
echo Building firmware...
pio run -e stm32_debug
if %errorlevel% neq 0 (
    echo Build failed!
    exit /b %errorlevel%
)

echo.
echo Uploading firmware (application, sector 1+; the bootloader must already be on the board)...
C:\Users\bless\.platformio\packages\tool-openocd\bin\openocd.exe -f interface/stlink.cfg -f target/stm32h7x.cfg -c "program .pio/build/stm32_debug/firmware.bin 0x08020000 reset exit"

echo.
echo Upload complete!
