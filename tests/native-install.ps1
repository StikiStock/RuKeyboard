# Use only on an ephemeral, GitHub-hosted Windows runner.
$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_ENVIRONMENT -ne 'github-hosted') {
    throw 'This destructive lifecycle fixture requires a disposable GitHub runner'
}
$base = 'HKLM:\SYSTEM\CurrentControlSet\Control\Keyboard Layouts'
$ids = 'A7B10419','A7B20419'
$files = 'rkstdru.dll','rkphonru.dll'
$package = (Resolve-Path native/out/RuBind.msi).Path
$product = '{19BECFD9-6B46-420B-A375-D975A1D55D37}'
function Invoke-Installer([string]$arguments) {
    $p = Start-Process "$env:windir\System32\msiexec.exe" -ArgumentList "$arguments /qn /norestart /l*v native-install.log" -Wait -PassThru
    if ($p.ExitCode -notin 0,3010) {
        Select-String -Path native-install.log -Pattern 'value 3' -Context 15,0
        throw "Windows Installer returned $($p.ExitCode)"
    }
}
foreach ($key in Get-ChildItem $base) {
    if ($key.PSChildName -in $ids -or $key.GetValue('Layout Id') -in '07b1','07b2' -or $key.GetValue('Layout File') -in $files) { throw 'Existing layout' }
}
foreach ($file in $files) {
    if (Test-Path "$env:windir\System32\$file") { throw 'Existing file' }
}
$before = (Get-ChildItem $base).PSChildName
./maintenance.exe 0
if ($LASTEXITCODE) { throw 'Expected an empty machine' }
$prior=(Resolve-Path native/out/previous.msi).Path
Invoke-Installer "/i `"$prior`" RKCHECKED=1"
./maintenance.exe 3
if ($LASTEXITCODE) { throw 'Expected a previous product' }
Invoke-Installer "/i `"$package`" RKCHECKED=1"
try {
    ./maintenance.exe 1
    if ($LASTEXITCODE) { throw 'App did not recognize the installation' }
    Remove-ItemProperty "$base\$($ids[1])" -Name 'Layout Display Name'
    ./maintenance.exe 2
    if ($LASTEXITCODE) { throw 'App missed an absent switcher name' }
    Remove-ItemProperty "$base\$($ids[0])" -Name 'Layout Text'
    ./maintenance.exe 2
    if ($LASTEXITCODE) { throw 'App missed an incomplete installation' }
    Invoke-Installer "/i `"$package`" RKCHECKED=1 REINSTALL=ALL REINSTALLMODE=amus"
    for ($i=0; $i -lt 2; $i++) {
        $key = Get-Item "$base\$($ids[$i])"
        $dll = $files[$i]
        if (!$key.GetValue('Layout Text') -or $key.GetValue('Layout File') -ne $dll) { throw 'Repair incomplete' }
        if ((Get-FileHash "$env:windir\System32\$dll").Hash -ne (Get-FileHash "native/out/$dll").Hash) { throw 'Installed DLL mismatch' }
    }
    ./maintenance.exe 1
    if ($LASTEXITCODE) { throw 'App did not recognize the repair' }
    ./maintenance.exe profiles
    if ($LASTEXITCODE) { throw "Windows display names or layout activation failed ($LASTEXITCODE)" }
    & ./windows-layout.exe
    if ($LASTEXITCODE) { throw "Windows translation failed ($LASTEXITCODE)" }
} finally {
    Invoke-Installer "/x $product"
    ./maintenance.exe 0
    if ($LASTEXITCODE) { throw 'App still sees an installed product' }
    if (Compare-Object $before (Get-ChildItem $base).PSChildName) { throw 'Layout inventory changed' }
    foreach ($file in $files) {
        if (Test-Path "$env:windir\System32\$file") { throw 'Pending file removal' }
    }
}
