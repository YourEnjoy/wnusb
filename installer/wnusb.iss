; Inno Setup 6.3+ script for wnusb: the Server and Client apps plus the two
; UNMODIFIED, signed upstream installers they depend on.
;
; Build (on Windows):
;   1. cmake --build ...; windeployqt both exes into one folder (SourceDir)
;   2. scripts\fetch-upstream.ps1 -Role all      (downloads the pinned installers,
;      verifies their SHA-256, fetches the upstream licence texts)
;   3. iscc /DSourceDir=C:\abs\stage /DUpstreamDir=C:\abs\dist\upstream ^
;           /DLicenseDir=C:\abs\dist\licenses /DAppVersion=0.1.1 installer\wnusb.iss
;
; Bundled (never modified, never rebuilt, no upstream source in this repo):
;   usbipd-win 5.3.0   usbipd-win_5.3.0_x64.msi / _arm64.msi   GPL-3.0-only (+ VirtualBox USB drivers, GPL-3.0)
;   usbip-win2 0.9.7.7 USBip-0.9.7.7-x64.exe                  BSD-2-Clause
; Licence texts and the exact upstream source tags go to {app}\licenses.
;
; STATUS: compiles in CI. The resulting setup has NOT been installed or run.

#ifndef SourceDir
  #error Pass /DSourceDir=<folder with the windeployqt output>
#endif
#ifndef UpstreamDir
  #error Pass /DUpstreamDir=<folder with the verified upstream installers>
#endif
#ifndef LicenseDir
  #error Pass /DLicenseDir=<folder with the upstream licence texts>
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
Name: "server"; Description: "wnusb Server app"; Types: both server custom
Name: "client"; Description: "wnusb Client app"; Types: both client custom
Name: "usbipd"; Description: "usbipd-win 5.3.0 (signed upstream driver stack for sharing; installed silently)"; Types: both server custom
Name: "usbip"; Description: "usbip-win2 0.9.7.7 (signed upstream driver stack for attaching; installed silently, restarts the PC)"; Types: both client custom

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\THIRD_PARTY.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#LicenseDir}\*"; DestDir: "{app}\licenses"; Flags: ignoreversion
Source: "licenses\SOURCES.txt"; DestDir: "{app}\licenses"; Flags: ignoreversion

; Upstream installers: embedded unmodified, extracted at install time only.
Source: "{#UpstreamDir}\usbipd-win_5.3.0_x64.msi"; DestDir: "{tmp}"; Flags: dontcopy
Source: "{#UpstreamDir}\usbipd-win_5.3.0_arm64.msi"; DestDir: "{tmp}"; Flags: dontcopy
Source: "{#UpstreamDir}\USBip-0.9.7.7-x64.exe"; DestDir: "{tmp}"; Flags: dontcopy

[Icons]
Name: "{group}\wnusb Server"; Filename: "{app}\wnusb-server.exe"; Components: server
Name: "{group}\wnusb Client"; Filename: "{app}\wnusb-client.exe"; Components: client
Name: "{group}\wnusb licenses and source links"; Filename: "{app}\licenses\SOURCES.txt"
Name: "{group}\Uninstall wnusb"; Filename: "{uninstallexe}"

[Code]
var
  RestartNeeded: Boolean;
  Notes: String;

procedure AddNote(const Text: String);
begin
  Notes := Notes + Text + #13#10#13#10;
  Log(Text);
end;

procedure Status(const Text: String);
begin
  if not WizardSilent then
  begin
    WizardForm.StatusLabel.Caption := Text;
    WizardForm.Refresh;
  end;
  Log(Text);
end;

// msiexec: 0 = ok, 3010 = ok but restart required, 1638 = another version is installed.
procedure InstallUsbipd;
var
  FileName: String;
  ResultCode: Integer;
