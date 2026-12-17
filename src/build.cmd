@echo off
cd /d "%~dp0"
zig rc /fo app.res app.rc || exit /b 1
zig cc -target x86_64-windows-gnu -Oz -s -Wl,--subsystem,windows -municode -DUNICODE -D_UNICODE keyboard.c features.c selection.c speech.c winvoice.c dictionary.c russian.c popup.c app.res -lole32 -lshcore -lapi-ms-win-core-winrt-l1-1-0 -lapi-ms-win-core-winrt-string-l1-1-0 -loleaut32 -lgdi32 -luser32 -lshell32 -ladvapi32 -lcomctl32 -ldwmapi -lwinmm -o RuKeyboard-Experimental.exe
