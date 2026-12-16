@echo off
cd /d "%~dp0"
zig rc /fo app.res app.rc || exit /b 1
zig cc -target x86_64-windows-gnu -Oz -s -Wl,--subsystem,windows -municode -DUNICODE -D_UNICODE keyboard.c app.res -lgdi32 -luser32 -lshell32 -ladvapi32 -lcomctl32 -ldwmapi -lwinmm -o RuKeyboard.exe