begin
  if FileExists(ExpandConstant('{#UsbipdPath}')) then
  begin
    AddNote('usbipd-win is already installed; it was left untouched. wnusb is only verified against 5.3.0.');
    Exit;
  end;
  if IsArm64 then
    FileName := 'usbipd-win_5.3.0_arm64.msi'
  else
    FileName := 'usbipd-win_5.3.0_x64.msi';
  Status('Installing usbipd-win 5.3.0 (signed upstream installer)...');
  ExtractTemporaryFile(FileName);
  if not Exec(ExpandConstant('{sys}\msiexec.exe'), '/i "' + ExpandConstant('{tmp}\') + FileName + '" /qn /norestart',
              '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
    AddNote('Could not start msiexec for usbipd-win. Install ' + FileName + ' from ' +
      'https://github.com/dorssel/usbipd-win/releases/tag/v5.3.0 yourself.')
  else if ResultCode = 3010 then
  begin
    RestartNeeded := True;
    AddNote('usbipd-win was installed; restart Windows before sharing devices.');
  end
  else if ResultCode <> 0 then
    AddNote('The usbipd-win installer returned code ' + IntToStr(ResultCode) + '. Install ' + FileName +
      ' from https://github.com/dorssel/usbipd-win/releases/tag/v5.3.0 yourself.');
end;

// usbip-win2 is an Inno Setup installer that always asks for a restart and
// restarts every USB 3.0 hub while installing.
procedure InstallUsbip;
var
  ResultCode: Integer;
begin
  if FileExists(ExpandConstant('{#UsbipPath}')) then
  begin
    AddNote('usbip-win2 is already installed; it was left untouched. wnusb is only verified against 0.9.7.7.');
    Exit;
  end;
  if IsArm64 then
  begin
    AddNote('usbip-win2 0.9.7.7 only ships an x64 driver and was NOT installed on this ARM64 PC.');
    Exit;
  end;
  Status('Installing usbip-win2 0.9.7.7 (signed upstream installer; USB 3.0 hubs restart)...');
  ExtractTemporaryFile('USBip-0.9.7.7-x64.exe');
  if not Exec(ExpandConstant('{tmp}\USBip-0.9.7.7-x64.exe'), '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP-',
              '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
    AddNote('Could not start the usbip-win2 installer. Install it yourself from ' +
      'https://github.com/vadimgrn/usbip-win2/releases/tag/v.0.9.7.7')
  else if ResultCode <> 0 then
    AddNote('The usbip-win2 installer returned code ' + IntToStr(ResultCode) + '. Install it yourself from ' +
      'https://github.com/vadimgrn/usbip-win2/releases/tag/v.0.9.7.7')
  else
    RestartNeeded := True;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep <> ssPostInstall then
    Exit;
  Notes := '';
  if WizardIsComponentSelected('usbipd') then
    InstallUsbipd
  else if WizardIsComponentSelected('server') and not FileExists(ExpandConstant('{#UsbipdPath}')) then
    AddNote('usbipd-win 5.3.0 is not installed and was not selected. wnusb Server needs it: ' +
      'https://github.com/dorssel/usbipd-win/releases/tag/v5.3.0');
  if WizardIsComponentSelected('usbip') then
    InstallUsbip
  else if WizardIsComponentSelected('client') and not FileExists(ExpandConstant('{#UsbipPath}')) then
    AddNote('usbip-win2 0.9.7.7 is not installed and was not selected. wnusb Client needs it: ' +
      'https://github.com/vadimgrn/usbip-win2/releases/tag/v.0.9.7.7');
  if RestartNeeded then
    AddNote('Restart Windows before first use so the USB drivers load.');
  if Notes <> '' then
    SuppressibleMsgBox(Notes + 'USB/IP traffic is not encrypted: use a trusted LAN only. ' +
      'Licences and source links: ' + ExpandConstant('{app}\licenses\SOURCES.txt'),
      mbInformation, MB_OK, IDOK);
end;

function NeedRestart(): Boolean;
begin
  Result := RestartNeeded;
end;
