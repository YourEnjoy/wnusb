#!/usr/bin/env bash
# Verifies that every upstream command line, option and output format wnusb
# relies on exists in the pinned upstream sources. Needs network + git.
# Usage: scripts/verify-upstream-cli.sh [workdir]
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
pins="$root/internal/pins/pins.go"
pin() { sed -n "s/^[[:space:]]*$1[[:space:]]*=[[:space:]]*\"\(.*\)\"/\1/p" "$pins"; }

work="${1:-$(mktemp -d)}"
fail=0
check() { # file needle description
  if grep -qF -- "$2" "$1"; then echo "ok   $3"; else echo "FAIL $3 (missing: $2 in ${1#$work/})"; fail=1; fi
}
fetch() { # name url tag commit
  [ -d "$work/$1" ] || git clone -q --depth 1 --branch "$3" "$2" "$work/$1" 2>/dev/null
  local got; got="$(git -C "$work/$1" rev-parse HEAD)"
  if [ "$got" = "$4" ]; then echo "ok   $1 $3 is commit $4"; else echo "FAIL $1 $3 is $got, pinned $4"; fail=1; fi
}

fetch usbipd-win https://github.com/dorssel/usbipd-win.git "$(pin UsbipdWinTag)" "$(pin UsbipdWinCommit)"
fetch usbip-win2 https://github.com/vadimgrn/usbip-win2.git "$(pin UsbipWin2Tag)" "$(pin UsbipWin2Commit)"

d="$work/usbipd-win"
p="$d/Usbipd/Program.cs"
echo "--- usbipd-win CLI used by internal/usbipd"
check "$p" 'new Command("bind"' 'usbipd bind'
check "$p" 'new Command("unbind"' 'usbipd unbind'
check "$p" 'new Command("state"' 'usbipd state'
check "$p" 'new Option<BusId>("--busid", "-b")' '--busid'
check "$p" 'new Option<VidPid>("--hardware-id", "-i")' '--hardware-id'
check "$p" 'new Option<bool>("--force", "-f")' 'bind --force'
check "$p" 'new Option<bool>("--all", "-a")' 'unbind --all'
check "$p" 'Currently, only WSL is supported' '`usbipd attach` is WSL-only (so wnusb does not use it)'
check "$p" 'WriteLine($"{Product} {GitVersionInformation.MajorMinorPatch}")' '`usbipd --help` first line is "<product> <version>"'
check "$d/Usbipd/CommandHandlersCli.cs" 'WriteIndented = true' 'state output is indented JSON'
check "$d/Usbipd.Automation/Device.cs" 'JsonPropertyOrder' 'state JSON property model (PascalCase names)'
for f in InstanceId Description IsForced PersistedGuid ClientIPAddress; do check "$d/Usbipd.Automation/Device.cs" "$f" "state field $f"; done
check "$d/Usbipd.Automation/Device.cs" 'BusId' 'state field BusId'
check "$d/Installer/Server.wxs" 'Port="3240"' 'server listens on TCP 3240'
check "$d/Installer/Server.wxs" 'Scope="localSubnet"' 'upstream firewall rule is local-subnet scoped'
check "$d/Installer/Server.wxs" 'Name="usbipd"' 'service name usbipd (sc query usbipd)'

u="$work/usbip-win2/userspace/usbip"
echo "--- usbip-win2 CLI used by internal/usbip"
check "$u/usbip.cpp" 'add_subcommand("attach"' 'usbip attach'
check "$u/usbip.cpp" 'add_subcommand("detach"' 'usbip detach'
check "$u/usbip.cpp" 'add_subcommand("list"' 'usbip list'
check "$u/usbip.cpp" 'add_subcommand("port"' 'usbip port'
check "$u/usbip.cpp" '"-r,--remote"' '--remote'
check "$u/usbip.cpp" '"-b,--bus-id"' '--bus-id'
check "$u/usbip.cpp" '"-t,--terse"' 'attach --terse'
check "$u/usbip.cpp" '"-x,--stop"' 'attach --stop'
check "$u/usbip.cpp" '"-X,--stop-all"' 'attach --stop-all'
check "$u/usbip.cpp" '"--once"' 'attach --once'
check "$u/usbip.cpp" '"-p,--port"' 'detach --port'
check "$u/usbip.cpp" '"-a,--all"' 'detach --all'
check "$u/usbip.cpp" '"-t,--tcp-port"' 'global --tcp-port (before the subcommand)'
check "$u/usbip.cpp" '"-V,--version"' '--version'
check "$u/attach.cpp" 'printf("%d\n", port)' 'attach --terse prints only the port number'
check "$u/port.cpp" 'device in use at' '`usbip port` header line'
check "$u/port.cpp" '-> usbip://{}:{}/{}' '`usbip port` URL line'
check "$u/list.cpp" 'Exportable USB devices' '`usbip list -r` header'
check "$u/strings.cpp" '"{} : {} ({:04x}:{:04x})"' 'product line ends with (vid:pid)'

if [ "$fail" -ne 0 ]; then echo "RESULT: upstream drift or script bug"; exit 1; fi
echo "RESULT: all documented commands match the pinned upstream sources"
