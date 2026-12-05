# wnusb

Share a real USB device from one Windows PC (server) to another (client) over the network. On the client the device shows up in Device Manager as the real thing: same VID/PID, strings and descriptors, and the vendor's own driver loads.

**There is no driver code in this repository.** wnusb reuses two already-signed open-source USB/IP stacks as external processes and adds two small Qt 6 / C++ desktop apps on top. No terminal is needed to use them.

| PC | App | Upstream stack (pinned; bundled unmodified in the setup) | What the app does |
| --- | --- | --- | --- |
| Server (the USB device is plugged in here) | `wnusb-server.exe` | [dorssel/usbipd-win](https://github.com/dorssel/usbipd-win) **v5.3.0** (GPL-3.0, wraps Oracle's VBoxUSB drivers) | lists the real USB devices, **Share** / **Unshare** |
| Client (uses the remote device) | `wnusb-client.exe` | [vadimgrn/usbip-win2](https://github.com/vadimgrn/usbip-win2) **v.0.9.7.7** (BSD-2-Clause, signed UDE driver) | lists the server's shared devices, **Attach** / **Detach**, shows what is attached |

```
 Server PC                                   Client PC
 real USB device                             Device Manager: real VID/PID, strings, descriptors
   |                                            ^
 VBoxUSB drivers (signed)                    usbip2_ude / usbip2_filter (signed)
   |                                            |
 usbipd service  <--- USB/IP, TCP 3240 --->  usbip.exe attach
   ^                  (PLAIN TEXT!)             ^
 wnusb-server.exe (runs usbipd.exe)          wnusb-client.exe (runs usbip.exe)
```

The real device stays owned by the server PC while it is only *shared*; it is handed to a client while that client is attached. Nothing is vendored: the apps run the upstream CLIs as external processes, validate every value before it reaches a command line, and parse the output. The data path is the unchanged upstream USB/IP protocol on TCP 3240.

## Security gap (read before using on a shared network)

USB/IP as shipped by both upstreams is **plain TCP on port 3240 with no encryption and no authentication**. wnusb does not change the data path, and both apps show this warning at the top of their window.

- Anyone who can reach port 3240 on the server can list the *shared* devices and attach one: read a shared drive, use a shared security key, or (the other direction, a malicious server) feed crafted descriptors to the client driver.
- Traffic, including typed keystrokes, serial data and file contents, is readable and modifiable on the path.
- Mitigations until the TLS follow-up: use only on a trusted, isolated LAN or inside a VPN; share only while testing and **Unshare all** afterwards; narrow the upstream firewall rule to the client, for example (elevated, not exercised here) `netsh advfirewall firewall set rule name="usbipd" new remoteip=<client-ip>`; never port-forward 3240.

The planned follow-up (feasibility report) is a TLS 1.3 + mTLS tunnel: the client's `usbip attach` would target a local wnusb proxy on loopback, which tunnels to a proxy next to the server's loopback usbipd.

## Pinned versions

The pins live in [`cmake/pins.cmake`](cmake/pins.cmake) (compiled into the apps, and read by `scripts/verify-upstream-cli.sh`). Each app shows whether the installed upstream tool matches its pin and warns if it does not.

| Component | Version | Tag / commit | Installer | SHA-256 |
| --- | --- | --- | --- | --- |
| usbipd-win (server) | 5.3.0 | `v5.3.0` / `aa3db8b8...` | [`usbipd-win_5.3.0_x64.msi`](https://github.com/dorssel/usbipd-win/releases/tag/v5.3.0) | `1c984914aec944de19b64eff232421439629699f8138e3ddc29301175bc6d938` |
| usbipd-win (server, ARM64) | 5.3.0 | same | `usbipd-win_5.3.0_arm64.msi` | `efd7c4eb99b144c1623e616064a7b262f83d0994b0d7fde16c95d4b07528b24d` |
| usbip-win2 (client) | 0.9.7.7 | `v.0.9.7.7` (note the dot) / `7c219953...` | [`USBip-0.9.7.7-x64.exe`](https://github.com/vadimgrn/usbip-win2/releases/tag/v.0.9.7.7) | `51620fa5f9f8be5932bc9d786deee557ce06d5407a99cab490dcfac71f185fea` |

Why usbip-win2 0.9.7.7 and not the newer 0.9.8.x: the feasibility assessment recommends it, it is attestation-signed, and 0.9.7.8 had a spinlock regression (BSOD) while the 0.9.8.x notes say a large AI-assisted change set carries "a possibility of regression errors". Bump the pin deliberately after testing on hardware.

### Signing: test-signing is not required

- usbip-win2 releases since 0.9.7.5 no longer install the project's test certificate; the 0.9.7.7 release notes say the driver is attestation signed and the README says the drivers are WHLK certified. The 0.9.7.7 installer carries an Authenticode signature with a Microsoft chain (the PE certificate table was checked; run `Get-AuthenticodeSignature` yourself, `scripts/fetch-upstream.ps1` prints it).
- usbipd-win ships Oracle's VirtualBox 7.2.2 `VBoxUSB`/`VBoxUSBMon` binaries with their original signed `.cat` files (see its `Drivers/README.md`).
- So `bcdedit /set testsigning on` is **not** needed and must **not** be used. These signing statements come from upstream; driver loading was not exercised here (see "What was and was not tested").
- Do not install usbipd-win on a PC that has Oracle VirtualBox installed without reading the usbipd-win docs; both use `VBoxUSBMon`.

## Install

Both PCs: Windows 10 1903+ x64 (Windows 11 fine; usbipd-win also supports ARM64, usbip-win2 0.9.7.7 is x64 only). The setup asks for administrator rights.

**Recommended: run `wnusb-setup-<version>.exe`** from the [GitHub Releases](https://github.com/YourEnjoy/wnusb/releases) page. It bundles the two signed upstream installers, unmodified, and installs them silently together with the apps:

| Setup type | Installs |
| --- | --- |
| Server only | wnusb Server + usbipd-win 5.3.0 (`msiexec /i ... /qn /norestart`) |
| Client only | wnusb Client + usbip-win2 0.9.7.7 (`/VERYSILENT /SUPPRESSMSGBOXES /NORESTART`) |
| Both | everything (one PC that shares and attaches) |

You can untick the two upstream components in a custom install. Notes:

- If `usbipd.exe` / `usbip.exe` is already in its default folder the bundled installer is **skipped** and the existing install is left untouched (the apps warn if its version differs from the pin).
- usbip-win2 restarts every USB 3.0 hub while installing (USB devices blink off and on) and its installer requires a Windows restart; wnusb setup asks for it at the end. Create a System Restore point first.
- Upstream installer failures do not abort wnusb setup; a message names the release to install by hand.
- `licenses\` next to the apps holds the upstream license texts, the GPL declaration for the VirtualBox drivers and `SOURCES.txt` with links to the exact upstream source tags (see "Bundled upstream components" below).
- Silent run: `wnusb-setup-<version>.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /TYPE=server` (or `client`, `both`).

**Alternative: install the upstream stacks yourself** from their signed releases, then copy the `windeployqt` folder (see "Build"). Elevated PowerShell:

```powershell
.\scripts\fetch-upstream.ps1 -Role server -Install     # downloads, verifies SHA-256, runs msiexec /qn
.\scripts\fetch-upstream.ps1 -Role client -Install     # Inno Setup /VERYSILENT /NORESTART
```

The usbipd-win MSI adds the `usbipd` service, `usbipd.exe` and a Windows Firewall rule that allows TCP 3240 from the **local subnet only**. Reboot if the Server app says the service is not running.

The apps find `usbipd.exe` / `usbip.exe` in their default install folders (`C:\Program Files\usbipd-win\`, `C:\Program Files\USBip\`), then on `PATH`. Override with **Tools > ... location** in the window or the environment variables `WNUSB_USBIPD_EXE` / `WNUSB_USBIP_EXE`.

### Bundled upstream components (licenses and source)

| Component | Licence | Exact source |
| --- | --- | --- |
| usbipd-win 5.3.0 (+ Oracle VirtualBox 7.2.2 `VBoxUSB`/`VBoxUSBMon` drivers) | GPL-3.0-only (drivers: GPL-3.0) | [tag v5.3.0](https://github.com/dorssel/usbipd-win/tree/v5.3.0), commit `aa3db8b8...`; VirtualBox source: <https://download.virtualbox.org/virtualbox/7.2.2/> |
| usbip-win2 0.9.7.7 | BSD-2-Clause | [tag v.0.9.7.7](https://github.com/vadimgrn/usbip-win2/tree/v.0.9.7.7), commit `7c219953...` |

They are redistributed as the **unmodified official release assets**; `scripts/fetch-upstream.ps1 -Role all` downloads them in CI, verifies the SHA-256 values in the pins table above and aborts on a mismatch. No upstream source or kernel code is in this repository. See [THIRD_PARTY.md](THIRD_PARTY.md).

## Language

The Server and Client UIs ship **English** (source) and **Simplified Chinese**. They follow the Windows display language on first run. Switch at any time with **Language → Follow system / English / 简体中文**; the choice is saved in the app settings (`ui/language`). The setup wizard also offers English and 简体中文 (Inno Setup built-in).

## Use

**Server app** (`wnusb-server.exe`; asks for administrator rights because `usbipd bind` needs them). It lists every USB device with Bus ID, VID:PID, state (Not shared / Shared / Shared (forced) / Shared (unplugged) / Attached), the attached client and the description. Select a row:

- **Share** runs `usbipd bind --busid B` (persists across reboots; the device stays usable on this PC until a client attaches it).
- **Share (force)** runs `usbipd bind --busid B --force`, only for devices where plain Share fails. This PC cannot use the device at all until it is unshared.
- **Unshare** runs `usbipd unbind --busid B`; **Unshare all** runs `usbipd unbind --all` (also clears shared devices that are currently unplugged). A client sees a surprise removal if it is attached.
- The top of the window shows whether `usbipd.exe` is found, matches the pin, and the `usbipd` service is running. The list refreshes every 5 seconds. Every command and its result is shown in the log pane.

**Client app** (`wnusb-client.exe`; normal user rights are enough for the app, the upstream tool may still ask for elevation). Enter the server's address and port (default 3240), click **List server devices**, select a device and click **Attach selected**. The lower table shows what is attached on this PC (virtual port, VID:PID, speed, server and bus ID); select a row and click **Detach selected**, or **Detach all**. **Open Device Manager** opens `devmgmt.msc`. Tick "Do not retry automatically" to pass `--once`; Tools > "Stop all automatic re-attach attempts" runs `usbip attach --stop-all`.

### Which upstream command each button runs

| App | Button | Upstream command (pinned CLI) |
| --- | --- | --- |
| Server | Refresh / list | `usbipd state` (JSON), `sc.exe query usbipd`, `usbipd --help` (first line = version) |
| Server | Share [/ force] | `usbipd bind --busid B [--force]` |
| Server | Unshare / Unshare all | `usbipd unbind --busid B` / `usbipd unbind --all` |
| Client | List server devices | `usbip [--tcp-port N] list --remote H` |
| Client | Attach selected | `usbip [--tcp-port N] attach --remote H --bus-id B --terse [--once]` |
| Client | Detach selected / all | `usbip detach --port N` / `usbip detach --all` |
| Client | (refresh, automatic) | `usbip port`, `usbip --version` |
| Client | Tools > stop re-attach | `usbip attach --stop-all` |

`usbipd attach` is not used: upstream implements it for WSL only. `--tcp-port` is a global `usbip` option and is placed before the subcommand. `scripts/verify-upstream-cli.sh` clones the pinned tags, checks the commit hashes and asserts that every option and output format the apps depend on exists in the upstream sources (it runs in CI).

## Build

Requirements: CMake 3.21+, Qt 6.4+ (Widgets, Network, Test) and a C++17 compiler. CI builds with Qt 6.8 / MSVC 2022 on Windows and the distribution's Qt 6 / GCC on Linux.

Windows (x64, "x64 Native Tools" prompt for MSVC 2022, Qt in `PATH`, e.g. via the Qt online installer or `aqtinstall`):

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
mkdir stage
copy build\bin\wnusb-server.exe stage\
copy build\bin\wnusb-client.exe stage\
windeployqt --release --translations zh_CN --compiler-runtime stage\wnusb-server.exe stage\wnusb-client.exe
```

`stage\` is then a self-contained folder with both apps. The Server executable carries a `requireAdministrator` manifest (MSVC linker option; an `.rc` manifest is used for MinGW), the Client uses `asInvoker`.

Linux (build and unit tests only; the apps need the Windows upstream tools to do real work):

```sh
sudo apt-get install cmake ninja-build g++ qt6-base-dev libgl1-mesa-dev
cmake -S . -B build -G Ninja && cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

Tests use Qt Test with a fake `ICommandRunner` that stands in for `usbipd.exe` / `usbip.exe` (argv assertions, parsers fed with fixtures reproducing the upstream output formats, validation rejections, error hints, the real `ProcessRunner` against stand-in processes, and the two main windows driven offscreen).

## Installer

[`installer/wnusb.iss`](installer/wnusb.iss) is an **Inno Setup 6.3+** script. Why Inno Setup rather than WiX or the Qt Installer Framework:

- It is the same tool usbip-win2 itself uses, so the two-installer experience on the client is consistent.
- One scriptable file, a single self-contained `setup.exe`, Server/Client component selection, silent child installers (`Exec` + result-code checks), Start Menu shortcuts and an optional restart prompt in a few lines; no XML toolchain (WiX) and no separate framework to ship and sign (QtIFW).
- `iscc` is preinstalled on GitHub's Windows runners, so CI can build it.

The script embeds the `windeployqt` output, the verified upstream installers and the license texts. Build it (after the "Build" steps) with:

```bat
powershell -File scripts\fetch-upstream.ps1 -Role all
iscc /DSourceDir=%CD%\stage /DUpstreamDir=%CD%\dist\upstream /DLicenseDir=%CD%\dist\licenses /DAppVersion=0.1.1 installer\wnusb.iss
```

Releases are built by [`.github/workflows/release.yml`](.github/workflows/release.yml) when an annotated `v*` tag is pushed; it publishes the setup as a GitHub pre-release.

**Installer status: compiles, not installed or run.** CI (GitHub-hosted `windows-2022`) compiles it with `iscc`. Nobody has run that setup.exe, so install/uninstall, the silent msiexec / usbip-win2 installs, restart handling, shortcuts and the manifest elevation prompt are unverified. It is not "tested" until a run on a cloud Windows machine exists.

## Two-PC test (still to do on two cloud Windows machines)

Prerequisites: **two separate cloud Windows machines (one server, one client) on the same subnet** (the upstream firewall rule only admits the local subnet) that can load the Windows USB drivers and can receive a USB device on the server side, both upstream stacks installed and the PCs rebooted, wnusb installed. Do not use anyone's personal PC. Use a spare device for the first run, never your only keyboard or mouse.

Try device classes in this order (easiest first, from the feasibility tiers):

1. **USB-serial adapter** (CH340, CP210x, FTDI). Control + bulk + interrupt only.
   - Server app: select the adapter, **Share**. Client app: enter the server address, **List server devices**, select it, **Attach selected**.
   - Check: Device Manager on the client shows the adapter under *Ports (COM & LPT)* with the vendor's driver, and *Details > Hardware Ids* shows `USB\VID_xxxx&PID_yyyy`, equal to the server's. Compare descriptors with USBView on both PCs. Open the COM port in a terminal program and check data both ways.
   - Known risk: older FTDI drivers use vendor-class URBs that UdeCx may reject (usbip-win2 issue 167). If it fails with an FTDI chip, retry with CH340/CP210x before blaming wnusb.
2. **HID** (a spare USB keyboard, barcode scanner, or gamepad). Interrupt endpoints. Same flow. Check: appears under *Human Interface Devices* on the client, keystrokes or button reports arrive on the client, and the server no longer reacts while attached.
3. **Mass storage** (a spare stick, no important data). Control + bulk. Same flow. Check: a drive letter appears on the client, copy a file in and out, safely eject on the client, then **Detach**. A stick still mounted when the link drops can be corrupted.

Teardown: **Detach all** on the client, **Unshare all** on the server.

Not expected to work in this phase: webcams and audio (isochronous), USB 3.x capture cards, devices relying on USB 3 streams, anti-cheat or dongle schemes that detect virtual controllers.

## What was and was not tested

Done in the Linux dev VM (Qt 6.4.2, GCC 13, offscreen platform):

- On a GitHub-hosted Windows runner (CI job `windows`, MSVC 2022, Qt 6.8): the apps build, all 5 Qt Test executables pass (mocked upstream CLIs, offscreen), `windeployqt` runs and `iscc` compiles the installer. Nothing is launched with real upstream tools there.
- The Qt build is warning-free with `-Wall -Wextra -Wpedantic`; 5 Qt Test executables pass: argv construction for every command, validation (option-like values never reach an upstream CLI), parsers for `usbipd state` JSON and `usbip list` / `port` / `attach --terse` output, error and administrator-rights hints, the real process runner (timeout, exit codes, no shell interpretation), tool-location order, and offscreen GUI tests of both windows against a fake runner.
- `scripts/verify-upstream-cli.sh` against the pinned upstream sources: both commit hashes match, and all options, subcommands, output formats, the state JSON fields, TCP 3240, the local-subnet firewall scope and the `usbipd` service name exist in those sources.
- Installer SHA-256 values match the real release assets.

**Not tested:**

- Running the Windows apps: the `requireAdministrator` manifest prompt, `CREATE_NO_WINDOW` handling and the Windows look of the windows are unverified (the CI runner only builds and runs unit tests).
- Installing or running the installer (`installer/wnusb.iss`), including the silent upstream installs: it compiles in CI, nothing more.
- Any real USB hardware, both upstream installers, **Windows driver loading**, the network path between two PCs, Device Manager contents, HVCI / Secure Boot behaviour. The Linux VM cannot run the Windows USB drivers, so this requires **two cloud Windows machines** (one server, one client); the steps are in "Two-PC test". Nothing was run on any personal or self-hosted PC.
- Output parsing is checked against the upstream source code, not against real captured output, so the first run on Windows is also the first real validation of the parsers.

## Layout

```
cmake/pins.cmake         pinned upstream versions (single source of truth)
src/core/                command runner, validation, usbipd and usbip wrappers + parsers (no GUI)
src/ui/                  shared widgets (security banner, log pane, program-location dialog)
src/server/              wnusb-server app
src/client/              wnusb-client app
packaging/windows/       Server manifest for MinGW builds
installer/wnusb.iss      Inno Setup script (bundles the verified upstream installers)
translations/           English source + zh_CN Qt catalogs (.ts/.qm)
installer/licenses/      SOURCES.txt: upstream source tags and GPL written offer
tests/                   Qt Test suites + fake upstream CLI
scripts/                 fetch-upstream.ps1, verify-upstream-cli.sh
THIRD_PARTY.md           upstream and Qt licenses, distribution notes
```
