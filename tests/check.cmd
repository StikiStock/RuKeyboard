@echo off
setlocal
cd /d "%~dp0.."
zig cc -target x86_64-windows-gnu -Oz -municode -DUNICODE -D_UNICODE tests\lookup.c src\dictionary.c src\russian.c -luser32 -o tests\lookup.exe || exit /b 1
tests\lookup.exe data\RuKeyboard.dict || exit /b 1
if exist src\RuKeyboard.dict tests\lookup.exe src\RuKeyboard.dict full
