package usbipd

import (
	"context"
	"reflect"
	"strings"
	"testing"

	"github.com/YourEnjoy/wnusb/internal/runner"
	"github.com/YourEnjoy/wnusb/internal/testutil"
)

// Shape of `usbipd state` for v5.3.0 (System.Text.Json, PascalCase, indented).
const stateFixture = `{
  "Devices": [
    {
      "BusId": "1-2",
      "ClientIPAddress": null,
      "Description": "USB-SERIAL CH340 (COM3)",
      "InstanceId": "USB\\VID_1A86&PID_7523\\5&2A1B3C4D&0&2",
      "IsForced": false,
      "PersistedGuid": null,
      "StubInstanceId": null
    },
    {
      "BusId": "1-4",
      "ClientIPAddress": "192.168.1.20",
      "Description": "USB Input Device",
      "InstanceId": "USB\\VID_046D&PID_C52B\\5&2A1B3C4D&0&4",
      "IsForced": false,
      "PersistedGuid": "11111111-2222-3333-4444-555555555555",
      "StubInstanceId": "USB\\VID_80EE&PID_CAFE\\6&1&0&4"
    },
    {
      "BusId": "1-5",
      "ClientIPAddress": null,
      "Description": "USB Mass Storage Device",
      "InstanceId": "USB\\VID_0781&PID_5567\\4C530001",
      "IsForced": true,
      "PersistedGuid": "aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee",
      "StubInstanceId": null
    },
    {
      "BusId": null,
      "ClientIPAddress": null,
      "Description": "Unplugged thing",
      "InstanceId": "USB\\VID_1234&PID_ABCD\\x",
      "IsForced": false,
      "PersistedGuid": "99999999-bbbb-cccc-dddd-eeeeeeeeeeee",
      "StubInstanceId": null
    },
    {
      "BusId": "IncompatibleHub",
      "ClientIPAddress": null,
      "Description": "Weird hub",
      "InstanceId": "USB\\ROOT_HUB30\\1",
      "IsForced": false,
      "PersistedGuid": null,
      "StubInstanceId": null
    }
  ]
}`

func TestParseState(t *testing.T) {
	devs, err := ParseState(stateFixture)
	if err != nil {
		t.Fatal(err)
	}
	var got []string
	for _, d := range devs {
		got = append(got, d.BusID+"|"+d.VidPid+"|"+d.State()+"|"+d.ClientIP)
	}
	want := []string{
		"1-2|1a86:7523|Not shared|",
		"1-4|046d:c52b|Attached|192.168.1.20",
		"1-5|0781:5567|Shared (forced)|",
		"|1234:abcd|Shared (unplugged)|",
		"IncompatibleHub||Incompatible hub|",
	}
	if !reflect.DeepEqual(got, want) {
		t.Fatalf("got\n%q\nwant\n%q", got, want)
	}
}

func TestParseStateErrors(t *testing.T) {
	for _, in := range []string{"", "not json", "[]"} {
		if _, err := ParseState(in); err == nil {
			t.Errorf("ParseState(%q): want error", in)
		}
	}
}

func TestCommandLines(t *testing.T) {
	ctx := context.Background()
	tests := []struct {
		name string
		run  func(c Client) error
		want string
	}{
		{"bind", func(c Client) error { return c.Bind(ctx, "1-2", false) }, `usbipd bind --busid 1-2`},
		{"bind force", func(c Client) error { return c.Bind(ctx, "1-2", true) }, `usbipd bind --busid 1-2 --force`},
		{"bind hwid", func(c Client) error { return c.BindHardwareID(ctx, "1a86:7523", false) }, `usbipd bind --hardware-id 1a86:7523`},
		{"unbind", func(c Client) error { return c.Unbind(ctx, "3-1.4") }, `usbipd unbind --busid 3-1.4`},
		{"unbind all", func(c Client) error { return c.UnbindAll(ctx) }, `usbipd unbind --all`},
	}
	for _, tc := range tests {
		t.Run(tc.name, func(t *testing.T) {
			m := testutil.NewMock()
			m.Replies[tc.want] = testutil.Reply{}
			if err := tc.run(Client{R: m, Exe: `C:\Program Files\usbipd-win\usbipd.exe`}); err != nil {
				t.Fatal(err)
			}
			if got := m.Keys(); !reflect.DeepEqual(got, []string{tc.want}) {
				t.Fatalf("got %q want %q", got, tc.want)
			}
		})
	}
}

func TestRejectsOptionLikeInput(t *testing.T) {
	m := testutil.NewMock()
	c := Client{R: m, Exe: "usbipd.exe"}
	ctx := context.Background()
	for _, bad := range []string{"--all", "1-2 --force", "", "1_2", "-1-2"} {
		if err := c.Bind(ctx, bad, false); err == nil {
			t.Errorf("Bind(%q): want error", bad)
		}
		if err := c.Unbind(ctx, bad); err == nil {
			t.Errorf("Unbind(%q): want error", bad)
		}
	}
	if err := c.BindHardwareID(ctx, "--force", false); err == nil {
		t.Error("BindHardwareID: want error")
	}
	if len(m.Calls) != 0 {
		t.Fatalf("no command may run for invalid input, got %v", m.Calls)
	}
}

func TestListAndErrors(t *testing.T) {
	m := testutil.NewMock()
	m.Replies["usbipd state"] = testutil.Reply{Stdout: stateFixture}
	devs, err := Client{R: m, Exe: "usbipd.exe"}.List(context.Background())
	if err != nil || len(devs) != 5 {
		t.Fatalf("devs=%d err=%v", len(devs), err)
	}
	m.Replies["usbipd bind --busid 1-2"] = testutil.Reply{ExitCode: 3, Stderr: "usbipd: error: Access denied; this operation requires administrator privileges."}
	err = Client{R: m, Exe: "usbipd.exe"}.Bind(context.Background(), "1-2", false)
	ee, ok := runner.AsExit(err)
	if !ok || ee.Result.ExitCode != 3 || !strings.Contains(err.Error(), "Access denied") {
		t.Fatalf("err=%v", err)
	}
}

func TestServiceRunning(t *testing.T) {
	ctx := context.Background()
	m := testutil.NewMock()
	m.Replies["sc query usbipd"] = testutil.Reply{Stdout: "SERVICE_NAME: usbipd\n        STATE              : 4  RUNNING \n"}
	if ok, err := ServiceRunning(ctx, m); err != nil || !ok {
		t.Fatalf("ok=%v err=%v", ok, err)
	}
	m.Replies["sc query usbipd"] = testutil.Reply{Stdout: "STATE : 1  STOPPED"}
	if ok, _ := ServiceRunning(ctx, m); ok {
		t.Fatal("stopped service reported running")
	}
	m.Replies["sc query usbipd"] = testutil.Reply{ExitCode: 1060, Stdout: "The specified service does not exist as an installed service."}
	if ok, err := ServiceRunning(ctx, m); ok || err != nil {
		t.Fatalf("missing service: ok=%v err=%v", ok, err)
	}
}
