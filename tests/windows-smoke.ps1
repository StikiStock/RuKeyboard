# Run in a clean runner with the test executable and its own INI.
$ErrorActionPreference = 'Stop'
Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class KeyboardWindow {
    [DllImport("user32.dll", CharSet=CharSet.Unicode)]
    public static extern IntPtr FindWindow(string cls, string title);
    [DllImport("user32.dll")]
    public static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint pid);
    [DllImport("user32.dll")]
    public static extern bool IsWindowVisible(IntPtr hwnd);
    [DllImport("user32.dll")]
    public static extern IntPtr GetDlgItem(IntPtr hwnd, int id);
    [DllImport("user32.dll")]
    public static extern IntPtr SendMessage(IntPtr hwnd, uint msg, IntPtr wp, IntPtr lp);
    [DllImport("user32.dll")]
    public static extern bool PostMessage(IntPtr hwnd, uint msg, IntPtr wp, IntPtr lp);
}
'@

$dir = New-Item -ItemType Directory -Path (Join-Path $env:TEMP ([guid]::NewGuid().ToString()))
$exe = Join-Path $dir.FullName 'RuKeyboardTest.exe'
$ini = Join-Path $dir.FullName 'RuKeyboardTest.ini'
$run = 'HKCU:\Software\RuKeyboardTest\MockRun'
$name = 'RuKeyboardTest'
Copy-Item "$PSScriptRoot\..\src\RuKeyboardTest.exe" $exe
function Get-TestStartup {
    (Get-ItemProperty -Path $run -ErrorAction SilentlyContinue).$name
}
function Test-KeyboardClose([bool]$hide, [string]$expected) {
    $app = Start-Process $exe -PassThru
    try {
        $deadline = [DateTime]::UtcNow.AddSeconds(15)
        do {
            Start-Sleep -Milliseconds 100
            if ($app.HasExited) { throw 'Test keyboard exited during startup' }
            $window = [KeyboardWindow]::FindWindow('RuKeyboardTest.Floating.1', $name)
            [uint32]$owner = 0
            [void][KeyboardWindow]::GetWindowThreadProcessId($window, [ref]$owner)
            if ($owner -eq $app.Id -and [KeyboardWindow]::IsWindowVisible($window)) { break }
            if ([DateTime]::UtcNow -gt $deadline) { throw 'Test keyboard did not appear' }
        } while ($true)
        if ([string](Get-TestStartup) -ne $expected) { throw 'Unexpected startup command' }
        if (![KeyboardWindow]::PostMessage($window, 0x10, 0, 0)) { throw 'Cannot send WM_CLOSE' }
        if ($hide) {
            for ($i=0; $i -lt 50 -and [KeyboardWindow]::IsWindowVisible($window); $i++) {
                Start-Sleep -Milliseconds 100
            }
            if ([KeyboardWindow]::IsWindowVisible($window) -or $app.HasExited) { throw 'Close should hide' }
            if (![KeyboardWindow]::PostMessage($window, 0x16, 1, 0)) { throw 'Cannot end test session' }
        }
        if (!$app.WaitForExit(10000) -or $app.ExitCode -ne 0) { throw 'Test keyboard failed to exit cleanly' }
    } finally {
        if (!$app.HasExited) { $app.Kill() }
        $app.Dispose()
    }
}
if ($null -ne (Get-TestStartup)) { throw 'Use a clean test profile' }
try {
    Test-KeyboardClose $true ('"' + $exe + '" /tray')
    Remove-ItemProperty -Path $run -Name $name
    Test-KeyboardClose $true ''
    Set-Content -Path $ini -Value "[Keyboard]`r`nVersion=1`r`nHideOnClose=0" -Encoding ascii
    Test-KeyboardClose $false ''
    Remove-Item $ini
    Set-ItemProperty -Path $run -Name $name -Value 'other copy'
    Test-KeyboardClose $true 'other copy'
    $app=Start-Process $exe -ArgumentList '/welcome' -PassThru
    try {
        $deadline=[DateTime]::UtcNow.AddSeconds(15)
        do {
            Start-Sleep -Milliseconds 100
            $h=[KeyboardWindow]::FindWindow('#32770','Welcome to RuKeyboard')
            if ([DateTime]::UtcNow -gt $deadline) { throw 'No welcome screen' }
        } until ($h -and [KeyboardWindow]::IsWindowVisible($h))
        function Click-Control([int]$id) {
            $button=[KeyboardWindow]::GetDlgItem($h,$id)
            if (!$button -or ![KeyboardWindow]::IsWindowVisible($button)) { throw "Invisible control $id" }
            [void][KeyboardWindow]::SendMessage($button,0xf5,0,0)
        }
        [void][KeyboardWindow]::SendMessage([KeyboardWindow]::GetDlgItem($h,802),0x14e,1,0)
        Click-Control 807
        Click-Control 1
        Click-Control 808
        Click-Control 1
        [void][KeyboardWindow]::SendMessage([KeyboardWindow]::GetDlgItem($h,803),0x14e,1,0)
        Click-Control 1
        Click-Control 811
        Click-Control 812
        [void][KeyboardWindow]::PostMessage($h,0x111,1,0)
        Start-Sleep -Milliseconds 1000
        if ([KeyboardWindow]::IsWindowVisible($h) -or $app.HasExited) { throw 'Setup did not finish' }
        $contents=Get-Content -LiteralPath $ini -Raw
        foreach ($setting in 'Language=1','Backend=1','Remember=1','Enabled=1') {
            if (!$contents.Contains($setting)) { throw "Missing $setting in $contents" }
        }
        $window=[KeyboardWindow]::FindWindow('RuKeyboardTest.Floating.1',$name)
        [void][KeyboardWindow]::PostMessage($window,0x16,1,0)
        if (!$app.WaitForExit(5000)) { throw 'Setup shutdown failed' }
    } finally {
        if (!$app.HasExited) { $app.Kill() }
        $app.Dispose()
    }
} finally {
    Remove-ItemProperty -Path $run -Name $name -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $dir.FullName -Recurse -Force
}
