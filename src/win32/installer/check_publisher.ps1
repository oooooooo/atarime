# Checks that the installer and the programs in it do not name Google as their
# publisher, because Atarime is not a product of Google.
#
#   % powershell -File check_publisher.ps1 Atarime64.msi

param([Parameter(Mandatory)][string]$Msi)

$ErrorActionPreference = 'Stop'
$publisher = 'oooooooo'
$Msi = (Resolve-Path -LiteralPath $Msi).ProviderPath

function Invoke-Com($object, $name, $kind, $arguments) {
  $object.GetType().InvokeMember($name, $kind, $null, $object, $arguments)
}

$installer = New-Object -ComObject WindowsInstaller.Installer
$database = Invoke-Com $installer 'OpenDatabase' 'InvokeMethod' @($Msi, 0)
$view = Invoke-Com $database 'OpenView' 'InvokeMethod' @(
    "SELECT ``Value`` FROM ``Property`` WHERE ``Property`` = 'Manufacturer'")
Invoke-Com $view 'Execute' 'InvokeMethod' $null | Out-Null
$record = Invoke-Com $view 'Fetch' 'InvokeMethod' $null
$summary = Invoke-Com $database 'SummaryInformation' 'GetProperty' @(0)
$found = [ordered]@{
  'Manufacturer' = Invoke-Com $record 'StringData' 'GetProperty' @(1)
  # 4 is PID_AUTHOR.
  'Author' = Invoke-Com $summary 'Property' 'GetProperty' @(4)
}

# Extracts the files without installing them.
$directory = Join-Path ([IO.Path]::GetTempPath()) ([Guid]::NewGuid())
try {
  $process = Start-Process msiexec.exe -Wait -PassThru -ArgumentList @(
      '/a', "`"$Msi`"", '/qn', "TARGETDIR=`"$directory`"")
  if ($process.ExitCode -ne 0) {
    throw "msiexec: cannot extract ${Msi}: exit code $($process.ExitCode)"
  }
  $programs = Get-ChildItem $directory -Recurse -Include 'mozc_*.exe', 'mozc_*.dll'
  if (-not $programs) { throw "No program in $Msi" }
  foreach ($program in $programs) {
    $found[$program.Name] = $program.VersionInfo.CompanyName
  }
} finally {
  Remove-Item $directory -Recurse -Force -ErrorAction SilentlyContinue
}

$found.GetEnumerator() | ForEach-Object { "$($_.Key): $($_.Value)" }
$wrong = @($found.GetEnumerator() | Where-Object { $_.Value -ne $publisher })
if ($wrong) {
  [Console]::Error.WriteLine(
      "check_publisher: the publisher is not ${publisher}: $($wrong.Key -join ', ')")
  exit 1
}
