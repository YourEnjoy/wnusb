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
; Languages: English (default) and Simplified Chinese (vendored Unofficial ChineseSimplified.isl from Inno Setup 6.3 + CustomMessages).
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
ShowLanguageDialog=auto

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "zh"; MessagesFile: "languages\ChineseSimplified.isl"

[CustomMessages]
en.TypeBoth=Server and Client (one PC that does both)
en.TypeServer=Server only (the PC the USB device is plugged into)
en.TypeClient=Client only (the PC that uses the remote device)
en.TypeCustom=Custom
en.CompServer=wnusb Server app
en.CompClient=wnusb Client app
en.CompUsbipd=usbipd-win 5.3.0 (signed upstream driver stack for sharing; installed silently)
en.CompUsbip=usbip-win2 0.9.7.7 (signed upstream driver stack for attaching; installed silently, restarts the PC)
en.IconLicenses=wnusb licenses and source links
en.IconUninstall=Uninstall wnusb
en.UsbipdAlready=usbipd-win is already installed; it was left untouched. wnusb is only verified against 5.3.0.
en.UsbipdInstalling=Installing usbipd-win 5.3.0 (signed upstream installer)...
en.UsbipdMsiexecFail=Could not start msiexec for usbipd-win. Install %1 from https://github.com/dorssel/usbipd-win/releases/tag/v5.3.0 yourself.
en.UsbipdRestart=usbipd-win was installed; restart Windows before sharing devices.
en.UsbipdFailed=The usbipd-win installer returned code %1. Install %2 from https://github.com/dorssel/usbipd-win/releases/tag/v5.3.0 yourself.
en.UsbipAlready=usbip-win2 is already installed; it was left untouched. wnusb is only verified against 0.9.7.7.
en.UsbipArm64=usbip-win2 0.9.7.7 only ships an x64 driver and was NOT installed on this ARM64 PC.
en.UsbipInstalling=Installing usbip-win2 0.9.7.7 (signed upstream installer; USB 3.0 hubs restart)...
en.UsbipStartFail=Could not start the usbip-win2 installer. Install it yourself from https://github.com/vadimgrn/usbip-win2/releases/tag/v.0.9.7.7
en.UsbipFailed=The usbip-win2 installer returned code %1. Install it yourself from https://github.com/vadimgrn/usbip-win2/releases/tag/v.0.9.7.7
en.UsbipdMissing=usbipd-win 5.3.0 is not installed and was not selected. wnusb Server needs it: https://github.com/dorssel/usbipd-win/releases/tag/v5.3.0
en.UsbipMissing=usbip-win2 0.9.7.7 is not installed and was not selected. wnusb Client needs it: https://github.com/vadimgrn/usbip-win2/releases/tag/v.0.9.7.7
en.NeedRestartNote=Restart Windows before first use so the USB drivers load.
en.NotesFooter=USB/IP traffic is not encrypted: use a trusted LAN only. Licences and source links: %1

zh.TypeBoth=服务器和客户端（同一台电脑兼任两者）
zh.TypeServer=仅服务器（插入 USB 设备的电脑）
zh.TypeClient=仅客户端（使用远程设备的电脑）
zh.TypeCustom=自定义
zh.CompServer=wnusb 服务器应用
zh.CompClient=wnusb 客户端应用
zh.CompUsbipd=usbipd-win 5.3.0（用于共享的已签名上游驱动栈；静默安装）
zh.CompUsbip=usbip-win2 0.9.7.7（用于附加的已签名上游驱动栈；静默安装，会重启电脑）
zh.IconLicenses=wnusb 许可与源码链接
zh.IconUninstall=卸载 wnusb
zh.UsbipdAlready=usbipd-win 已安装，保持不动。wnusb 仅针对 5.3.0 验证。
zh.UsbipdInstalling=正在安装 usbipd-win 5.3.0（已签名上游安装包）...
zh.UsbipdMsiexecFail=无法启动 msiexec 安装 usbipd-win。请自行从 https://github.com/dorssel/usbipd-win/releases/tag/v5.3.0 安装 %1。
zh.UsbipdRestart=usbipd-win 已安装；共享设备前请先重启 Windows。
zh.UsbipdFailed=usbipd-win 安装程序返回代码 %1。请自行从 https://github.com/dorssel/usbipd-win/releases/tag/v5.3.0 安装 %2。
zh.UsbipAlready=usbip-win2 已安装，保持不动。wnusb 仅针对 0.9.7.7 验证。
zh.UsbipArm64=usbip-win2 0.9.7.7 仅提供 x64 驱动，未在此 ARM64 电脑上安装。
zh.UsbipInstalling=正在安装 usbip-win2 0.9.7.7（已签名上游安装包；会重启 USB 3.0 集线器）...
zh.UsbipStartFail=无法启动 usbip-win2 安装程序。请自行从 https://github.com/vadimgrn/usbip-win2/releases/tag/v.0.9.7.7 安装。
zh.UsbipFailed=usbip-win2 安装程序返回代码 %1。请自行从 https://github.com/vadimgrn/usbip-win2/releases/tag/v.0.9.7.7 安装。
zh.UsbipdMissing=未安装且未选择 usbipd-win 5.3.0。wnusb 服务器需要它：https://github.com/dorssel/usbipd-win/releases/tag/v5.3.0
zh.UsbipMissing=未安装且未选择 usbip-win2 0.9.7.7。wnusb 客户端需要它：https://github.com/vadimgrn/usbip-win2/releases/tag/v.0.9.7.7
zh.NeedRestartNote=首次使用前请重启 Windows，以便加载 USB 驱动。
zh.NotesFooter=USB/IP 流量未加密：请仅在可信局域网中使用。许可与源码链接：%1

