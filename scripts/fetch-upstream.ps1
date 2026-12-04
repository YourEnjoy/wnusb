<#
.SYNOPSIS
  Downloads the pinned upstream installers and verifies their SHA-256.
  Does not install anything unless -Install is given.

.PARAMETER Role
  server -> dorssel/usbipd-win 5.3.0 (MSI); client -> vadimgrn/usbip-win2 0.9.7.7 (Inno Setup EXE).

.EXAMPLE
  .\scripts\fetch-upstream.ps1 -Role server
  .\scripts\fetch-upstream.ps1 -Role client -Install
#>
param(
  [Parameter(Mandatory)][ValidateSet('server', 'client')][string]$Role,
  [string]$OutDir = (Join-Path $PSScriptRoot '..\dist\upstream'),
  [switch]$Install
)
$ErrorActionPreference = 'Stop'

# Keep in sync with internal/pins/pins.go and README.md.
$arch = if ($env:PROCESSOR_ARCHITECTURE -eq 'ARM64') { 'arm64' } else { 'x64' }
$assets = @{
  'server-x64'   = @{ Url = 'https://github.com/dorssel/usbipd-win/releases/download/v5.3.0/usbipd-win_5.3.0_x64.msi';   Sha256 = '1c984914aec944de19b64eff232421439629699f8138e3ddc29301175bc6d938' }
  'server-arm64' = @{ Url = 'https://github.com/dorssel/usbipd-win/releases/download/v5.3.0/usbipd-win_5.3.0_arm64.msi'; Sha256 = 'efd7c4eb99b144c1623e616064a7b262f83d0994b0d7fde16c95d4b07528b24d' }
  'client-x64'   = @{ Url = 'https://github.com/vadimgrn/usbip-win2/releases/download/v.0.9.7.7/USBip-0.9.7.7-x64.exe';  Sha256 = '51620fa5f9f8be5932bc9d786deee557ce06d5407a99cab490dcfac71f185fea' }
}
$asset = $assets["$Role-$arch"]
if (-not $asset) { throw "No pinned $Role installer for $arch (usbip-win2 0.9.7.7 only ships x64)." }

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$file = Join-Path $OutDir ([IO.Path]::GetFileName($asset.Url))
if (-not (Test-Path $file)) { Invoke-WebRequest -Uri $asset.Url -OutFile $file }
$hash = (Get-FileHash -Algorithm SHA256 -Path $file).Hash.ToLowerInvariant()
if ($hash -ne $asset.Sha256) { Remove-Item $file; throw "SHA-256 mismatch for $file`n got  $hash`n want $($asset.Sha256)" }
Write-Host "OK  $file (sha256 verified)"
$sig = Get-AuthenticodeSignature $file
Write-Host "Authenticode: $($sig.Status) / $($sig.SignerCertificate.Subject)"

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
