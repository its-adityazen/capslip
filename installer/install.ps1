$ErrorActionPreference = 'Stop'

$AppName = 'CapSlip'
$InstallDir = Join-Path $env:LOCALAPPDATA $AppName
$ExeDest = Join-Path $InstallDir 'capslip.exe'
$RunRegPath = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'

$SourceExe = Join-Path $PSScriptRoot '..\dist\capslip.exe'
if (-not (Test-Path $SourceExe)) {
    $SourceExe = Join-Path $PSScriptRoot 'capslip.exe'
}
if (-not (Test-Path $SourceExe)) {
    throw "capslip.exe not found. Build it first or download a release."
}

Get-Process -Name 'capslip' -ErrorAction SilentlyContinue | Stop-Process -Force

New-Item -ItemType Directory -Path $InstallDir -Force | Out-Null
Copy-Item -Path $SourceExe -Destination $ExeDest -Force

Set-ItemProperty -Path $RunRegPath -Name $AppName -Value "`"$ExeDest`""
Start-Process -FilePath $ExeDest

Write-Host "CapSlip installed to $ExeDest and added to Windows startup."
