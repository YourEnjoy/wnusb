// Package pins records the exact upstream releases wnusb Phase 0 is written
// against. Command lines and output parsers in this repository are only
// verified against these versions (see scripts/verify-upstream-cli.sh).
package pins

const (
	// UsbipdWinVersion is the dorssel/usbipd-win release used on the server PC.
	UsbipdWinVersion = "5.3.0"
	UsbipdWinTag     = "v5.3.0"
	UsbipdWinCommit  = "aa3db8b82c4cb5071fd31bc54211606c70886912"
	UsbipdWinURL     = "https://github.com/dorssel/usbipd-win/releases/tag/v5.3.0"

	// UsbipWin2Version is the vadimgrn/usbip-win2 release used on the client PC.
	// Upstream tags have a literal dot after the "v": "v.0.9.7.7".
	UsbipWin2Version = "0.9.7.7"
	UsbipWin2Tag     = "v.0.9.7.7"
	UsbipWin2Commit  = "7c219953101cc5d0ec9a0bcb3eb87259cf72bedd"
	UsbipWin2URL     = "https://github.com/vadimgrn/usbip-win2/releases/tag/v.0.9.7.7"
)

// Defaults for where the upstream installers put their executables.
const (
	DefaultUsbipdExe = `C:\Program Files\usbipd-win\usbipd.exe`
	DefaultUsbipExe  = `C:\Program Files\USBip\usbip.exe`
	// DefaultUsbipPort is the plain-text USB/IP TCP port used by both upstreams.
	DefaultUsbipPort = 3240
)
