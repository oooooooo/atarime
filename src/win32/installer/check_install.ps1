# Installs and removes Atarime, and checks that it leaves an installed Mozc alone
# and that it takes over from Atarime v0.1.3 and earlier, which had the
# identifiers of Mozc.
#
# This changes the IMEs of the computer, so it runs only on GitHub Actions.
#
#   % powershell -File check_install.ps1 Atarime64.msi Atarime64-v0.1.3.msi

param(
  [Parameter(Mandatory)][string]$Msi,
  [Parameter(Mandatory)][string]$OldMsi
)

$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true') {
  [Console]::Error.WriteLine('check_install: not on GitHub Actions: this would change your IMEs')
  exit 1
}

$Msi = (Resolve-Path -LiteralPath $Msi).ProviderPath
$OldMsi = (Resolve-Path -LiteralPath $OldMsi).ProviderPath
$work = (New-Item -ItemType Directory (Join-Path $env:RUNNER_TEMP ([Guid]::NewGuid()))).FullName
$programs = ${env:ProgramFiles(x86)}
$profiles = Join-Path $env:USERPROFILE 'AppData\LocalLow'
$mozcTip = '{10A67BC8-22FA-4A59-90DC-2546652C56BF}'
$atarimeTip = '{275DCF4C-ED87-4B6C-97F2-D9424EE1A750}'
# Mozc and Atarime both write this value, because the programs have the same name.
# Windows keeps it while one of them is installed, because the component has the
# same ID in both 64-bit installers.
$sysProcs = 'SYSTEM\CurrentControlSet\Control\Terminal Server\SysProcs'
$failures = [Collections.Generic.List[string]]::new()

