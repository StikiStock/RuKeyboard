# Embedded as a resource. The native dialog supplies a numeric pack index only.
$ErrorActionPreference = 'Stop'
$root = [Environment]::CurrentDirectory
$bar = Join-Path $root ('rkpack-' + $PID + '.progress')
$stage = Join-Path $root ('.rk-' + [guid]::NewGuid().ToString('N'))
$base = 'https://github.com/StikiStock/RuKeyboard/releases/latest/download/'
$archive = @('RuKeyboard-dictionary-en.zip','RuKeyboard-dictionary-fa.zip','RuKeyboard-voices.zip')[$pack]
$target = @('RuKeyboard.dict','RuKeyboard.fa.dict','TinyVoca')[$pack]
$dest = Join-Path $root $target
$receipt = Join-Path $root ($target + '.sha256')
function ProgressValue([int]$value) {
    if ([IO.File]::Exists($bar + '.cancel')) { throw 'cancel' }
    try { [IO.File]::WriteAllText($bar,[string]$value) } catch {}
}
function FetchPack($client,$url,$out,$limit) {
    $reply = $client.GetAsync($url,[Net.Http.HttpCompletionOption]::ResponseHeadersRead).GetAwaiter().GetResult()
    try {
        $null = $reply.EnsureSuccessStatusCode()
        if ($reply.RequestMessage.RequestUri.Scheme -ne 'https') { throw 'transport' }
        $length = $reply.Content.Headers.ContentLength
        if ($length -gt $limit) { throw 'size' }
        $stream = $reply.Content.ReadAsStreamAsync().GetAwaiter().GetResult()
        $file = [IO.File]::Create($out)
        try {
            $buf = New-Object byte[] 65536
            $last = -1
            while ($true) {
                $read = $stream.ReadAsync($buf,0,$buf.Length)
                if (!$read.Wait(30000)) { throw 'timeout' }
                if (!$read.Result) { break }
                $file.Write($buf,0,$read.Result)
                if ($file.Length -gt $limit) { throw 'size' }
                if ($limit -gt 1MB) {
                    $percent = if ($length) { [int](90*$file.Length/$length) } else { 5 }
                    if ($last -ne $percent -or [IO.File]::Exists($bar + '.cancel')) { ProgressValue $percent; $last=$percent }
                }
            }
        } finally { $file.Dispose() }
    } finally { $reply.Dispose() }
}
function InstallPack($zip,$digest) {
    ProgressValue 92
    # Use the platform SHA-256 implementation even in hosts without Get-FileHash.
    $sha=[Security.Cryptography.SHA256]::Create()
    $archiveStream=[IO.File]::OpenRead($zip)
    try { $actual=[BitConverter]::ToString($sha.ComputeHash($archiveStream)).Replace('-','') }
    finally { $archiveStream.Dispose(); $sha.Dispose() }
    if ($actual -ne $digest) { throw 'digest' }
    ProgressValue 95
    $extract = Join-Path $stage 'unpacked'
    [IO.Compression.ZipFile]::ExtractToDirectory($zip,$extract)
    $source = Join-Path $extract $target
    if ($pack -lt 2) {
        $handle = [IO.File]::OpenRead($source)
        try {
            $bytes = New-Object byte[] 8
            if ($handle.Read($bytes,0,8) -ne 8 -or [Text.Encoding]::ASCII.GetString($bytes) -ne ('RUKDICT'+($pack+1))) { throw 'format' }
        } finally { $handle.Dispose() }
        $notices = Join-Path $root ($target + '.licenses')
        $null = [IO.Directory]::CreateDirectory($notices)
        foreach ($item in [IO.Directory]::GetFiles($extract)) {
            if ($item -ne $source) {
                [IO.File]::Copy($item,(Join-Path $notices ([IO.Path]::GetFileNameWithoutExtension($item)+'.txt')),$true)
            }
        }
    } else {
        foreach ($part in 'python.exe','worker.py','model/model.onnx','model/omograph.onnx','model/model.json') {
            if (![IO.File]::Exists((Join-Path $source $part))) { throw 'format' }
        }
    }
    ProgressValue 98
    $backup = Join-Path $stage 'previous'
    if ($pack -lt 2) {
        if ([IO.File]::Exists($dest)) { [IO.File]::Replace($source,$dest,$backup) }
        else { [IO.File]::Move($source,$dest) }
    } else {
        if ([IO.Directory]::Exists($dest)) { [IO.Directory]::Move($dest,$backup) }
        try { [IO.Directory]::Move($source,$dest) }
        catch {
            if ([IO.Directory]::Exists($backup)) { [IO.Directory]::Move($backup,$dest) }
            throw
        }
    }
    [IO.File]::WriteAllText($receipt,$digest)
}
$code=1
try {
    Add-Type -AssemblyName System.Net.Http
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $null = [IO.Directory]::CreateDirectory($stage)
    $client = New-Object Net.Http.HttpClient
    $client.Timeout = [TimeSpan]::FromSeconds(30)
    $client.DefaultRequestHeaders.UserAgent.ParseAdd('RuKeyboard/2.0')
    $manifest=Join-Path $stage 'checksums.txt'
    $zip=Join-Path $stage $archive
    $code=2
    ProgressValue 0
    FetchPack $client ($base+'checksums.txt') $manifest 64KB
    $pattern='^([a-fA-F0-9]{64}) +'+[regex]::Escape($archive)+'$'
    $matchesFound=@([IO.File]::ReadAllLines($manifest) | Where-Object { $_ -cmatch $pattern })
    if ($matchesFound.Count -ne 1) { throw 'manifest' }
    $digest=[regex]::Match($matchesFound[0],$pattern).Groups[1].Value
    if ($checkOnly) {
        $code=6
        if ([IO.File]::Exists($receipt) -and [IO.File]::ReadAllText($receipt) -eq $digest -and (Test-Path -LiteralPath $dest)) { $code=5 }
    } else {
        FetchPack $client ($base+$archive) $zip 192MB
        $code=3
        InstallPack $zip $digest
        $code=0
    }
} catch {
    if ($_.Exception.Message -eq 'cancel') { $code=4 }
    elseif ($_.Exception.Message -eq 'digest') { $code=7 }
} finally {
    if ($client) { $client.Dispose() }
    if ($code -eq 0 -or ![IO.Directory]::Exists((Join-Path $stage 'previous'))) {
        Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue
    }
}
exit $code
