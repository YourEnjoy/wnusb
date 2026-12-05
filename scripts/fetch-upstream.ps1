<#
.SYNOPSIS
  Downloads the pinned upstream installers and verifies their SHA-256.
  Does not install anything unless -Install is given.

.PARAMETER Role
  server -> dorssel/usbipd-win 5.3.0 (MSI); client -> vadimgrn/usbip-win2 0.9.7.7 (Inno Setup EXE).
  all    -> every pinned installer (x64 and ARM64 MSI, x64 EXE) plus the upstream license texts, for
            building installer\wnusb.iss (used by CI). Cannot be combined with -Install.

.EXAMPLE
  .\scripts\fetch-upstream.ps1 -Role server
  .\scripts\fetch-upstream.ps1 -Role client -Install
#>
param(
  [Parameter(Mandatory)][ValidateSet('server', 'client', 'all')][string]$Role,
  [string]$OutDir = (Join-Path $PSScriptRoot '..\dist\upstream'),
  [string]$LicenseDir = (Join-Path $PSScriptRoot '..\dist\licenses'),
  [switch]$Install
)
$ErrorActionPreference = 'Stop'

# Keep in sync with cmake/pins.cmake and README.md.
$arch = if ($env:PROCESSOR_ARCHITECTURE -eq 'ARM64') { 'arm64' } else { 'x64' }
$assets = @{
  'server-x64'   = @{ Url = 'https://github.com/dorssel/usbipd-win/releases/download/v5.3.0/usbipd-win_5.3.0_x64.msi';   Sha256 = '1c984914aec944de19b64eff232421439629699f8138e3ddc29301175bc6d938' }
  'server-arm64' = @{ Url = 'https://github.com/dorssel/usbipd-win/releases/download/v5.3.0/usbipd-win_5.3.0_arm64.msi'; Sha256 = 'efd7c4eb99b144c1623e616064a7b262f83d0994b0d7fde16c95d4b07528b24d' }
  'client-x64'   = @{ Url = 'https://github.com/vadimgrn/usbip-win2/releases/download/v.0.9.7.7/USBip-0.9.7.7-x64.exe';  Sha256 = '51620fa5f9f8be5932bc9d786deee557ce06d5407a99cab490dcfac71f185fea' }
}
function Get-Verified($asset) {
  New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
  $file = Join-Path $OutDir ([IO.Path]::GetFileName($asset.Url))
  if (-not (Test-Path $file)) { Invoke-WebRequest -Uri $asset.Url -OutFile $file }
  $hash = (Get-FileHash -Algorithm SHA256 -Path $file).Hash.ToLowerInvariant()
  if ($hash -ne $asset.Sha256) { Remove-Item $file; throw "SHA-256 mismatch for $file`n got  $hash`n want $($asset.Sha256)" }
  Write-Host "OK  $file (sha256 verified)"
  $sig = Get-AuthenticodeSignature $file
  Write-Host "Authenticode: $($sig.Status) / $($sig.SignerCertificate.Subject)"
  return $file
}

if ($Role -eq 'all') {
  if ($Install) { throw '-Role all only downloads; install with -Role server or -Role client.' }
  foreach ($k in 'server-x64', 'server-arm64', 'client-x64') { [void](Get-Verified $assets[$k]) }
  # License texts and the GPL declaration for the drivers, from the pinned upstream commits (not tags, which can move).
  New-Item -ItemType Directory -Force -Path $LicenseDir | Out-Null
  $texts = @{
    'usbipd-win-COPYING.md'        = 'https://raw.githubusercontent.com/dorssel/usbipd-win/aa3db8b82c4cb5071fd31bc54211606c70886912/COPYING.md'
    'usbipd-win-Drivers-README.md' = 'https://raw.githubusercontent.com/dorssel/usbipd-win/aa3db8b82c4cb5071fd31bc54211606c70886912/Drivers/README.md'
    'Qt-LGPL-3.0-only.txt'         = 'https://raw.githubusercontent.com/qt/qtbase/v6.8.0/LICENSES/LGPL-3.0-only.txt'
    'usbip-win2-LICENSE.txt'       = 'https://raw.githubusercontent.com/vadimgrn/usbip-win2/7c219953101cc5d0ec9a0bcb3eb87259cf72bedd/LICENSE.txt'
  }
  foreach ($name in $texts.Keys) {
    $dest = Join-Path $LicenseDir $name
    Invoke-WebRequest -Uri $texts[$name] -OutFile $dest
    if ((Get-Item $dest).Length -lt 500) { throw "License file $name is unexpectedly small" }
    Write-Host "OK  $dest"
  }
  return
}

$asset = $assets["$Role-$arch"]
if (-not $asset) { throw "No pinned $Role installer for $arch (usbip-win2 0.9.7.7 only ships x64)." }
$file = Get-Verified $asset

if (-not $Install) {
  Write-Host 'Not installing (pass -Install, or run the installer yourself).'
  return
}
$admin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $admin) { throw 'Run this in an elevated PowerShell to install.' }
if ($Role -eq 'server') {
  Start-Process msiexec.exe -ArgumentList '/i', "`"$file`"", '/qn', '/norestart' -Wait
} else {
  Write-Host 'Create a System Restore point first. Installing restarts every USB 3.0 hub on this PC (USB devices blink off/on).'
  Start-Process $file -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART' -Wait
}
Write-Host 'Installed. Reboot this PC before first use.'
