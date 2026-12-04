// Package validate checks user input before it becomes argv for an upstream
// CLI, so a value can never be mistaken for an option.
package validate

import (
	"fmt"
	"net"
	"regexp"
)

var (
	busIDRe  = regexp.MustCompile(`^[0-9]{1,5}-[0-9]{1,5}(\.[0-9]{1,5})*$`)
	vidPidRe = regexp.MustCompile(`^[0-9a-fA-F]{4}:[0-9a-fA-F]{4}$`)
	hostRe   = regexp.MustCompile(`^[A-Za-z0-9]([A-Za-z0-9.-]{0,251}[A-Za-z0-9])?$`)
)

func BusID(s string) error {
	if !busIDRe.MatchString(s) {
		return fmt.Errorf("invalid busid %q (expected e.g. 1-2)", s)
	}
	return nil
}

func VidPid(s string) error {
	if !vidPidRe.MatchString(s) {
		return fmt.Errorf("invalid hardware id %q (expected VID:PID in hex, e.g. 1a86:7523)", s)
	}
	return nil
}

// Host accepts a DNS name, IPv4 or IPv6 literal. It never starts with '-'.
func Host(s string) error {
	if net.ParseIP(s) != nil || hostRe.MatchString(s) {
		return nil
	}
	return fmt.Errorf("invalid host %q", s)
}

func Port(n int) error {
	if n < 1024 || n > 65535 {
		return fmt.Errorf("invalid TCP port %d (usbip requires 1024-65535)", n)
	}
	return nil
}

func HubPort(n int) error {
	if n < 1 || n > 255 {
		return fmt.Errorf("invalid virtual hub port %d (expected 1-255)", n)
	}
	return nil
}
