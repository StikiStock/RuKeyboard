# Only in the isolated hosted Windows job. No desktop key events are generated.
$ErrorActionPreference='Stop'
if ($env:RUNNER_ENVIRONMENT -ne 'github-hosted') { throw 'Disposable runner only' }
$dir=(New-Item -ItemType Directory -Path (Join-Path $env:TEMP ([guid]::NewGuid().ToString()))).FullName
Copy-Item src/RuKeyboardTest.exe,native/out/RuBind.msi,maintenance.exe $dir
Set-Content -Encoding ascii "$dir/RuKeyboardTest.ini" "[Keyboard]`r`nVersion=1`r`nInputEngine=1`r`nNativePreset=1`r`nHideOnClose=1"
& "$dir/maintenance.exe" install
if ($LASTEXITCODE) { throw 'App install path failed' }
try {
    $app=Start-Process "$dir/RuKeyboardTest.exe" -PassThru
    try {
        if (!$app.WaitForInputIdle(10000)) { throw 'App startup failed' }
        Start-Sleep -Milliseconds 500
        ./foreground.exe
        if ($LASTEXITCODE) { throw 'Failed to switch the focused control' }
    } finally {
        if (!$app.HasExited) { $app.Kill(); $app.WaitForExit() }
        $app.Dispose()
    }
} finally {
    & "$dir/maintenance.exe" remove
    if ($LASTEXITCODE) { throw 'App removal path failed' }
    Remove-Item -Recurse -Force $dir
}
