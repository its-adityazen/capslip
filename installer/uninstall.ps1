$ErrorActionPreference = 'Stop'

$AppName = 'CapSlip'
$InstallDir = Join-Path $env:LOCALAPPDATA $AppName
$RunRegPath = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'

Get-Process -Name 'capslip' -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 300

if (Test-Path $RunRegPath) {
    Remove-ItemProperty -Path $RunRegPath -Name $AppName -ErrorAction SilentlyContinue
}

if (Test-Path $InstallDir) {
    Remove-Item -Path $InstallDir -Recurse -Force
}

Write-Host "CapSlip has been stopped and uninstalled."