function Invoke-Msi([string]$action, [string]$path) {
  $log = Join-Path $work "$([Guid]::NewGuid()).log"
  $process = Start-Process msiexec.exe -Wait -PassThru -ArgumentList @(
      $action, "`"$path`"", '/qn', '/norestart', '/l*v', "`"$log`"")
  if ($process.ExitCode -notin 0, 3010) {
    Get-Content $log | Write-Host
    throw "msiexec: ${action} ${path}: exit code $($process.ExitCode)"
  }
}

function Assert([string]$what, [bool]$ok) {
  Write-Host "$(if ($ok) { 'ok  ' } else { 'FAIL' }) $what"
  if (-not $ok) { $failures.Add($what) }
}

function Get-Product([string]$name) {
  @(Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*',
      'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\*' |
      Where-Object { $_.PSObject.Properties['DisplayName'] -and $_.DisplayName -eq $name })
}

# Whether Windows can load the IME, in 64-bit and 32-bit programs.
function Test-Tip([string]$clsid) {
  $keys = "HKLM:\SOFTWARE\Classes\CLSID\$clsid\InprocServer32",
      "HKLM:\SOFTWARE\Classes\WOW6432Node\CLSID\$clsid\InprocServer32",
      "HKLM:\SOFTWARE\Microsoft\CTF\TIP\$clsid"
  @($keys | Where-Object { Test-Path -LiteralPath $_ }).Count
}

function Get-EnabledTip {
  (Get-WinUserLanguageList | ForEach-Object { $_.InputMethodTips }) -join ' '
}

function Test-Service([string]$name) {
  [bool](Get-Service $name -ErrorAction SilentlyContinue)
}

Write-Host '== Update from v0.1.3'
Invoke-Msi '/i' $OldMsi
New-Item -ItemType Directory -Force "$profiles\Mozc" | Out-Null
Set-Content "$profiles\Mozc\check.db" 'learned words'
Write-Host "enabled before: $(Get-EnabledTip)"
Invoke-Msi '/i' $Msi
Write-Host "enabled after: $(Get-EnabledTip)"
Assert 'there is one Atarime' ((Get-Product 'Atarime').Count -eq 1)
Assert 'the programs are in the folder of Atarime' (Test-Path "$programs\Atarime\mozc_server.exe")
Assert 'the old programs are gone' (-not (Test-Path "$programs\Mozc\mozc_server.exe"))
Assert 'the new IME is registered' ((Test-Tip $atarimeTip) -eq 3)
Assert 'the old IME is not registered' ((Test-Tip $mozcTip) -eq 0)
Assert 'the new IME is enabled' ((Get-EnabledTip) -like "*$atarimeTip*")
Assert 'the old IME is not enabled' ((Get-EnabledTip) -notlike "*$mozcTip*")
Assert 'the new service is installed' (Test-Service 'AtarimeCacheService')
Assert 'the old service is gone' (-not (Test-Service 'MozcCacheService'))
Assert 'the learned words are copied' (Test-Path "$profiles\Atarime\check.db")
Assert 'the old learned words are kept' (Test-Path "$profiles\Mozc\check.db")

Write-Host '== Install the same version again'
Invoke-Msi '/i' $Msi
Assert 'there is still one Atarime' ((Get-Product 'Atarime').Count -eq 1)
Assert 'the IME is still registered' ((Test-Tip $atarimeTip) -eq 3)

Write-Host '== Uninstall'
Invoke-Msi '/x' $Msi
Assert 'Atarime is gone' ((Get-Product 'Atarime').Count -eq 0)
Assert 'the IME is not registered' ((Test-Tip $atarimeTip) -eq 0)
Assert 'the IME is not enabled' ((Get-EnabledTip) -notlike "*$atarimeTip*")
Assert 'the learned words stay' (Test-Path "$profiles\Atarime\check.db")
Remove-Item "$profiles\Atarime" -Recurse -Force -ErrorAction SilentlyContinue

Write-Host '== Install next to Mozc'
# Stands for Mozc, which is not distributed as a built installer.
Set-Content "$work\mozc_server.exe" 'Mozc'
Set-Content "$work\mozc.wxs" @"
<Wix xmlns="http://wixtoolset.org/schemas/v4/wxs">
  <Package Name="Mozc" Version="3.35.6354.100" Manufacturer="Google LLC"
           UpgradeCode="DD94B570-B5E2-4100-9D42-61930C611D8A">
    <MediaTemplate EmbedCab="yes" />
    <StandardDirectory Id="ProgramFilesFolder">
      <Directory Id="MozcDir" Name="Mozc">
        <Component Id="Mozc">
          <File Source="$work\mozc_server.exe" />
          <RegistryValue Root="HKLM" Key="SOFTWARE\Classes\CLSID\$mozcTip\InprocServer32"
                         Type="string" Value="[MozcDir]mozc_tip32.dll" />
        </Component>
        <Component Id="SysProcs">
          <RegistryValue Root="HKLM" Key="$sysProcs" Name="mozc_server.exe" Value="0" Type="integer" />
        </Component>
      </Directory>
    </StandardDirectory>
  </Package>
</Wix>
"@
dotnet tool restore
if ($LASTEXITCODE -ne 0) { throw "dotnet tool restore: exit code $LASTEXITCODE" }
dotnet tool run wix build "$work\mozc.wxs" -arch x64 -o "$work\mozc.msi"
if ($LASTEXITCODE -ne 0) { throw "wix build: exit code $LASTEXITCODE" }
Invoke-Msi '/i' "$work\mozc.msi"
$mozcTipKeys = Test-Tip $mozcTip
Invoke-Msi '/i' $Msi
Assert 'Atarime is installed' ((Get-Product 'Atarime').Count -eq 1)
Assert 'Mozc is still installed' ((Get-Product 'Mozc').Count -eq 1)
Assert 'the programs of Mozc stay' (Test-Path "$programs\Mozc\mozc_server.exe")
Assert 'Mozc is still registered' ($mozcTipKeys -gt 0 -and (Test-Tip $mozcTip) -eq $mozcTipKeys)
Assert 'the learned words of Mozc are not taken' (-not (Test-Path "$profiles\Atarime\check.db"))
Invoke-Msi '/x' $Msi
Assert 'Mozc stays after uninstalling Atarime' (
    (Get-Product 'Mozc').Count -eq 1 -and (Test-Path "$programs\Mozc\mozc_server.exe"))
Assert 'the registry value that Mozc shares with Atarime stays' (
    $null -ne (Get-ItemProperty "HKLM:\$sysProcs").'mozc_server.exe')

if ($failures.Count -gt 0) {
  [Console]::Error.WriteLine("check_install: wrong: $($failures -join '; ')")
  exit 1
}
