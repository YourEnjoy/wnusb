// Package usbip drives the client-side upstream CLI (vadimgrn/usbip-win2).
//
// Every command line built here is the documented usbip-win2 v.0.9.7.7 CLI:
//
//	usbip [--tcp-port N] list   --remote H
//	usbip [--tcp-port N] attach --remote H --bus-id B --terse [--once]
//	usbip [--tcp-port N] attach --remote H --bus-id B --stop
//	usbip attach --stop-all
//	usbip port
//	usbip detach --port N | --all
//	usbip --version
//
// --tcp-port is a global option and must precede the subcommand; inside
// "attach", "-t" means --terse, so only long options are used here.
package usbip

import (
	"context"
	"fmt"
	"regexp"
	"strconv"
	"strings"

	"github.com/YourEnjoy/wnusb/internal/pins"
	"github.com/YourEnjoy/wnusb/internal/runner"
	"github.com/YourEnjoy/wnusb/internal/validate"
)

// Client wraps usbip.exe.
type Client struct {
	R   runner.Runner
	Exe string
	// TCPPort is the server's USB/IP port; 0 means the upstream default (3240).
	TCPPort int
}

// Exportable is one device offered by a remote usbipd.
type Exportable struct {
	BusID       string
	Description string
	VidPid      string
}

// Imported is one virtual device on the local VHCI.
type Imported struct {
	Port        int
	Speed       string
	Description string
	VidPid      string
	Host        string
	Service     string
	BusID       string
}

func (c Client) global() ([]string, error) {
	if c.TCPPort == 0 || c.TCPPort == pins.DefaultUsbipPort {
		return nil, nil
	}
	if err := validate.Port(c.TCPPort); err != nil {
		return nil, err
	}
	return []string{"--tcp-port", strconv.Itoa(c.TCPPort)}, nil
}

func (c Client) run(ctx context.Context, args ...string) (runner.Result, error) {
	g, err := c.global()
	if err != nil {
		return runner.Result{}, err
	}
	return c.R.Run(ctx, c.Exe, append(g, args...)...)
}

var (
	listBusRe = regexp.MustCompile(`^\s*([0-9]+-[0-9]+(?:\.[0-9]+)*)\s*:\s*(.*\S)\s*$`)
	tailIDRe  = regexp.MustCompile(`\(([0-9a-fA-F]{4}):([0-9a-fA-F]{4})\)\s*$`)
)

// ParseList decodes `usbip list --remote H`.
func ParseList(out string) []Exportable {
	var devs []Exportable
	for _, line := range strings.Split(out, "\n") {
		line = strings.TrimRight(line, "\r")
		m := listBusRe.FindStringSubmatch(line)
		if m == nil {
			continue
		}
		d := Exportable{BusID: m[1], Description: m[2]}
		if id := tailIDRe.FindStringSubmatch(m[2]); id != nil {
			d.VidPid = strings.ToLower(id[1] + ":" + id[2])
		}
		devs = append(devs, d)
	}
	return devs
}

// ListRemote lists devices the server at host exports.
func (c Client) ListRemote(ctx context.Context, host string) ([]Exportable, error) {
	if err := validate.Host(host); err != nil {
		return nil, err
	}
	res, err := c.run(ctx, "list", "--remote", host)
	if err != nil {
		return nil, err
	}
	return ParseList(res.Stdout), nil
}

// Attach imports a remote device and returns the virtual hub port number.
func (c Client) Attach(ctx context.Context, host, busID string, once bool) (int, error) {
	if err := validate.Host(host); err != nil {
		return 0, err
	}
	if err := validate.BusID(busID); err != nil {
		return 0, err
	}
	args := []string{"attach", "--remote", host, "--bus-id", busID, "--terse"}
	if once {
		args = append(args, "--once")
	}
	res, err := c.run(ctx, args...)
	if err != nil {
		return 0, err
	}
	if strings.TrimSpace(res.Stdout) == "" && res.ExitCode == 0 {
		return 0, nil
	}
	return ParseTersePort(res.Stdout)
}

// ParseTersePort decodes the output of `usbip attach --terse`.
func ParseTersePort(out string) (int, error) {
	n, err := strconv.Atoi(strings.TrimSpace(out))
	if err != nil || n < 1 {
		return 0, fmt.Errorf("unexpected `usbip attach --terse` output %q", strings.TrimSpace(out))
	}
	return n, nil
}

// StopAttach cancels automatic re-attach attempts for one device.
func (c Client) StopAttach(ctx context.Context, host, busID string) error {
	if err := validate.Host(host); err != nil {
		return err
	}
	if err := validate.BusID(busID); err != nil {
		return err
	}
	_, err := c.run(ctx, "attach", "--remote", host, "--bus-id", busID, "--stop")
	return err
}

// StopAttachAll cancels all automatic re-attach attempts.
func (c Client) StopAttachAll(ctx context.Context) error {
	_, err := c.run(ctx, "attach", "--stop-all")
	return err
}

// Detach removes one virtual device by hub port.
func (c Client) Detach(ctx context.Context, port int) error {
	if err := validate.HubPort(port); err != nil {
		return err
	}
	_, err := c.run(ctx, "detach", "--port", strconv.Itoa(port))
	return err
}

// DetachAll removes every virtual device.
func (c Client) DetachAll(ctx context.Context) error {
	_, err := c.run(ctx, "detach", "--all")
	return err
}

var (
	portHeadRe = regexp.MustCompile(`^Port\s+(\d+):\s+device in use at\s+(.*\S)\s*$`)
	portURLRe  = regexp.MustCompile(`^\s*->\s+usbip://(.+):([^:/]+)/(\S+)\s*$`)
)

// ParsePort decodes `usbip port`.
func ParsePort(out string) []Imported {
	var devs []Imported
	var cur *Imported
	for _, line := range strings.Split(out, "\n") {
		line = strings.TrimRight(line, "\r")
		if m := portHeadRe.FindStringSubmatch(line); m != nil {
			n, _ := strconv.Atoi(m[1])
			devs = append(devs, Imported{Port: n, Speed: m[2]})
			cur = &devs[len(devs)-1]
			continue
		}
		if cur == nil {
			continue
		}
		if m := portURLRe.FindStringSubmatch(line); m != nil {
			cur.Host, cur.Service, cur.BusID = m[1], m[2], m[3]
			continue
		}
		t := strings.TrimSpace(line)
		if cur.Description == "" && t != "" && !strings.HasPrefix(t, "->") {
			cur.Description = t
			if id := tailIDRe.FindStringSubmatch(t); id != nil {
				cur.VidPid = strings.ToLower(id[1] + ":" + id[2])
			}
		}
	}
	return devs
}

// Port lists devices currently imported on this machine.
func (c Client) Port(ctx context.Context) ([]Imported, error) {
	res, err := c.run(ctx, "port")
	if err != nil {
		return nil, err
	}
	return ParsePort(res.Stdout), nil
}

// Version returns the trimmed output of `usbip --version`.
func (c Client) Version(ctx context.Context) (string, error) {
	res, err := c.R.Run(ctx, c.Exe, "--version")
	if err != nil {
		return "", err
	}
	return strings.TrimSpace(res.Stdout), nil
}
