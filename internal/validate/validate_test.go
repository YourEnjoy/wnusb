package validate

import "testing"

func TestBusID(t *testing.T) {
	for _, ok := range []string{"1-2", "10-3", "3-1.4", "3-1.4.2"} {
		if err := BusID(ok); err != nil {
			t.Errorf("%q: %v", ok, err)
		}
	}
	for _, bad := range []string{"", "1", "-1-2", "1-2-3", "a-b", "1-2 ", "1-2;x", "--all", "1-", "123456-1"} {
		if BusID(bad) == nil {
			t.Errorf("%q accepted", bad)
		}
	}
}

func TestHost(t *testing.T) {
	for _, ok := range []string{"192.168.1.10", "pc-server", "pc.example.com", "::1", "fe80::1", "a"} {
		if err := Host(ok); err != nil {
			t.Errorf("%q: %v", ok, err)
		}
	}
	for _, bad := range []string{"", "-r", "--remote", "a b", "host;rm", "-", "a_b", ".x"} {
		if Host(bad) == nil {
			t.Errorf("%q accepted", bad)
		}
	}
}

func TestVidPid(t *testing.T) {
	if VidPid("1a86:7523") != nil || VidPid("1A86:7523") != nil {
		t.Error("valid rejected")
	}
	for _, bad := range []string{"", "1a86", "1a86:75", "--force", "zzzz:0000"} {
		if VidPid(bad) == nil {
			t.Errorf("%q accepted", bad)
		}
	}
}

func TestPorts(t *testing.T) {
	if Port(3240) != nil || Port(1023) == nil || Port(65536) == nil {
		t.Error("Port")
	}
	if HubPort(1) != nil || HubPort(255) != nil || HubPort(0) == nil || HubPort(256) == nil {
		t.Error("HubPort")
	}
}
