// Package cli implements the wnusb control app: a thin, validating front end
// over the pinned upstream driver CLIs (usbipd-win on the server PC and
// usbip-win2 on the client PC). It contains no USB or kernel code.
package cli

import (
	"context"
	"errors"
	"flag"
	"fmt"
	"io"
	"os"
	"strings"
	"text/tabwriter"
	"time"

	"github.com/YourEnjoy/wnusb/internal/pins"
	"github.com/YourEnjoy/wnusb/internal/runner"
	"github.com/YourEnjoy/wnusb/internal/usbip"
	"github.com/YourEnjoy/wnusb/internal/usbipd"
)

// Exit codes.
const (
	ExitOK      = 0
	ExitFailure = 1
	ExitUsage   = 2
)

// Env holds everything the CLI needs from the outside world, so tests can
// replace the driver CLIs and the filesystem.
type Env struct {
	Stdout, Stderr io.Writer
	// Runner executes the upstream CLIs. Nil means real processes (or a
	// dry-run printer when --dry-run is given).
	Runner     runner.Runner
	Getenv     func(string) string
	FileExists func(string) bool
	GOOS       string
}

// DefaultEnv is the production environment.
func DefaultEnv(goos string) Env {
	return Env{
		Stdout: os.Stdout,
		Stderr: os.Stderr,
		Runner: runner.Exec{},
		Getenv: os.Getenv,
		FileExists: func(p string) bool {
			st, err := os.Stat(p)
			return err == nil && !st.IsDir()
		},
		GOOS: goos,
	}
}

type app struct {
	Env
	dryRun     bool
	usbipdFlag string
	usbipFlag  string
	timeout    time.Duration
}

const usage = `wnusb - control app for sharing a USB device between two Windows PCs (Phase 0)

wnusb wraps two already-signed upstream stacks; it contains no driver code:
  server PC: dorssel/usbipd-win ` + pins.UsbipdWinVersion + `
  client PC: vadimgrn/usbip-win2 ` + pins.UsbipWin2Version + `

Usage:
  wnusb [global flags] <role> <command> [flags]

Server PC (owns the real device; run in an elevated terminal):
  server list                       list USB devices and their sharing state
  server share --busid B [--force]  share a device (or --hardware-id VID:PID)
  server unshare --busid B | --all  stop sharing
  server status                     service state and shared/attached devices

Client PC (presents the virtual device):
  client list --host H              list devices the server exports
  client attach --host H --busid B  attach; the device appears in Device Manager
  client detach --port N | --all    detach a virtual device
  client stop-attach --host H --busid B | --all
                                    cancel automatic re-attach attempts
  client status                     show attached virtual devices

Either PC:
  doctor [--role server|client|both]  check binaries, versions and services
  versions                            print pinned upstream versions

Global flags:
  --dry-run             print the upstream command lines instead of running them
  --usbipd-exe PATH     usbipd.exe location (env WNUSB_USBIPD_EXE)
  --usbip-exe PATH      usbip.exe location (env WNUSB_USBIP_EXE)
  --timeout DURATION    per-command timeout (default 60s)

Client commands accept --tcp-port N (default 3240) for a non-default usbipd port.
Traffic between the PCs is plain-text USB/IP (no TLS, no authentication).
`

// Run executes wnusb with args (without the program name) and returns the
// process exit code.
func Run(ctx context.Context, env Env, args []string) int {
	a := &app{Env: env}
	fs := flag.NewFlagSet("wnusb", flag.ContinueOnError)
	fs.SetOutput(io.Discard)
	fs.BoolVar(&a.dryRun, "dry-run", false, "")
	fs.StringVar(&a.usbipdFlag, "usbipd-exe", "", "")
	fs.StringVar(&a.usbipFlag, "usbip-exe", "", "")
	fs.DurationVar(&a.timeout, "timeout", 60*time.Second, "")
	if err := fs.Parse(args); err != nil {
		if errors.Is(err, flag.ErrHelp) {
			fmt.Fprint(a.Stdout, usage)
			return ExitOK
		}
		fmt.Fprintf(a.Stderr, "wnusb: %v\n\n%s", err, usage)
		return ExitUsage
	}
	rest := fs.Args()
	if len(rest) == 0 || rest[0] == "help" {
		fmt.Fprint(a.Stdout, usage)
		return ExitOK
	}
	if a.dryRun {
		a.Runner = runner.DryRun{Out: a.Stderr}
	}
	ctx, cancel := context.WithTimeout(ctx, a.timeout)
	defer cancel()

	var err error
	switch rest[0] {
	case "server":
		err = a.server(ctx, rest[1:])
	case "client":
		err = a.client(ctx, rest[1:])
	case "doctor":
		err = a.doctor(ctx, rest[1:])
	case "versions":
		a.versions()
	default:
		err = usageErrorf("unknown command %q", rest[0])
	}
	return a.finish(err)
}

