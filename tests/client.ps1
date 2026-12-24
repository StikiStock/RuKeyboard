# Exercise the compiled settings resource and collect comparative observations
# on one disposable runner. The timing sample isn't a latency benchmark.
$ErrorActionPreference = 'Stop'
if ($env:RUNNER_ENVIRONMENT -ne 'github-hosted') { throw 'Disposable runner only' }
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class Client {
    [DllImport("user32.dll",CharSet=CharSet.Unicode)]
    public static extern IntPtr FindWindow(string cls,string title);
    [DllImport("user32.dll")]
    public static extern bool IsWindowVisible(IntPtr hwnd);
    [DllImport("user32.dll")]
    public static extern IntPtr GetDlgItem(IntPtr hwnd,int id);
    [DllImport("user32.dll")]
    public static extern IntPtr SendMessage(IntPtr hwnd,uint msg,IntPtr wp,IntPtr lp);
    [DllImport("user32.dll")]
    public static extern bool PostMessage(IntPtr hwnd,uint msg,IntPtr wp,IntPtr lp);
    [DllImport("user32.dll")]
    public static extern bool GetWindowRect(IntPtr hwnd,out Rect r);
    [DllImport("user32.dll")]
    public static extern bool PrintWindow(IntPtr hwnd,IntPtr dc,uint flags);
    public struct Rect { public int l,t,r,b; }
}
'@
$out = (New-Item -ItemType Directory -Force observations).FullName
function Wait-Client([string]$class,[string]$title) {
    $end=[DateTime]::UtcNow.AddSeconds(12)
    do {
        $h=[Client]::FindWindow($class,$title)
        if ($h -and [Client]::IsWindowVisible($h)) { return $h }
        Start-Sleep -Milliseconds 15
    } until ([DateTime]::UtcNow -gt $end)
    throw "No visible $title"
}
function Save-Dialog([IntPtr]$h,[string]$file) {
    Start-Sleep -Milliseconds 300
    $r=New-Object Client+Rect
    if (![Client]::GetWindowRect($h,[ref]$r)) { throw 'No bounds' }
    $bitmap=[Drawing.Bitmap]::new($r.r-$r.l,$r.b-$r.t)
    $g=[Drawing.Graphics]::FromImage($bitmap)
    $dc=$g.GetHdc()
    try {
        if (![Client]::PrintWindow($h,$dc,2)) { throw 'Capture failed' }
    } finally { $g.ReleaseHdc($dc); $g.Dispose() }
    $bitmap.Save("$out/$file.png",[Drawing.Imaging.ImageFormat]::Png)
    $bitmap.Dispose()
}
function Stop-Client($app,$window) {
    if ($window) { [void][Client]::PostMessage($window,0x16,1,0) }
    if (!$app.WaitForExit(3000)) { $app.Kill(); throw 'Shutdown timed out' }
    if ($app.ExitCode) { throw "Application failure $($app.ExitCode)" }
    $app.Dispose()
}

$dir=(New-Item -ItemType Directory -Path (Join-Path $env:TEMP ([guid]::NewGuid().ToString()))).FullName
Copy-Item src/RuKeyboardTest.exe,src/RuKeyboard.exe,native/out/RuBind.msi $dir
$fixture="[Keyboard]`r`nVersion=1`r`nHideOnClose=1`r`nPhonetic=1`r`nTheme=2`r`nKeepSentinel=1"
$ini="$dir/RuKeyboardTest.ini"
Set-Content -Path $ini -Value $fixture -Encoding ascii
$app=Start-Process "$dir/RuKeyboardTest.exe" -ArgumentList '/keyboard' -PassThru
try {
    $window=Wait-Client 'RuKeyboardTest.Floating.1' 'RuKeyboardTest'
    $h=Wait-Client '#32770' 'RuKeyboardTest settings'
    $engine=[Client]::GetDlgItem($h,243)
    if ([Client]::SendMessage($engine,0x147,0,0).ToInt32() -ne 0) { throw '2.x migration selected native' }
    if (![Client]::IsWindowVisible([Client]::GetDlgItem($h,238))) { throw 'Editor missing' }
    Save-Dialog $h 'portable-settings'
    [void][Client]::SendMessage($engine,0x14e,1,0)
    [void][Client]::SendMessage($h,0x111,65779,$engine)
    if ([Client]::IsWindowVisible([Client]::GetDlgItem($h,238)) -or
        ![Client]::IsWindowVisible([Client]::GetDlgItem($h,246))) { throw 'Wrong backend controls' }
    Save-Dialog $h 'native-settings'
    [void][Client]::SendMessage($h,0x111,2,0)
    if ((Get-Content $ini -Raw) -notmatch 'KeepSentinel=1' -or
        (Get-Content $ini -Raw) -match 'InputEngine=1') { throw 'Cancel altered profile' }
} finally { Stop-Client $app $window }

$zip="$dir/baseline.zip"
curl.exe -fsSL --retry 2 --max-time 120 'https://github.com/StikiStock/RuKeyboard/releases/download/v2.0.3/RuKeyboard-windows-x64.zip' -o $zip
if ($LASTEXITCODE -or (Get-FileHash $zip).Hash -ne '00892856d7af9aee1b39bf916fd7a47b02b3152266f43f3f1732e859898ffb33') { throw 'Baseline verification failed' }
$archive=[IO.Compression.ZipFile]::OpenRead($zip)
[IO.Compression.ZipFileExtensions]::ExtractToFile($archive.GetEntry('RuKeyboard.exe'),"$dir/baseline.exe")
$archive.Dispose()
foreach ($variant in 'baseline','portable','native') {
    $exe=if ($variant -eq 'baseline') { 'baseline.exe' } else { 'RuKeyboard.exe' }
    $engine=[int]($variant -eq 'native')
    Set-Content -Path "$dir/RuKeyboard.ini" -Value "$fixture`r`nInputEngine=$engine" -Encoding ascii
    $watch=[Diagnostics.Stopwatch]::StartNew()
    $app=Start-Process "$dir/$exe" -PassThru
    $window=0
    try {
        $window=Wait-Client 'RuKeyboard.Floating.1' 'RuKeyboard'
        $visible=$watch.ElapsedMilliseconds
        Start-Sleep -Seconds 1
        $app.Refresh()
        $cpu=$app.TotalProcessorTime
        Start-Sleep -Seconds 5
        $app.Refresh()
        $metric=[ordered]@{ variant=$variant; firstVisibleMs=$visible; idleCpuMs=($app.TotalProcessorTime-$cpu).TotalMilliseconds; privateBytes=$app.PrivateMemorySize64 }
        $metric | ConvertTo-Json -Compress | Tee-Object -FilePath "$out/performance.jsonl" -Append
    } finally { Stop-Client $app $window }
}
Remove-Item $dir -Recurse -Force
