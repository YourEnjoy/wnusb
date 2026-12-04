# wnusb

Share a real USB device from one Windows PC (server) to another (client) over the network. On the client the device shows up in Device Manager as the real thing: same VID/PID, strings and descriptors, and the vendor's own driver loads.

**Phase 0 contains no driver code.** It reuses two already-signed open-source USB/IP stacks as external processes and adds a small control app, `wnusb.exe`, on top:

| PC | Role | Upstream stack (pinned) | What runs |
| --- | --- | --- | --- |
| Server | owns the real USB device and shares it | [dorssel/usbipd-win](https://github.com/dorssel/usbipd-win) **v5.3.0** (GPL-3.0, wraps Oracle's VBoxUSB drivers) | `usbipd` Windows service (TCP 3240) + `usbipd.exe` + `wnusb.exe server ...` |
| Client | presents the virtual USB device | [vadimgrn/usbip-win2](https://github.com/vadimgrn/usbip-win2) **v.0.9.7.7** (BSD-2-Clause) | `usbip2_ude` + `usbip2_filter` drivers + `usbip.exe` + `wnusb.exe client ...` |

```
 Server PC                                   Client PC
 real USB device                             Device Manager: real VID/PID, strings, descriptors
   |                                            ^
 VBoxUSB drivers (signed)                    usbip2_ude / usbip2_filter (signed)
   |                                            |
 usbipd service  <--- USB/IP, TCP 3240 --->  usbip.exe attach
   ^                  (plain text!)             ^
 wnusb server ... (calls usbipd.exe)         wnusb client ... (calls usbip.exe)
```

Nothing is vendored. wnusb only runs the upstream CLIs, validates its arguments first, and parses their output.

## Pinned versions

| Component | Version | Tag / commit | Installer | SHA-256 |
| --- | --- | --- | --- | --- |
| usbipd-win (server) | 5.3.0 | `v5.3.0` / `aa3db8b8...` | [`usbipd-win_5.3.0_x64.msi`](https://github.com/dorssel/usbipd-win/releases/tag/v5.3.0) | `1c984914aec944de19b64eff232421439629699f8138e3ddc29301175bc6d938` |
| usbipd-win (server, ARM64) | 5.3.0 | same | `usbipd-win_5.3.0_arm64.msi` | `efd7c4eb99b144c1623e616064a7b262f83d0994b0d7fde16c95d4b07528b24d` |
| usbip-win2 (client) | 0.9.7.7 | `v.0.9.7.7` (note the dot) / `7c219953...` | [`USBip-0.9.7.7-x64.exe`](https://github.com/vadimgrn/usbip-win2/releases/tag/v.0.9.7.7) | `51620fa5f9f8be5932bc9d786deee557ce06d5407a99cab490dcfac71f185fea` |

The pins live in `internal/pins/pins.go`; `wnusb versions` prints them.

Why usbip-win2 0.9.7.7 and not the newer 0.9.8.x: the feasibility assessment recommends it, it is attestation-signed, and 0.9.7.8 had a spinlock regression (BSOD) while the 0.9.8.x notes say a large AI-assisted change set carries "a possibility of regression errors". Bump the pin deliberately after testing on hardware.

### Signing: test-signing is not required

- usbip-win2 releases since 0.9.7.5 no longer install the project's test certificate; the 0.9.7.7 release notes say the driver is attestation signed and the README says the drivers are WHLK certified. The 0.9.7.7 installer carries an Authenticode signature (checked here: the PE certificate table is present with a Microsoft chain; run `Get-AuthenticodeSignature` yourself, `scripts/fetch-upstream.ps1` prints it).
- usbipd-win ships Oracle's VirtualBox 7.2.2 `VBoxUSB`/`VBoxUSBMon` binaries with their original signed `.cat` files (see its `Drivers/README.md`).
- So `bcdedit /set testsigning on` is **not** needed and must **not** be used for this setup. If a PC has Secure Boot and HVCI on, that is the intended configuration. (I could not load the drivers in this build environment; the signing statements are from upstream.)
- Do not install usbipd-win on a PC that has Oracle VirtualBox installed without reading the usbipd-win docs; both use `VBoxUSBMon`.

## Install

Both PCs: Windows 10 1903+ x64 (Windows 11 fine). The client driver 0.9.7.7 is x64 only.

**Server PC** (elevated PowerShell):

```powershell
.\scripts\fetch-upstream.ps1 -Role server -Install     # downloads, verifies SHA-256, runs msiexec /qn
# or run usbipd-win_5.3.0_x64.msi by hand; `winget install usbipd` installs the latest, not the pin
```

The installer adds the `usbipd` service, `usbipd.exe` (PATH) and a Windows Firewall rule `usbipd` that allows TCP 3240 from the **local subnet only**. Reboot if `wnusb doctor` says the service is not running.

**Client PC** (elevated PowerShell). Create a System Restore point first. Installing restarts **every** USB 3.0 hub on the PC, so all USB devices blink off and on.

```powershell
.\scripts\fetch-upstream.ps1 -Role client -Install     # Inno Setup /VERYSILENT /NORESTART
```

Reboot afterwards (the installer is set to require a restart).

**wnusb.exe on both PCs**: download `wnusb-windows-amd64.exe` (or `-arm64`) from a CI run, or build it:

```sh
make build        # needs Go 1.22+; cross-compiles from any OS, output in dist/
```

Rename it to `wnusb.exe` and put it anywhere. It finds `usbipd.exe` / `usbip.exe` in their default install folders, then on `PATH`; override with `--usbipd-exe` / `--usbip-exe` or the env vars `WNUSB_USBIPD_EXE` / `WNUSB_USBIP_EXE`.

Why Go: one static `.exe` with no runtime to install on either PC, trivial cross-compilation (this repo is built and tested from Linux), and `os/exec` plus the standard test tooling make it easy to unit-test the control logic against mocked driver CLIs. The feasibility report names Go or Rust for the later TLS data-path proxy; Phase 0 choosing Go keeps that option open.

## Usage

Run `wnusb doctor --role server` / `--role client` first on each PC.

Server PC (elevated terminal; `bind` needs admin):

```powershell
wnusb server list                          # BUSID, VID:PID, state, attached client, description
wnusb server share --busid 1-2             # usbipd bind --busid 1-2   (persists across reboots)
wnusb server share --hardware-id 1a86:7523 # by VID:PID
wnusb server share --busid 1-2 --force     # only if usbipd says the host driver stack blocks sharing
wnusb server status                        # service state + shared/attached devices
wnusb server unshare --busid 1-2           # or --all; a client sees a surprise removal
```

Client PC (elevated terminal):

```powershell
wnusb client list   --host 192.168.1.10                   # devices the server exports
wnusb client attach --host 192.168.1.10 --busid 1-2       # prints the virtual hub port, e.g. 1
wnusb client status                                       # attached virtual devices
wnusb client detach --port 1                              # or --all
wnusb client stop-attach --host 192.168.1.10 --busid 1-2  # cancel upstream's automatic re-attach (or --all)
```

Add `--dry-run` anywhere before the role to print the exact upstream command line instead of running it. `--tcp-port N` selects a non-default usbipd port.

### Which upstream command each wnusb command runs

| wnusb | Upstream command (pinned CLI) |
| --- | --- |
| `server list` / `status` | `usbipd state` (JSON), `sc.exe query usbipd` |
| `server share --busid B [--force]` | `usbipd bind --busid B [--force]` |
| `server share --hardware-id V:P` | `usbipd bind --hardware-id V:P [--force]` |
| `server unshare --busid B` / `--all` | `usbipd unbind --busid B` / `usbipd unbind --all` |
| `client list --host H` | `usbip list --remote H` |
| `client attach --host H --busid B` | `usbip attach --remote H --bus-id B --terse` (`--once` with `--once`) |
| `client detach --port N` / `--all` | `usbip detach --port N` / `usbip detach --all` |
| `client stop-attach` | `usbip attach --remote H --bus-id B --stop` / `usbip attach --stop-all` |
| `client status` | `usbip port` |
| `doctor` | `usbipd --help` (first line is the version), `usbip --version`, `usbipd state`, `usbip port` |

`usbipd attach` is not used: upstream implements it for WSL only. `--tcp-port` is a global `usbip` option and is placed before the subcommand. `scripts/verify-upstream-cli.sh` clones the pinned tags, checks the commit hashes and asserts that every option and output format wnusb depends on exists in the upstream sources (it runs in CI).

## Two-PC manual test

Prerequisites: both PCs on the same subnet (the upstream firewall rule only admits the local subnet), both stacks installed and rebooted, `wnusb doctor` green on each. Use a separate scratch PC or a spare device for the first run, never your only keyboard or mouse. Sharing makes the server PC lose the device while it is attached.

Try device classes in this order (easiest first, from the feasibility tiers):

1. **USB-serial adapter** (CH340, CP210x, FTDI). Control + bulk + interrupt only.
   - Server: `wnusb server list`, note the BUSID, `wnusb server share --busid <B>`.
   - Client: `wnusb client list --host <server-ip>`, then `wnusb client attach --host <server-ip> --busid <B>`.
   - Check: Device Manager on the client shows the adapter under *Ports (COM & LPT)* with the vendor's driver, and *Details > Hardware Ids* shows `USB\VID_xxxx&PID_yyyy`, equal to the server's. Compare descriptors with USBView on both PCs. Open the COM port in a terminal program, loop TX to RX or talk to a target, and check data both ways.
   - Known risk: older FTDI drivers use vendor-class URBs that UdeCx may reject (usbip-win2 issue 167). If it fails with an FTDI chip, retry with CH340/CP210x before blaming wnusb.
2. **HID** (a spare USB keyboard, barcode scanner, or gamepad). Interrupt endpoints.
   - Same share/attach flow. Check: appears under *Human Interface Devices* on the client, keystrokes or button reports arrive on the client, and the server no longer reacts to the device while attached.
3. **Mass storage** (a spare USB stick, no important data). Control + bulk.
   - Same flow. Check: a drive letter appears on the client, copy a file in and out, safely eject on the client, then `wnusb client detach --port <N>`. A stick still mounted when the link drops can be corrupted.
   - Large copies are more sensitive to network hiccups; UASP drives fall back to bulk-only transport.

Teardown: `wnusb client detach --all` on the client, `wnusb server unshare --all` on the server. Unshare returns the device to the server PC's own drivers (a reboot may be requested by usbipd after force-bound devices).

Not expected to work in Phase 0: webcams and audio (isochronous), USB 3.x capture cards, devices relying on USB 3 streams, anti-cheat or dongle schemes that detect virtual controllers. See the feasibility report tiers 3 and 4.

## Security gap (read before using on a shared network)

USB/IP as shipped by both upstreams is **plain TCP on port 3240 with no encryption and no authentication**. In Phase 0 wnusb does not change the data path:

- Anyone who can reach port 3240 on the server can list the *bound* devices and attach one: read a shared drive, use a shared security key, or (the other direction, a malicious server) feed crafted descriptors to the client driver.
- Traffic, including typed keystrokes, serial data and file contents, is readable and modifiable on the path.
- Mitigations until the TLS follow-up: use only on a trusted, isolated LAN or inside a VPN; share only while testing (`unshare --all` afterwards); narrow the upstream firewall rule to the client, for example (elevated, not exercised here) `netsh advfirewall firewall set rule name="usbipd" new remoteip=<client-ip>`; do not port-forward 3240.

The planned follow-up (feasibility report, phase 0/1) is a TLS 1.3 + mTLS tunnel: the client's `usbip.exe attach` would target a local wnusb proxy on loopback, which tunnels to a wnusb proxy next to the server's loopback usbipd.

## What was and was not tested

Done in the dev VM (Linux, cross-compiled to Windows):

- `go vet`, `go test -race ./...`: argv construction for every command, argument validation (option-like values never reach an upstream CLI), parsers for `usbipd state` JSON and for `usbip list/port/attach --terse` output (fixtures reproduce the upstream formatting code), doctor logic, error and admin-rights hints, the dry-run mode.
- The real process runner against stand-in `usbipd`/`usbip` scripts (`internal/cli/e2e_test.go`).
- `scripts/verify-upstream-cli.sh` against the pinned upstream sources: both commit hashes match, and all options, subcommands, output formats, the state JSON fields, TCP 3240, the local-subnet firewall scope and the `usbipd` service name exist in those sources.
- Installer SHA-256 values match the real release assets.
- Windows binaries build for amd64 and arm64.

**Not tested: any real USB hardware, any Windows machine, both upstream installers, driver loading, the network path between two PCs, Device Manager contents, HVCI/Secure Boot behaviour.** Those are exactly what the manual test above is for. Output parsing is checked against the upstream source code, not against real captured output, so the first hardware run is also the first real validation of the parsers; `--dry-run` and the raw upstream CLIs are the fallback.

## Layout

```
cmd/wnusb/               entry point
internal/cli/            command dispatch, tables, doctor
internal/usbipd/         usbipd.exe wrapper + state JSON parser
internal/usbip/          usbip.exe wrapper + list/port/attach parsers
internal/runner/         process runner, dry-run runner
internal/validate/       busid / host / port validation
internal/pins/           pinned upstream versions
internal/testutil/       scripted mock of the upstream CLIs
scripts/                 fetch-upstream.ps1, verify-upstream-cli.sh
THIRD_PARTY.md           upstream licenses and distribution notes
```

See [THIRD_PARTY.md](THIRD_PARTY.md) for licensing of the reused stacks.
