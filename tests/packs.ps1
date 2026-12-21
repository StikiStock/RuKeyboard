# Exercise the exact embedded installer with a local substitute for HTTP.
$ErrorActionPreference='Stop'
$script=Get-Content -Raw -LiteralPath "$PSScriptRoot\..\src\packs.ps1"
$script=$script.Replace('if ($_.Exception.Message -eq ''cancel'')', '[Console]::Error.WriteLine($_.ToString() + $_.ScriptStackTrace); if ($_.Exception.Message -eq ''cancel'')')
if ($script.Contains('"')) { throw 'Unsafe command quoting' }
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
            foreach ($part in 'python.exe','worker.py','model/model.onnx','model/omograph.onnx','model/model.json') {
                [IO.File]::WriteAllText((Join-Path $item $part),'test')
            }
        }
        $zip=Join-Path $fixture $names[$i]
        Compress-Archive -LiteralPath $item -DestinationPath $zip
        (Get-FileHash $zip).Hash + '  ' + $names[$i]
    }
    [IO.File]::WriteAllLines("$fixture\checksums.txt",[string[]]$hashes)
    $original=$script
    $mock=@'
function FetchPack($client,$url,$out,$limit) {
    [IO.File]::Copy((Join-Path $root ('source/'+$url.Split('/')[-1])),$out)
}
'@
    $script=$script.Replace('function InstallPack',($mock + [Environment]::NewLine + 'function InstallPack'))
    function Run-Pack([int]$index,[int]$check,[int]$expected) {
        Write-Host "Testing pack $index check=$check expected=$expected"
        $psi=New-Object Diagnostics.ProcessStartInfo
        $psi.FileName="$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe"
        $psi.WorkingDirectory=$dir.FullName
        $psi.UseShellExecute=$false
        $psi.Arguments='-NoProfile -NonInteractive -Command "' + '$pack=' + $index + ';$checkOnly=' + $check + ';' + [Environment]::NewLine + $script + '"'
        $proc=[Diagnostics.Process]::Start($psi)
        $proc.WaitForExit()
        if ($proc.ExitCode -ne $expected) { throw "Pack $index returned $($proc.ExitCode), expected $expected" }
    }
    foreach ($i in 0..2) {
        Run-Pack $i 0 0
        if (!(Test-Path (Join-Path $dir.FullName $items[$i]))) { throw 'Missing installation' }
        Run-Pack $i 1 5
    }
    Run-Pack 0 0 0
    Add-Content -Path "$fixture\RuKeyboard-dictionary-fa.zip" -Value 'bad'
    Run-Pack 1 0 7
    if ([IO.File]::ReadAllText("$dir\RuKeyboard.fa.dict") -ne 'RUKDICT2') { throw 'Corrupt replacement' }
    # The English release is byte-identical to the pinned v1.6 pack.
    # Test the real HTTP client and redirects before v2 has a public manifest.
    $script=$original.Replace('FetchPack $client ($base+''checksums.txt'') $manifest 64KB',
        '[IO.File]::WriteAllText($manifest,''e119ff55358a4aa0464e453963132ed801c72912f70651d20a2318bb4ef2cc53  RuKeyboard-dictionary-en.zip'')')
    $script=$script.Replace('($base+$archive)',"'https://github.com/StikiStock/RuKeyboard/releases/download/v1.6.0/RuKeyboard-dictionary.zip'")
    Run-Pack 0 0 0
    if ((Get-Item "$dir\RuKeyboard.dict").Length -lt 1MB) { throw 'Real dictionary missing' }
} finally { Remove-Item -LiteralPath $dir.FullName -Recurse -Force }