[Types]
Name: "both"; Description: "{cm:TypeBoth}"
Name: "server"; Description: "{cm:TypeServer}"
Name: "client"; Description: "{cm:TypeClient}"
Name: "custom"; Description: "{cm:TypeCustom}"; Flags: iscustom

[Components]
Name: "server"; Description: "{cm:CompServer}"; Types: both server custom
Name: "client"; Description: "{cm:CompClient}"; Types: both client custom
Name: "usbipd"; Description: "{cm:CompUsbipd}"; Types: both server custom
Name: "usbip"; Description: "{cm:CompUsbip}"; Types: both client custom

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
Name: "{group}\{cm:IconLicenses}"; Filename: "{app}\licenses\SOURCES.txt"
Name: "{group}\{cm:IconUninstall}"; Filename: "{uninstallexe}"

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

procedure InstallUsbipd;
var
  FileName: String;
  ResultCode: Integer;
begin
  if FileExists(ExpandConstant('{#UsbipdPath}')) then
  begin
    AddNote(CustomMessage('UsbipdAlready'));
    Exit;
  end;
  if IsArm64 then
    FileName := 'usbipd-win_5.3.0_arm64.msi'
  else
    FileName := 'usbipd-win_5.3.0_x64.msi';
  Status(CustomMessage('UsbipdInstalling'));
  ExtractTemporaryFile(FileName);
  if not Exec(ExpandConstant('{sys}\msiexec.exe'), '/i "' + ExpandConstant('{tmp}\') + FileName + '" /qn /norestart',
              '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
    AddNote(FmtMessage(CustomMessage('UsbipdMsiexecFail'), [FileName]))
  else if ResultCode = 3010 then
  begin
    RestartNeeded := True;
    AddNote(CustomMessage('UsbipdRestart'));
  end
  else if ResultCode <> 0 then
    AddNote(FmtMessage(CustomMessage('UsbipdFailed'), [IntToStr(ResultCode), FileName]));
end;

procedure InstallUsbip;
var
  ResultCode: Integer;
begin
  if FileExists(ExpandConstant('{#UsbipPath}')) then
  begin
    AddNote(CustomMessage('UsbipAlready'));
    Exit;
  end;
  if IsArm64 then
  begin
    AddNote(CustomMessage('UsbipArm64'));
    Exit;
  end;
  Status(CustomMessage('UsbipInstalling'));
  ExtractTemporaryFile('USBip-0.9.7.7-x64.exe');
  if not Exec(ExpandConstant('{tmp}\USBip-0.9.7.7-x64.exe'), '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP-',
              '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
    AddNote(CustomMessage('UsbipStartFail'))
  else if ResultCode <> 0 then
    AddNote(FmtMessage(CustomMessage('UsbipFailed'), [IntToStr(ResultCode)]))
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
    AddNote(CustomMessage('UsbipdMissing'));
  if WizardIsComponentSelected('usbip') then
    InstallUsbip
  else if WizardIsComponentSelected('client') and not FileExists(ExpandConstant('{#UsbipPath}')) then
    AddNote(CustomMessage('UsbipMissing'));
  if RestartNeeded then
    AddNote(CustomMessage('NeedRestartNote'));
  if Notes <> '' then
    SuppressibleMsgBox(Notes + FmtMessage(CustomMessage('NotesFooter'), [ExpandConstant('{app}\licenses\SOURCES.txt')]),
      mbInformation, MB_OK, IDOK);
end;

function NeedRestart(): Boolean;
begin
  Result := RestartNeeded;
end;
