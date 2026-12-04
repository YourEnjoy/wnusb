package usbip

import (
	"context"
	"reflect"
	"testing"

	"github.com/YourEnjoy/wnusb/internal/testutil"
)

// Output shape produced by usbip-win2 v.0.9.7.7 list.cpp / port.cpp.
const listFixture = "Exportable USB devices\r\n" +
	"======================\r\n" +
	"    1-2     : QinHeng Electronics : CH340 serial converter (1a86:7523)\r\n" +
	"            : USB\\VID_1A86&PID_7523\\5&2A1B3C4D&0&2\r\n" +
	"            : (Defined at Interface level) (00/00/00)\r\n" +
	"            :  0 - Vendor Specific Class/Vendor Specific Subclass/Vendor Specific Protocol (ff/01/02)\r\n" +
	"\r\n" +
	"    1-4     : Logitech, Inc. : unknown product (046d:c52b)\r\n" +
	"            : USB\\VID_046D&PID_C52B\\x\r\n" +
	"            : (Defined at Interface level) (00/00/00)\r\n" +
	"\r\n"

const portFixture = "Imported USB devices\n" +
	"====================\n" +
	"Port 01: device in use at High Speed(480Mbps)\n" +
	"         QinHeng Electronics : CH340 serial converter (1a86:7523)\n" +
	"           -> usbip://192.168.1.10:3240/1-2\n" +
	"           -> remote bus/dev 001/002\n" +
	"Port 02: device in use at Full Speed(12Mbps)\n" +
	"         Logitech, Inc. : unknown product (046d:c52b)\n" +
	"           -> usbip://pc-server:3240/1-4\n" +
	"           -> remote bus/dev 001/004\n"

func TestParseList(t *testing.T) {
	got := ParseList(listFixture)
	want := []Exportable{
		{BusID: "1-2", Description: "QinHeng Electronics : CH340 serial converter (1a86:7523)", VidPid: "1a86:7523"},
		{BusID: "1-4", Description: "Logitech, Inc. : unknown product (046d:c52b)", VidPid: "046d:c52b"},
	}
	if !reflect.DeepEqual(got, want) {
		t.Fatalf("got %+v", got)
	}
	if len(ParseList("")) != 0 {
		t.Fatal("empty output must give no devices")
	}
}

func TestParsePort(t *testing.T) {
	got := ParsePort(portFixture)
	want := []Imported{
		{Port: 1, Speed: "High Speed(480Mbps)", Description: "QinHeng Electronics : CH340 serial converter (1a86:7523)", VidPid: "1a86:7523", Host: "192.168.1.10", Service: "3240", BusID: "1-2"},
		{Port: 2, Speed: "Full Speed(12Mbps)", Description: "Logitech, Inc. : unknown product (046d:c52b)", VidPid: "046d:c52b", Host: "pc-server", Service: "3240", BusID: "1-4"},
	}
	if !reflect.DeepEqual(got, want) {
		t.Fatalf("got %+v", got)
	}
	if len(ParsePort("")) != 0 {
		t.Fatal("empty output must give no devices")
	}
}

func TestParseTersePort(t *testing.T) {
	if n, err := ParseTersePort("3\r\n"); err != nil || n != 3 {
		t.Fatalf("n=%d err=%v", n, err)
	}
	for _, bad := range []string{"", "successfully attached to port 1", "0", "-1"} {
		if _, err := ParseTersePort(bad); err == nil {
			t.Errorf("%q: want error", bad)
		}
	}
}

func TestCommandLines(t *testing.T) {
	ctx := context.Background()
	exe := `C:\Program Files\USBip\usbip.exe`
	tests := []struct {
		name string
		port int
		run  func(c Client) error
		want string
	}{
		{"list", 0, func(c Client) error { _, err := c.ListRemote(ctx, "192.168.1.10"); return err }, `usbip list --remote 192.168.1.10`},
		{"list default port explicit", 3240, func(c Client) error { _, err := c.ListRemote(ctx, "pc-server"); return err }, `usbip list --remote pc-server`},
		{"list custom port", 4000, func(c Client) error { _, err := c.ListRemote(ctx, "pc-server"); return err }, `usbip --tcp-port 4000 list --remote pc-server`},
		{"attach", 0, func(c Client) error { _, err := c.Attach(ctx, "10.0.0.5", "1-2", false); return err }, `usbip attach --remote 10.0.0.5 --bus-id 1-2 --terse`},
		{"attach once custom port", 4000, func(c Client) error { _, err := c.Attach(ctx, "10.0.0.5", "1-2", true); return err }, `usbip --tcp-port 4000 attach --remote 10.0.0.5 --bus-id 1-2 --terse --once`},
		{"stop", 0, func(c Client) error { return c.StopAttach(ctx, "10.0.0.5", "1-2") }, `usbip attach --remote 10.0.0.5 --bus-id 1-2 --stop`},
		{"stop all", 0, func(c Client) error { return c.StopAttachAll(ctx) }, `usbip attach --stop-all`},
		{"detach", 0, func(c Client) error { return c.Detach(ctx, 3) }, `usbip detach --port 3`},
		{"detach all", 0, func(c Client) error { return c.DetachAll(ctx) }, `usbip detach --all`},
		{"port", 0, func(c Client) error { _, err := c.Port(ctx); return err }, `usbip port`},
	}
	for _, tc := range tests {
		t.Run(tc.name, func(t *testing.T) {
			m := testutil.NewMock()
			m.Replies[tc.want] = testutil.Reply{Stdout: "1\n"}
			if err := tc.run(Client{R: m, Exe: exe, TCPPort: tc.port}); err != nil {
				t.Fatal(err)
			}
			if got := m.Keys(); !reflect.DeepEqual(got, []string{tc.want}) {
				t.Fatalf("got %q want %q", got, tc.want)
			}
		})
	}
}

func TestAttachReturnsPort(t *testing.T) {
	m := testutil.NewMock()
	m.Replies["usbip attach --remote h --bus-id 1-2 --terse"] = testutil.Reply{Stdout: "7\r\n"}
	n, err := Client{R: m, Exe: "usbip.exe"}.Attach(context.Background(), "h", "1-2", false)
	if err != nil || n != 7 {
		t.Fatalf("n=%d err=%v", n, err)
	}
}

func TestRejectsBadInput(t *testing.T) {
	m := testutil.NewMock()
	c := Client{R: m, Exe: "usbip.exe"}
	ctx := context.Background()
	if _, err := c.Attach(ctx, "--remote", "1-2", false); err == nil {
		t.Error("option-like host accepted")
	}
	if _, err := c.Attach(ctx, "h", "--bus-id", false); err == nil {
		t.Error("option-like busid accepted")
	}
	if _, err := c.ListRemote(ctx, "bad host"); err == nil {
		t.Error("host with space accepted")
	}
	if err := c.Detach(ctx, 0); err == nil {
		t.Error("port 0 accepted")
	}
	if err := c.Detach(ctx, 256); err == nil {
		t.Error("port 256 accepted")
	}
	if _, err := (Client{R: m, Exe: "usbip.exe", TCPPort: 80}).Port(ctx); err == nil {
		t.Error("tcp port 80 accepted")
	}
	if len(m.Calls) != 0 {
		t.Fatalf("no command may run for invalid input, got %v", m.Calls)
	}
}
