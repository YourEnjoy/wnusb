// Package usbipd drives the server-side upstream CLI (dorssel/usbipd-win).
//
// Every command line built here is the documented usbipd-win v5.3.0 CLI:
//
//	usbipd state                          JSON list of all USB devices
//	usbipd bind --busid <B> [--force]     start sharing a device
//	usbipd bind --hardware-id <V:P>       start sharing by VID:PID
//	usbipd unbind --busid <B>             stop sharing a device
//	usbipd unbind --all                   stop sharing everything
//	usbipd --help                         first line is "<product> <version>"
//
// "usbipd attach" is deliberately not used: upstream only supports WSL there.
package usbipd

import (
	"context"
	"encoding/json"
	"fmt"
	"regexp"
	"strings"

	"github.com/YourEnjoy/wnusb/internal/runner"
	"github.com/YourEnjoy/wnusb/internal/validate"
)

// Client wraps usbipd.exe.
type Client struct {
	R   runner.Runner
	Exe string
}

// Device is one entry of `usbipd state`.
type Device struct {
	BusID         string
	VidPid        string
	Description   string
	InstanceID    string
	Forced        bool
	PersistedGUID string
	ClientIP      string
}

// Connected reports whether the device is currently plugged in.
func (d Device) Connected() bool { return d.BusID != "" }

// Shared reports whether the device has been bound with `usbipd bind`.
func (d Device) Shared() bool { return d.PersistedGUID != "" }

// Attached reports whether a client is currently using the device.
func (d Device) Attached() bool { return d.ClientIP != "" }

// State mirrors the state names printed by `usbipd list`.
func (d Device) State() string {
	switch {
	case d.Attached():
		return "Attached"
	case d.Shared() && d.Forced:
		return "Shared (forced)"
	case d.Shared() && !d.Connected():
		return "Shared (unplugged)"
	case d.Shared():
		return "Shared"
	case d.BusID == "IncompatibleHub":
		return "Incompatible hub"
	default:
		return "Not shared"
	}
}

type stateJSON struct {
	Devices []struct {
		BusID           *string `json:"BusId"`
		ClientIPAddress *string `json:"ClientIPAddress"`
		Description     string  `json:"Description"`
		InstanceID      string  `json:"InstanceId"`
		IsForced        bool    `json:"IsForced"`
		PersistedGUID   *string `json:"PersistedGuid"`
	} `json:"Devices"`
}

var vidPidRe = regexp.MustCompile(`(?i)VID_([0-9a-f]{4})&PID_([0-9a-f]{4})`)

// ParseState decodes the output of `usbipd state`.
func ParseState(out string) ([]Device, error) {
	var raw stateJSON
	if err := json.Unmarshal([]byte(out), &raw); err != nil {
		return nil, fmt.Errorf("cannot parse `usbipd state` output: %w", err)
	}
	devs := make([]Device, 0, len(raw.Devices))
	for _, r := range raw.Devices {
		d := Device{Description: r.Description, InstanceID: r.InstanceID, Forced: r.IsForced}
		if r.BusID != nil {
			d.BusID = *r.BusID
		}
		if r.ClientIPAddress != nil {
			d.ClientIP = *r.ClientIPAddress
		}
		if r.PersistedGUID != nil {
			d.PersistedGUID = *r.PersistedGUID
		}
		if m := vidPidRe.FindStringSubmatch(r.InstanceID); m != nil {
			d.VidPid = strings.ToLower(m[1] + ":" + m[2])
		}
		devs = append(devs, d)
	}
	return devs, nil
}

// List returns all USB devices known to usbipd.
func (c Client) List(ctx context.Context) ([]Device, error) {
	res, err := c.R.Run(ctx, c.Exe, "state")
	if err != nil {
		return nil, err
	}
	return ParseState(res.Stdout)
}

// Bind shares a device by busid.
func (c Client) Bind(ctx context.Context, busID string, force bool) error {
	if err := validate.BusID(busID); err != nil {
		return err
	}
	args := []string{"bind", "--busid", busID}
	if force {
		args = append(args, "--force")
	}
	_, err := c.R.Run(ctx, c.Exe, args...)
	return err
}

// BindHardwareID shares every device matching VID:PID.
func (c Client) BindHardwareID(ctx context.Context, vidPid string, force bool) error {
	if err := validate.VidPid(vidPid); err != nil {
		return err
	}
	args := []string{"bind", "--hardware-id", vidPid}
	if force {
		args = append(args, "--force")
	}
	_, err := c.R.Run(ctx, c.Exe, args...)
	return err
}

// Unbind stops sharing a device by busid.
func (c Client) Unbind(ctx context.Context, busID string) error {
	if err := validate.BusID(busID); err != nil {
		return err
	}
	_, err := c.R.Run(ctx, c.Exe, "unbind", "--busid", busID)
	return err
}

// UnbindAll stops sharing every device.
func (c Client) UnbindAll(ctx context.Context) error {
	_, err := c.R.Run(ctx, c.Exe, "unbind", "--all")
	return err
}

// Version returns the first line of `usbipd --help`, which upstream's custom
// help action always starts with "<product> <major.minor.patch>".
func (c Client) Version(ctx context.Context) (string, error) {
	res, err := c.R.Run(ctx, c.Exe, "--help")
	if err != nil {
		return "", err
	}
	out := strings.TrimSpace(res.Stdout)
	if i := strings.IndexAny(out, "\r\n"); i >= 0 {
		out = out[:i]
	}
	return out, nil
}

// ServiceRunning checks the usbipd Windows service via `sc.exe query usbipd`.
func ServiceRunning(ctx context.Context, r runner.Runner) (bool, error) {
	res, err := r.Run(ctx, "sc.exe", "query", "usbipd")
	if err != nil {
		if _, ok := runner.AsExit(err); ok {
			return false, nil
		}
		return false, err
	}
	return strings.Contains(res.Stdout, "RUNNING"), nil
}