type usageError struct{ msg string }

func (e usageError) Error() string { return e.msg }

func usageErrorf(format string, v ...any) error { return usageError{fmt.Sprintf(format, v...)} }

func (a *app) finish(err error) int {
	if err == nil {
		return ExitOK
	}
	var ue usageError
	if errors.As(err, &ue) {
		fmt.Fprintf(a.Stderr, "wnusb: %v\n(run `wnusb help` for usage)\n", err)
		return ExitUsage
	}
	fmt.Fprintf(a.Stderr, "wnusb: %v\n", err)
	if ee, ok := runner.AsExit(err); ok {
		a.hint(ee)
	}
	return ExitFailure
}

func (a *app) hint(ee *runner.ExitError) {
	base := strings.ToLower(ee.Name)
	if strings.HasSuffix(base, "usbipd.exe") || strings.HasSuffix(base, "usbipd") {
		if ee.Result.ExitCode == 3 {
			fmt.Fprintln(a.Stderr, "hint: usbipd needs administrator rights for this command; use an elevated terminal")
		}
		return
	}
	text := strings.ToLower(ee.Result.Stderr + ee.Result.Stdout)
	if strings.Contains(text, "access") && strings.Contains(text, "denied") {
		fmt.Fprintln(a.Stderr, "hint: try an elevated (administrator) terminal")
	}
}

func (a *app) env(name string) string {
	if a.Getenv == nil {
		return ""
	}
	return a.Getenv(name)
}

func (a *app) resolve(flagVal, envName, defaultPath, bare string) string {
	if flagVal != "" {
		return flagVal
	}
	if v := a.env(envName); v != "" {
		return v
	}
	if a.FileExists != nil && a.FileExists(defaultPath) {
		return defaultPath
	}
	return bare
}

func (a *app) usbipd() usbipd.Client {
	return usbipd.Client{
		R:   a.Runner,
		Exe: a.resolve(a.usbipdFlag, "WNUSB_USBIPD_EXE", pins.DefaultUsbipdExe, "usbipd.exe"),
	}
}

func (a *app) usbip(tcpPort int) usbip.Client {
	return usbip.Client{
		R:       a.Runner,
		Exe:     a.resolve(a.usbipFlag, "WNUSB_USBIP_EXE", pins.DefaultUsbipExe, "usbip.exe"),
		TCPPort: tcpPort,
	}
}

func (a *app) subFlags(name string) *flag.FlagSet {
	fs := flag.NewFlagSet(name, flag.ContinueOnError)
	fs.SetOutput(io.Discard)
	return fs
}

func parseSub(fs *flag.FlagSet, args []string) error {
	if err := fs.Parse(args); err != nil {
		return usageErrorf("%s: %v", fs.Name(), err)
	}
	if fs.NArg() > 0 {
		return usageErrorf("%s: unexpected argument %q", fs.Name(), fs.Arg(0))
	}
	return nil
}

func (a *app) server(ctx context.Context, args []string) error {
	if len(args) == 0 {
		return usageErrorf("server: missing command (list, share, unshare, status)")
	}
	c := a.usbipd()
	switch args[0] {
	case "list":
		fs := a.subFlags("server list")
		if err := parseSub(fs, args[1:]); err != nil {
			return err
		}
		devs, err := c.List(ctx)
		if err != nil || a.dryRun {
			return err
		}
		a.printDevices(devs)
		return nil
	case "share":
		fs := a.subFlags("server share")
		busID := fs.String("busid", "", "")
		hwid := fs.String("hardware-id", "", "")
		force := fs.Bool("force", false, "")
		if err := parseSub(fs, args[1:]); err != nil {
			return err
		}
		if (*busID == "") == (*hwid == "") {
			return usageErrorf("server share: exactly one of --busid or --hardware-id is required")
		}
		var err error
		target := *busID
		if *busID != "" {
			err = c.Bind(ctx, *busID, *force)
		} else {
			target = *hwid
			err = c.BindHardwareID(ctx, *hwid, *force)
		}
		if err != nil {
			return err
		}
		if !a.dryRun {
			fmt.Fprintf(a.Stdout, "shared %s; clients can now attach it from this PC's address (TCP %d, unencrypted)\n", target, pins.DefaultUsbipPort)
		}
		return nil
	case "unshare":
		fs := a.subFlags("server unshare")
		busID := fs.String("busid", "", "")
		all := fs.Bool("all", false, "")
		if err := parseSub(fs, args[1:]); err != nil {
			return err
		}
		if (*busID == "") == !*all {
			return usageErrorf("server unshare: exactly one of --busid or --all is required")
		}
		var err error
		if *all {
			err = c.UnbindAll(ctx)
		} else {
			err = c.Unbind(ctx, *busID)
		}
		if err == nil && !a.dryRun {
			fmt.Fprintln(a.Stdout, "unshared; any attached client sees a surprise removal and the host can use the device again")
		}
		return err
	case "status":
		fs := a.subFlags("server status")
		if err := parseSub(fs, args[1:]); err != nil {
			return err
		}
		running, err := usbipd.ServiceRunning(ctx, a.Runner)
		if err != nil {
			return err
		}
		if !a.dryRun {
			fmt.Fprintf(a.Stdout, "usbipd service: %s\n", map[bool]string{true: "running", false: "NOT running"}[running])
		}
		devs, err := c.List(ctx)
		if err != nil || a.dryRun {
			return err
		}
		var shared []usbipd.Device
		for _, d := range devs {
			if d.Shared() || d.Attached() {
				shared = append(shared, d)
			}
		}
		if len(shared) == 0 {
			fmt.Fprintln(a.Stdout, "no shared devices")
			return nil
		}
		a.printDevices(shared)
		return nil
	default:
		return usageErrorf("server: unknown command %q", args[0])
	}
}

