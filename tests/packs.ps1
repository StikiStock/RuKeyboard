param([string]$LiveRoot)
# Exercise the exact embedded installer with a local substitute for HTTP.
$ErrorActionPreference='Stop'
$script=Get-Content -Raw -LiteralPath "$PSScriptRoot\..\src\packs.ps1"
if (!$LiveRoot) { $script=$script.Replace('if ($_.Exception.Message -eq ''cancel'')', '[Console]::Error.WriteLine($_.ToString() + $_.ScriptStackTrace); if ($_.Exception.Message -eq ''cancel'')') }
if ($script.Contains('"')) { throw 'Unsafe command quoting' }
function Run-Pack([int]$index,[int]$check,[int]$expected) {
    Write-Host "Testing pack $index check=$check expected=$expected"
    $psi=New-Object Diagnostics.ProcessStartInfo
    $psi.FileName="$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe"
    $psi.WorkingDirectory=$dir.FullName
    $psi.UseShellExecute=$false
    $psi.Arguments='-NoProfile -NonInteractive -Command "' + '$pack=' + $index + ';$checkOnly=' + $check + ';' + [Environment]::NewLine + $script + '"'
    $proc=[Diagnostics.Process]::Start($psi)
    $proc.WaitForExit()
    # The native dialog removes the helper's progress file after each run.
    [IO.File]::Delete((Join-Path $dir.FullName ("rkpack-" + $proc.Id + ".progress")))
    if ($proc.ExitCode -ne $expected) { throw "Pack $index returned $($proc.ExitCode), expected $expected" }
}
if ($LiveRoot) {
    # Install via the same Windows PowerShell command line used in the EXE.
    $dir=New-Item -ItemType Directory -Path $LiveRoot
    foreach ($i in 0..2) {
        Run-Pack $i 0 0
        Run-Pack $i 1 5
    }
    foreach ($file in 'RuKeyboard.dict','RuKeyboard.fa.dict','RuKeyboard.dict.licenses/LICENSE.txt','RuKeyboard.fa.dict.licenses/PERSIAN.txt','TinyVoca/VOICE-NOTICE.txt') {
        if (!(Test-Path -LiteralPath (Join-Path $dir.FullName $file))) { throw $file }
    }
    exit 0
}
$dir=New-Item -ItemType Directory -Path (Join-Path $env:TEMP ([guid]::NewGuid().ToString()))
try {
    $fixture=Join-Path $dir.FullName 'source'
    $null=New-Item -ItemType Directory -Path $fixture
    $items=@('RuKeyboard.dict','RuKeyboard.fa.dict','TinyVoca')
    $names=@('RuKeyboard-dictionary-en.zip','RuKeyboard-dictionary-fa.zip','RuKeyboard-voices.zip')
    $hashes=foreach ($i in 0..2) {
        $item=Join-Path $fixture $items[$i]
        if ($i -lt 2) { [IO.File]::WriteAllText($item,('RUKDICT'+($i+1))) }
        else {
            $null=New-Item -ItemType Directory -Path "$item\model" -Force
            foreach ($part in 'python.exe','msvcp140.dll','msvcp140_1.dll','vcruntime140.dll','vcruntime140_1.dll','worker.py','model/model.onnx','model/omograph.onnx','model/model.json') {
                [IO.File]::WriteAllText((Join-Path $item $part),'test')
            }
        }
        $zip=Join-Path $fixture $names[$i]
        Compress-Archive -LiteralPath $item -DestinationPath $zip
        (Get-FileHash $zip).Hash + '  ' + $names[$i]
    }
    $pins=[regex]::Matches($script,'[0-9a-f]{64}')
    if ($pins.Count -ne 3) { throw 'Expected three embedded pins' }
    foreach ($i in 0..2) { $script=$script.Replace($pins[$i].Value,$hashes[$i].Substring(0,64)) }
    $mock=@'
function FetchPack($client,$url,$out,$limit) {
    [IO.File]::Copy((Join-Path $root ('source/'+$url.Split('/')[-1])),$out)
}
'@
    $script=$script.Replace('function InstallPack',($mock + [Environment]::NewLine + 'function InstallPack'))
    foreach ($i in 0..2) {
        Run-Pack $i 0 0
        if (!(Test-Path (Join-Path $dir.FullName $items[$i]))) { throw 'Missing installation' }
        Run-Pack $i 1 5
    }
    Run-Pack 0 0 0
    Add-Content -Path "$fixture\RuKeyboard-dictionary-fa.zip" -Value 'bad'
    Run-Pack 1 0 7
    if ([IO.File]::ReadAllText("$dir\RuKeyboard.fa.dict") -ne 'RUKDICT2') { throw 'Corrupt replacement' }
    Remove-Item "$dir/RuKeyboard.dict.sha256"
    Run-Pack 0 1 6
    Run-Pack 2 0 0
    Add-Content -Path "$fixture/RuKeyboard-voices.zip" -Value 'bad'
    Run-Pack 2 0 7
    if (!(Test-Path "$dir/TinyVoca/python.exe")) { throw 'Damaged existing voices' }
} finally { Remove-Item -LiteralPath $dir.FullName -Recurse -Force }
