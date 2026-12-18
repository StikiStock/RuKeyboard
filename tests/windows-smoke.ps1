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
    public static extern bool PostMessage(IntPtr hwnd, uint msg, IntPtr wp, IntPtr lp);
}
'@
$app = Start-Process "$PSScriptRoot\..\src\RuKeyboardTest.exe" -PassThru
try {
    $deadline = [DateTime]::UtcNow.AddSeconds(15)
    do {
        Start-Sleep -Milliseconds 100
        if ($app.HasExited) { throw 'Test keyboard exited during startup' }
        $window = [KeyboardWindow]::FindWindow('RuKeyboardTest.Floating.1', 'RuKeyboardTest')
        [uint32]$owner = 0
        [void][KeyboardWindow]::GetWindowThreadProcessId($window, [ref]$owner)
        if ($owner -eq $app.Id -and [KeyboardWindow]::IsWindowVisible($window)) { break }
        if ([DateTime]::UtcNow -gt $deadline) { throw 'Test keyboard did not appear' }
    } while ($true)
    if (![KeyboardWindow]::PostMessage($window, 0x10, 0, 0)) { throw 'Cannot send WM_CLOSE' }
    if (!$app.WaitForExit(10000) -or $app.ExitCode -ne 0) { throw 'Test keyboard failed to exit cleanly' }
} finally {
    if (!$app.HasExited) { $app.Kill() }
    $app.Dispose()
}