func (a *app) printDevices(devs []usbipd.Device) {
	tw := tabwriter.NewWriter(a.Stdout, 0, 4, 2, ' ', 0)
	fmt.Fprintln(tw, "BUSID\tVID:PID\tSTATE\tCLIENT\tDEVICE")
	for _, d := range devs {
		bus := d.BusID
		if bus == "" || bus == "IncompatibleHub" {
			bus = "-"
		}
		client := d.ClientIP
		if client == "" {
			client = "-"
		}
		vp := d.VidPid
		if vp == "" {
			vp = "-"
		}
		fmt.Fprintf(tw, "%s\t%s\t%s\t%s\t%s\n", bus, vp, d.State(), client, d.Description)
	}
	tw.Flush()
}

func (a *app) client(ctx context.Context, args []string) error {
	if len(args) == 0 {
		return usageErrorf("client: missing command (list, attach, detach, stop-attach, status)")
	}
	switch args[0] {
	case "list":
		fs := a.subFlags("client list")
		host := fs.String("host", "", "")
		port := fs.Int("tcp-port", pins.DefaultUsbipPort, "")
		if err := parseSub(fs, args[1:]); err != nil {
			return err
		}
		if *host == "" {
			return usageErrorf("client list: --host is required")
		}
		devs, err := a.usbip(*port).ListRemote(ctx, *host)
		if err != nil || a.dryRun {
			return err
		}
		if len(devs) == 0 {
			fmt.Fprintf(a.Stdout, "%s exports no devices (run `wnusb server share` on the server first)\n", *host)
			return nil
		}
		tw := tabwriter.NewWriter(a.Stdout, 0, 4, 2, ' ', 0)
		fmt.Fprintln(tw, "BUSID\tVID:PID\tDEVICE")
		for _, d := range devs {
			vp := d.VidPid
			if vp == "" {
				vp = "-"
			}
			fmt.Fprintf(tw, "%s\t%s\t%s\n", d.BusID, vp, d.Description)
		}
		return tw.Flush()
	case "attach":
		fs := a.subFlags("client attach")
		host := fs.String("host", "", "")
		busID := fs.String("busid", "", "")
		port := fs.Int("tcp-port", pins.DefaultUsbipPort, "")
		once := fs.Bool("once", false, "")
		if err := parseSub(fs, args[1:]); err != nil {
			return err
		}
		if *host == "" || *busID == "" {
			return usageErrorf("client attach: --host and --busid are required")
		}
		n, err := a.usbip(*port).Attach(ctx, *host, *busID, *once)
		if err != nil {
			return err
		}
		if !a.dryRun {
			fmt.Fprintf(a.Stdout, "attached %s/%s on virtual hub port %d; check Device Manager\n", *host, *busID, n)
		}
		return nil
	case "detach":
		fs := a.subFlags("client detach")
		port := fs.Int("port", 0, "")
		all := fs.Bool("all", false, "")
		if err := parseSub(fs, args[1:]); err != nil {
			return err
		}
		if (*port == 0) == !*all {
			return usageErrorf("client detach: exactly one of --port or --all is required")
		}
		var err error
		if *all {
			err = a.usbip(0).DetachAll(ctx)
		} else {
			err = a.usbip(0).Detach(ctx, *port)
		}
		if err == nil && !a.dryRun {
			fmt.Fprintln(a.Stdout, "detached")
		}
		return err
	case "stop-attach":
		fs := a.subFlags("client stop-attach")
		host := fs.String("host", "", "")
		busID := fs.String("busid", "", "")
		all := fs.Bool("all", false, "")
		port := fs.Int("tcp-port", pins.DefaultUsbipPort, "")
		if err := parseSub(fs, args[1:]); err != nil {
			return err
		}
		c := a.usbip(*port)
		switch {
		case *all && *host == "" && *busID == "":
			return c.StopAttachAll(ctx)
		case !*all && *host != "" && *busID != "":
			return c.StopAttach(ctx, *host, *busID)
		default:
			return usageErrorf("client stop-attach: use --all, or --host with --busid")
		}
	case "status":
		fs := a.subFlags("client status")
		if err := parseSub(fs, args[1:]); err != nil {
			return err
		}
		devs, err := a.usbip(0).Port(ctx)
		if err != nil || a.dryRun {
			return err
		}
		if len(devs) == 0 {
			fmt.Fprintln(a.Stdout, "no virtual USB devices attached")
			return nil
		}
		tw := tabwriter.NewWriter(a.Stdout, 0, 4, 2, ' ', 0)
		fmt.Fprintln(tw, "PORT\tVID:PID\tSPEED\tREMOTE\tDEVICE")
		for _, d := range devs {
			vp := d.VidPid
			if vp == "" {
				vp = "-"
			}
			fmt.Fprintf(tw, "%d\t%s\t%s\t%s:%s/%s\t%s\n", d.Port, vp, d.Speed, d.Host, d.Service, d.BusID, d.Description)
		}
		return tw.Flush()
	default:
		return usageErrorf("client: unknown command %q", args[0])
	}
}

