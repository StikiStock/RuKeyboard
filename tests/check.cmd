@echo off
setlocal
cd /d "%~dp0.."
zig cc -target x86_64-windows-gnu -Oz -DUNICODE -D_UNICODE tests\speech.c src\winvoice.c -lwinmm -lole32 -lshcore -lapi-ms-win-core-winrt-l1-1-0 -lapi-ms-win-core-winrt-string-l1-1-0 -o tests\speech.exe || exit /b 1
tests\speech.exe || exit /b 1
zig cc -target x86_64-windows-gnu -Oz -DUNICODE -D_UNICODE tests\winvoice.c src\speech.c -lwinmm -lole32 -lshcore -lapi-ms-win-core-winrt-l1-1-0 -lapi-ms-win-core-winrt-string-l1-1-0 -o tests\winvoice.exe || exit /b 1
tests\winvoice.exe || exit /b 1
zig cc -target x86_64-windows-gnu -Oz -DUNICODE -D_UNICODE tests\cards.c src\russian.c -luser32 -lgdi32 -o tests\cards.exe || exit /b 1
tests\cards.exe || exit /b 1
zig cc -target x86_64-windows-gnu -Oz -DUNICODE -D_UNICODE tests\selection.c -lole32 -loleaut32 -luser32 -o tests\selection.exe || exit /b 1
tests\selection.exe || exit /b 1
zig cc -target x86_64-windows-gnu -Oz -municode -DUNICODE -D_UNICODE tests\lookup.c src\dictionary.c src\russian.c -luser32 -o tests\lookup.exe || exit /b 1
tests\lookup.exe data\RuKeyboard.dict || exit /b 1
if exist src\RuKeyboard.dict tests\lookup.exe src\RuKeyboard.dict full
