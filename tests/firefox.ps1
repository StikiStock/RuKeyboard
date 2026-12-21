$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true') { throw 'Use an isolated Windows runner.' }
$exe = Join-Path $env:ProgramFiles 'Mozilla Firefox\firefox.exe'
Write-Host "Firefox $((Get-Item $exe).VersionInfo.ProductVersion)"
$testProfile = New-Item -ItemType Directory -Path (Join-Path $env:RUNNER_TEMP ([guid]::NewGuid().ToString()))
@'
user_pref("browser.shell.checkDefaultBrowser", false);
user_pref("browser.aboutwelcome.enabled", false);
user_pref("browser.startup.windowsLaunchOnLogin.disableLaunchOnLoginPrompt", true);
user_pref("datareporting.policy.dataSubmissionEnabled", false);
user_pref("browser.newtabpage.activity-stream.asrouter.userprefs.cfr.features", false);
user_pref("browser.startup.homepage_override.mstone", "ignore");
'@ | Set-Content "$testProfile/user.js" -Encoding utf8
@'
<!doctype html><meta charset="utf-8">
<style>body {display:grid;place-items:center;height:100vh;margin:0;font:32px sans-serif}</style>
<div><span>друзьями</span><input hidden value="Я гуляю с друзьями."></div>
<script>
document.title = "RuKeyboard ready fixture";
window.onclick = function selectPage() {
  window.onclick = null;
  if (!document.hasFocus()) return;
  const range = document.createRange();
  range.selectNodeContents(document.querySelector("span").firstChild);
  getSelection().removeAllRanges();
  getSelection().addRange(range);
  if (getSelection().toString() !== "друзьями") throw Error("Page selection failed");
  document.title = "RuKeyboard page fixture";
  setTimeout(() => {
    getSelection().removeAllRanges();
    const field = document.querySelector("input");
    field.hidden = false;
    field.focus();
    field.select();
    if (document.activeElement !== field || field.selectionStart || field.selectionEnd !== field.value.length)
      throw Error("Input selection failed");
    document.title = "RuKeyboard input fixture";
  }, 12000);
  setTimeout(() => {
    getSelection().removeAllRanges();
    getSelection().addRange(range);
    document.title = "RuKeyboard repeat fixture";
  }, 6000);
};
</script>
'@ | Set-Content "$testProfile/selection.html" -Encoding utf8
$url = ([uri](Resolve-Path "$testProfile/selection.html").Path).AbsoluteUri
$app = Start-Process $exe -ArgumentList "-no-remote -profile `"$testProfile`" `"$url`"" -PassThru
try {
    & .\firefox-check.exe
    if ($LASTEXITCODE -ne 0) { throw 'Firefox selection test failed.' }
} finally {
    if (!$app.HasExited) { $app.Kill($true) }
    $app.Dispose()
}