func (a *app) versions() {
	fmt.Fprintf(a.Stdout, "server: dorssel/usbipd-win %s (tag %s, commit %s)\n", pins.UsbipdWinVersion, pins.UsbipdWinTag, pins.UsbipdWinCommit)
	fmt.Fprintf(a.Stdout, "client: vadimgrn/usbip-win2 %s (tag %s, commit %s)\n", pins.UsbipWin2Version, pins.UsbipWin2Tag, pins.UsbipWin2Commit)
}

const (
	statusOK   = "[ OK ]"
	statusWarn = "[WARN]"
	statusFail = "[FAIL]"
)

func (a *app) doctor(ctx context.Context, args []string) error {
	fs := a.subFlags("doctor")
	role := fs.String("role", "both", "")
	if err := parseSub(fs, args); err != nil {
		return err
	}
	if *role != "server" && *role != "client" && *role != "both" {
		return usageErrorf("doctor: --role must be server, client or both")
	}
	failed := false
	report := func(status, format string, v ...any) {
		if status == statusFail {
			failed = true
		}
		fmt.Fprintf(a.Stdout, "%s %s\n", status, fmt.Sprintf(format, v...))
	}
	if a.GOOS != "windows" {
		report(statusWarn, "running on %s; the upstream drivers are Windows-only", a.GOOS)
	}
	versionCheck := func(who, pinned string, get func() (string, error)) {
		out, err := get()
		switch {
		case err != nil:
			report(statusFail, "%s: cannot run (%v)", who, err)
		case strings.Contains(out, pinned):
			report(statusOK, "%s version %q matches pinned %s", who, firstLine(out), pinned)
		default:
			report(statusWarn, "%s version %q differs from pinned %s; commands are only verified against the pin", who, firstLine(out), pinned)
		}
	}
	if *role == "server" || *role == "both" {
		c := a.usbipd()
		versionCheck("usbipd ("+c.Exe+")", pins.UsbipdWinVersion, func() (string, error) { return c.Version(ctx) })
		running, err := usbipd.ServiceRunning(ctx, a.Runner)
		switch {
		case err != nil:
			report(statusFail, "usbipd service: %v", err)
		case running:
			report(statusOK, "usbipd service is running (TCP %d)", pins.DefaultUsbipPort)
		default:
			report(statusFail, "usbipd service is not running (reboot after install, or `net start usbipd` as admin)")
		}
		if _, err := c.List(ctx); err != nil {
			report(statusFail, "`usbipd state` failed: %v", err)
		} else {
			report(statusOK, "`usbipd state` works")
		}
	}
	if *role == "client" || *role == "both" {
		c := a.usbip(0)
		versionCheck("usbip ("+c.Exe+")", pins.UsbipWin2Version, func() (string, error) { return c.Version(ctx) })
		if _, err := c.Port(ctx); err != nil {
			report(statusFail, "`usbip port` failed (is the usbip-win2 driver installed and the PC rebooted?): %v", err)
		} else {
			report(statusOK, "virtual host controller (VHCI) reachable via `usbip port`")
		}
	}
	if failed {
		return errors.New("doctor found problems")
	}
	return nil
}

func firstLine(s string) string {
	s = strings.TrimSpace(s)
	if i := strings.IndexAny(s, "\r\n"); i >= 0 {
		return s[:i]
	}
	return s
}
