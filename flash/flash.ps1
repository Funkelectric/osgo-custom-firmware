<#
.SYNOPSIS
  OSGO v002 One-Click Firmware Flasher for Windows 10/11
#>
param(
  [string]$Hex = "",
  [string]$Port = "",
  [string]$Baud = "auto",
  [switch]$Yes
)

$ErrorActionPreference = "Stop"
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path

if ([string]::IsNullOrWhiteSpace($Hex)) {
  $Hex = Join-Path $ScriptDir "firmware.hex"
  if (-not (Test-Path $Hex)) {
    $Hex = Join-Path $ScriptDir "..\.pio\build\nanoatmega328\firmware.hex"
  }
}

if (-not (Test-Path $Hex)) {
  Write-Error "Firmware .hex file not found at: $Hex"
  exit 1
}

function Find-Avrdude {
  $cmd = Get-Command avrdude -ErrorAction SilentlyContinue
  if ($cmd) { return $cmd.Source }

  $searchRoots = @(
    "$env:USERPROFILE\.platformio\packages\tool-avrdude\bin\avrdude.exe",
    "$env:LOCALAPPDATA\Arduino15\packages\arduino\tools\avrdude\*\bin\avrdude.exe",
    "$env:ProgramFiles\Arduino\hardware\tools\avr\bin\avrdude.exe",
    "${env:ProgramFiles(x86)}\Arduino\hardware\tools\avr\bin\avrdude.exe",
    "$env:USERPROFILE\scoop\apps\avrdude\current\avrdude.exe",
    "$env:ProgramData\chocolatey\bin\avrdude.exe"
  )
  foreach ($pattern in $searchRoots) {
    $hit = Get-ChildItem -Path $pattern -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($hit) { return $hit.FullName }
  }
  return $null
}

$Avrdude = Find-Avrdude
if (-not $Avrdude) {
  Write-Host "avrdude.exe was not found on this PC." -ForegroundColor Yellow
  if (Get-Command winget -ErrorAction SilentlyContinue) {
    $ans = Read-Host "Install avrdude automatically via winget? [Y/n]"
    if ($ans -eq "" -or $ans -match "^[Yy]") {
      winget install --id avrdude.avrdude -e --accept-source-agreements --accept-package-agreements
      $Avrdude = Find-Avrdude
    }
  }
}

if (-not $Avrdude) {
  Write-Host "Please install avrdude (winget install avrdude.avrdude) OR open flash_web.html in Chrome/Edge." -ForegroundColor Red
  exit 1
}

$BaseDir = Split-Path -Parent (Split-Path -Parent $Avrdude)
$ConfCandidates = @(
  (Join-Path $BaseDir "etc\avrdude.conf"),
  (Join-Path (Split-Path -Parent $Avrdude) "avrdude.conf")
)
$AvrdudeConf = $ConfCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1

if ([string]::IsNullOrWhiteSpace($Port)) {
  $ports = [System.IO.Ports.SerialPort]::GetPortNames() | Sort-Object
  if ($ports.Count -eq 0) {
    Write-Error "No COM ports found. Plug in OSGO v002 via USB (with Eurorack power disconnected) and retry."
    exit 1
  } elseif ($ports.Count -eq 1) {
    $Port = $ports[0]
  } else {
    Write-Host "Available COM ports:"
    for ($i = 0; $i -lt $ports.Count; $i++) {
      Write-Host "  [$i] $($ports[$i])"
    }
    $sel = Read-Host "Select port number [0]"
    if ([string]::IsNullOrWhiteSpace($sel)) { $sel = "0" }
    $Port = $ports[[int]$sel]
  }
}

Write-Host "============================================================" -ForegroundColor Cyan
Write-Host " OSGO v002 Firmware Flasher (Sarmiento Audio Bazar)" -ForegroundColor Cyan
Write-Host "============================================================" -ForegroundColor Cyan
Write-Host " Firmware : $Hex"
Write-Host " Port     : $Port"
Write-Host " avrdude  : $Avrdude"
Write-Host "============================================================" -ForegroundColor Cyan

if (-not $Yes) {
  Write-Host ""
  Write-Host "SAFETY CHECK: Confirm the Eurorack power ribbon is DISCONNECTED from OSGO." -ForegroundColor Yellow
  Read-Host "Press ENTER to flash (or Ctrl+C to cancel)"
}

function Invoke-Flash([string]$rate) {
  $argsList = @()
  if ($AvrdudeConf) { $argsList += @("-C", $AvrdudeConf) }
  $argsList += @("-v", "-p", "atmega328p", "-c", "arduino", "-P", $Port, "-b", $rate, "-D", "-U", "flash:w:${Hex}:i")
  & $Avrdude @argsList
  return ($LASTEXITCODE -eq 0)
}

if ($Baud -eq "auto") {
  Write-Host "Trying classic Nano bootloader (57600 baud)..."
  if (Invoke-Flash "57600") {
    Write-Host "SUCCESS: OSGO v002 flashed and verified at 57600 baud!" -ForegroundColor Green
    exit 0
  }
  Write-Host "57600 baud failed; retrying Optiboot (115200 baud)..." -ForegroundColor Yellow
  if (Invoke-Flash "115200") {
    Write-Host "SUCCESS: OSGO v002 flashed and verified at 115200 baud!" -ForegroundColor Green
    exit 0
  }
  Write-Error "Upload failed at both 57600 and 115200 baud."
  exit 1
} else {
  if (Invoke-Flash $Baud) {
    Write-Host "SUCCESS: OSGO v002 flashed and verified at $Baud baud!" -ForegroundColor Green
    exit 0
  }
  exit 1
}
