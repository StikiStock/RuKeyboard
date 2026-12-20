@echo off
setlocal
cd /d "%~dp0.."
zig cc -target x86_64-windows-gnu -Oz -DUNICODE -D_UNICODE tests\input.c src\features.c src\selection.c src\speech.c src\external.c src\dictionary.c src\russian.c src\popup.c src\phonetics.c -lole32 -loleaut32 -lgdi32 -luser32 -lshell32 -ladvapi32 -lcomctl32 -ldwmapi -lwinmm -o tests\input.exe || exit /b 1
tests\input.exe || exit /b 1
zig cc -target x86_64-windows-gnu -Oz tests\layout.c -o tests\layout.exe || exit /b 1
tests\layout.exe || exit /b 1
zig cc -target x86_64-windows-gnu -Oz -DUNICODE -D_UNICODE tests\speech.c src\external.c -lwinmm -lole32 -o tests\speech.exe || exit /b 1
tests\speech.exe || exit /b 1
zig cc -target x86_64-windows-gnu -Oz -DUNICODE -D_UNICODE tests\external.c src\speech.c -lwinmm -lole32 -o tests\external.exe || exit /b 1
tests\external.exe || exit /b 1
zig cc -target x86_64-windows-gnu -Oz -DUNICODE -D_UNICODE tests\cards.c src\russian.c src\phonetics.c -luser32 -lgdi32 -o tests\cards.exe || exit /b 1
tests\cards.exe || exit /b 1
zig cc -target x86_64-windows-gnu -Oz -DUNICODE -D_UNICODE tests\selection.c -lole32 -loleaut32 -luser32 -o tests\selection.exe || exit /b 1
tests\selection.exe || exit /b 1
zig cc -target x86_64-windows-gnu -Oz -municode -DUNICODE -D_UNICODE tests\lookup.c src\dictionary.c src\russian.c -luser32 -o tests\lookup.exe || exit /b 1
tests\lookup.exe data\RuKeyboard.dict || exit /b 1
if exist src\RuKeyboard.dict tests\lookup.exe src\RuKeyboard.dict full
