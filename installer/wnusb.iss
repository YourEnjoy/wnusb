; Inno Setup 6.3+ script for the wnusb Server and Client apps.
;
; Build (on Windows, after "cmake --build" and "windeployqt"):
;   iscc /DSourceDir=C:\path\to\stage /DAppVersion=0.1.0 installer\wnusb.iss
; SourceDir must contain wnusb-server.exe, wnusb-client.exe and the Qt files
; produced by windeployqt for BOTH executables (one shared folder).
;
; This installer deliberately does NOT contain usbipd-win or usbip-win2. They
; carry kernel drivers and must be installed from their signed upstream
; releases; see README.md and THIRD_PARTY.md. The wizard only checks for them
; and tells the user what is missing.
;
; STATUS: not compiled or run on Windows yet (no Windows machine was available).

#ifndef SourceDir
  #error Pass /DSourceDir=<folder with the windeployqt output>
#endif
#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif

#define UsbipdPath "{commonpf64}\usbipd-win\usbipd.exe"
#define UsbipPath  "{commonpf64}\USBip\usbip.exe"

[Setup]
AppId={{6E0B3E94-7C5B-4B2E-9A57-0F1B6C1D8E21}
AppName=wnusb
AppVersion={#AppVersion}
AppPublisher=wnusb
DefaultDirName={autopf}\wnusb
DefaultGroupName=wnusb
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
MinVersion=10.0
Compression=lzma2
SolidCompression=yes
OutputDir=Output
OutputBaseFilename=wnusb-setup-{#AppVersion}
UninstallDisplayName=wnusb
WizardStyle=modern

[Types]
Name: "both"; Description: "Server and Client (one PC that does both)"
Name: "server"; Description: "Server only (the PC the USB device is plugged into)"
Name: "client"; Description: "Client only (the PC that uses the remote device)"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "server"; Description: "wnusb Server (needs usbipd-win)"; Types: both server custom
Name: "client"; Description: "wnusb Client (needs usbip-win2)"; Types: both client custom

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\THIRD_PARTY.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\wnusb Server"; Filename: "{app}\wnusb-server.exe"; Components: server
Name: "{group}\wnusb Client"; Filename: "{app}\wnusb-client.exe"; Components: client
Name: "{group}\Uninstall wnusb"; Filename: "{uninstallexe}"

[Code]
procedure CurStepChanged(CurStep: TSetupStep);
var
  Msg: String;
begin
  if (CurStep <> ssPostInstall) or WizardSilent then
    Exit;
  Msg := '';
  if WizardIsComponentSelected('server') and not FileExists(ExpandConstant('{#UsbipdPath}')) then
    Msg := Msg + 'usbipd-win 5.3.0 was not found. Install the signed MSI from' + #13#10 +
      'https://github.com/dorssel/usbipd-win/releases/tag/v5.3.0' + #13#10 +
      'before using wnusb Server.' + #13#10#13#10;
  if WizardIsComponentSelected('client') and not FileExists(ExpandConstant('{#UsbipPath}')) then
    Msg := Msg + 'usbip-win2 0.9.7.7 was not found. Install the signed installer from' + #13#10 +
      'https://github.com/vadimgrn/usbip-win2/releases/tag/v.0.9.7.7' + #13#10 +
      'before using wnusb Client. It restarts the PC.' + #13#10#13#10;
  if Msg <> '' then
    MsgBox(Msg + 'wnusb does not bundle these drivers. USB/IP traffic is not encrypted: use a trusted LAN only.',
      mbInformation, MB_OK);
end;
