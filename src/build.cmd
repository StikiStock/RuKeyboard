@echo off
cd /d "%~dp0"
setlocal
set "name=RuKeyboard"
set "flags="
if /i "%~1"=="test" (
    set "name=RuKeyboardTest"
    set "flags=-DRK_TEST"
)
if exist "..\native\out\pins.h" set "flags=%flags% -DRK_BUNDLE_NATIVE"
zig rc %flags% /fo app.res app.rc || exit /b 1
zig cc %flags% -target x86_64-windows-gnu -Oz -s -Wl,--subsystem,windows -municode -DUNICODE -D_UNICODE keyboard.c features.c selection.c speech.c external.c dictionary.c russian.c phonetics.c popup.c app.res -lole32 -loleaut32 -lgdi32 -luser32 -lshell32 -ladvapi32 -lcomctl32 -ldwmapi -lwinmm -lmsi -lbcrypt -o %name%.exe
