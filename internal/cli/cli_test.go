package cli

import (
	"bytes"
	"context"
	"reflect"
	"strings"
	"testing"

	"github.com/YourEnjoy/wnusb/internal/testutil"
)

const stateJSON = `{"Devices":[
 {"BusId":"1-2","ClientIPAddress":null,"Description":"USB-SERIAL CH340 (COM3)","InstanceId":"USB\\VID_1A86&PID_7523\\5&1","IsForced":false,"PersistedGuid":null,"StubInstanceId":null},
 {"BusId":"1-4","ClientIPAddress":"192.168.1.20","Description":"USB Input Device","InstanceId":"USB\\VID_046D&PID_C52B\\5&2","IsForced":false,"PersistedGuid":"11111111-2222-3333-4444-555555555555","StubInstanceId":null}
]}`

type result struct {
	code        int
	stdout, err string
}

func run(t *testing.T, m *testutil.Mock, args ...string) result {
	t.Helper()
	var out, errb bytes.Buffer
	env := Env{
		Stdout: &out, Stderr: &errb, Runner: m,
		Getenv:     func(string) string { return "" },
		FileExists: func(string) bool { return false },
		GOOS:       "windows",
	}
	code := Run(context.Background(), env, args)
	return result{code, out.String(), errb.String()}
}

func TestServerWorkflow(t *testing.T) {
	m := testutil.NewMock()
	m.Replies["usbipd state"] = testutil.Reply{Stdout: stateJSON}
	m.Replies["usbipd bind --busid 1-2"] = testutil.Reply{}
	m.Replies["usbipd bind --hardware-id 1a86:7523 --force"] = testutil.Reply{}
	m.Replies["usbipd unbind --busid 1-2"] = testutil.Reply{}
	m.Replies["usbipd unbind --all"] = testutil.Reply{}
	m.Replies["sc query usbipd"] = testutil.Reply{Stdout: "STATE : 4 RUNNING"}

	r := run(t, m, "server", "list")
	if r.code != 0 || !strings.Contains(r.stdout, "1a86:7523") || !strings.Contains(r.stdout, "Attached") || !strings.Contains(r.stdout, "192.168.1.20") {
		t.Fatalf("list: %+v", r)
	}
	if r := run(t, m, "server", "share", "--busid", "1-2"); r.code != 0 || !strings.Contains(r.stdout, "unencrypted") {
		t.Fatalf("share: %+v", r)
	}
	if r := run(t, m, "server", "share", "--hardware-id", "1a86:7523", "--force"); r.code != 0 {
		t.Fatalf("share hwid: %+v", r)
	}
	r = run(t, m, "server", "status")
	if r.code != 0 || !strings.Contains(r.stdout, "usbipd service: running") || !strings.Contains(r.stdout, "1-4") || strings.Contains(r.stdout, "1-2 ") {
		t.Fatalf("status: %+v", r)
	}
	if r := run(t, m, "server", "unshare", "--busid", "1-2"); r.code != 0 {
		t.Fatalf("unshare: %+v", r)
	}
	if r := run(t, m, "server", "unshare", "--all"); r.code != 0 {
		t.Fatalf("unshare all: %+v", r)
	}
}

func TestClientWorkflow(t *testing.T) {
	m := testutil.NewMock()
	m.Replies["usbip list --remote 192.168.1.10"] = testutil.Reply{Stdout: "Exportable USB devices\n======================\n    1-2     : QinHeng : CH340 (1a86:7523)\n            : path\n"}
	m.Replies["usbip attach --remote 192.168.1.10 --bus-id 1-2 --terse"] = testutil.Reply{Stdout: "1\n"}
	m.Replies["usbip port"] = testutil.Reply{Stdout: "Imported USB devices\n====================\nPort 01: device in use at High Speed(480Mbps)\n         QinHeng : CH340 (1a86:7523)\n           -> usbip://192.168.1.10:3240/1-2\n           -> remote bus/dev 001/002\n"}
	m.Replies["usbip detach --port 1"] = testutil.Reply{}
	m.Replies["usbip detach --all"] = testutil.Reply{}
	m.Replies["usbip attach --stop-all"] = testutil.Reply{}

	if r := run(t, m, "client", "list", "--host", "192.168.1.10"); r.code != 0 || !strings.Contains(r.stdout, "1-2") || !strings.Contains(r.stdout, "1a86:7523") {
		t.Fatalf("list: %+v", r)
	}
	if r := run(t, m, "client", "attach", "--host", "192.168.1.10", "--busid", "1-2"); r.code != 0 || !strings.Contains(r.stdout, "virtual hub port 1") {
		t.Fatalf("attach: %+v", r)
	}
	if r := run(t, m, "client", "status"); r.code != 0 || !strings.Contains(r.stdout, "192.168.1.10:3240/1-2") {
		t.Fatalf("status: %+v", r)
	}
	if r := run(t, m, "client", "detach", "--port", "1"); r.code != 0 {
		t.Fatalf("detach: %+v", r)
	}
	if r := run(t, m, "client", "detach", "--all"); r.code != 0 {
		t.Fatalf("detach all: %+v", r)
	}
	if r := run(t, m, "client", "stop-attach", "--all"); r.code != 0 {
		t.Fatalf("stop-attach: %+v", r)
	}
}

func TestClientEmptyStatus(t *testing.T) {
	m := testutil.NewMock()
	m.Replies["usbip port"] = testutil.Reply{}
	if r := run(t, m, "client", "status"); r.code != 0 || !strings.Contains(r.stdout, "no virtual USB devices") {
		t.Fatalf("%+v", r)
	}
}

func TestUsageErrorsRunNothing(t *testing.T) {
	cases := [][]string{
		{"server"},
		{"server", "share"},
		{"server", "share", "--busid", "1-2", "--hardware-id", "1a86:7523"},
		{"server", "unshare"},
		{"server", "unshare", "--busid", "1-2", "--all"},
		{"server", "share", "--busid", "--force"},
		{"client", "list"},
		{"client", "attach", "--host", "h"},
		{"client", "detach"},
		{"client", "detach", "--port", "1", "--all"},
		{"client", "stop-attach", "--host", "h"},
		{"client", "bogus"},
		{"bogus"},
		{"doctor", "--role", "nope"},
		{"server", "list", "extra"},
		{"--nope"},
	}
	for _, args := range cases {
		m := testutil.NewMock()
		r := run(t, m, args...)
		if r.code != ExitUsage && r.code != ExitFailure {
			t.Errorf("%v: code %d", args, r.code)
		}
		if len(m.Calls) != 0 {
			t.Errorf("%v: ran %v", args, m.Calls)
		}
		if r.code == ExitOK {
			t.Errorf("%v: should fail", args)
		}
	}
}

func TestInvalidValuesRejectedBeforeExec(t *testing.T) {
	m := testutil.NewMock()
	for _, args := range [][]string{
		{"client", "attach", "--host", "-r", "--busid", "1-2"},
		{"client", "attach", "--host", "h", "--busid", "1-2;calc"},
		{"server", "share", "--busid", "1-2 --force"},
		{"client", "detach", "--port", "999"},
		{"client", "list", "--host", "h", "--tcp-port", "22"},
	} {
		if r := run(t, m, args...); r.code == ExitOK {
			t.Errorf("%v accepted", args)
		}
	}
	if len(m.Calls) != 0 {
		t.Fatalf("ran %v", m.Calls)
	}
}

func TestAccessDeniedHint(t *testing.T) {
	m := testutil.NewMock()
	m.Replies["usbipd bind --busid 1-2"] = testutil.Reply{ExitCode: 3, Stderr: "usbipd: error: Access denied"}
	r := run(t, m, "server", "share", "--busid", "1-2")
	if r.code != ExitFailure || !strings.Contains(r.err, "elevated") {
		t.Fatalf("%+v", r)
	}
}

func TestDryRunPrintsCommandsOnly(t *testing.T) {
	var out, errb bytes.Buffer
	env := Env{Stdout: &out, Stderr: &errb, Getenv: func(string) string { return "" }, FileExists: func(string) bool { return false }, GOOS: "windows"}
	code := Run(context.Background(), env, []string{"--dry-run", "client", "attach", "--host", "10.0.0.5", "--busid", "1-2"})
	if code != 0 {
		t.Fatalf("code %d: %s", code, errb.String())
	}
	if got := strings.TrimSpace(errb.String()); got != "+ usbip.exe attach --remote 10.0.0.5 --bus-id 1-2 --terse" {
		t.Fatalf("got %q", got)
	}
	if out.Len() != 0 {
		t.Fatalf("dry-run printed to stdout: %q", out.String())
	}
	errb.Reset()
	code = Run(context.Background(), env, []string{"--dry-run", "server", "share", "--busid", "1-2", "--force"})
	if code != 0 || strings.TrimSpace(errb.String()) != "+ usbipd.exe bind --busid 1-2 --force" {
		t.Fatalf("code %d: %q", code, errb.String())
	}
}

func TestExecutableResolution(t *testing.T) {
	m := testutil.NewMock()
	m.Replies["usbipd state"] = testutil.Reply{Stdout: stateJSON}
	var out, errb bytes.Buffer
	env := Env{
		Stdout: &out, Stderr: &errb, Runner: m,
		Getenv:     func(k string) string { return map[string]string{"WNUSB_USBIPD_EXE": `D:\tools\usbipd.exe`}[k] },
		FileExists: func(string) bool { return true },
		GOOS:       "windows",
	}
	Run(context.Background(), env, []string{"server", "list"})
	Run(context.Background(), env, []string{"--usbipd-exe", `E:\x\usbipd.exe`, "server", "list"})
	m.Replies["usbip port"] = testutil.Reply{}
	Run(context.Background(), env, []string{"client", "status"})
	var exes []string
	for _, c := range m.Calls {
		exes = append(exes, c[0])
	}
	want := []string{`D:\tools\usbipd.exe`, `E:\x\usbipd.exe`, `C:\Program Files\USBip\usbip.exe`}
	if !reflect.DeepEqual(exes, want) {
		t.Fatalf("got %q", exes)
	}
}

func TestDoctor(t *testing.T) {
	m := testutil.NewMock()
	m.Replies["usbipd --help"] = testutil.Reply{Stdout: "usbipd-win 5.3.0\n\nDescription:\n  Shares locally connected USB devices\n"}
	m.Replies["sc query usbipd"] = testutil.Reply{Stdout: "STATE : 4 RUNNING"}
	m.Replies["usbipd state"] = testutil.Reply{Stdout: stateJSON}
	m.Replies["usbip --version"] = testutil.Reply{Stdout: "0.9.7.7\n"}
	m.Replies["usbip port"] = testutil.Reply{}
	r := run(t, m, "doctor")
	if r.code != 0 || strings.Contains(r.stdout, "[FAIL]") || strings.Contains(r.stdout, "[WARN]") {
		t.Fatalf("%+v", r)
	}

	m.Replies["usbip --version"] = testutil.Reply{Stdout: "0.9.8.1\n"}
	r = run(t, m, "doctor", "--role", "client")
	if r.code != 0 || !strings.Contains(r.stdout, "[WARN]") || !strings.Contains(r.stdout, "differs from pinned 0.9.7.7") {
		t.Fatalf("version drift: %+v", r)
	}

	m.Replies["sc query usbipd"] = testutil.Reply{Stdout: "STATE : 1 STOPPED"}
	r = run(t, m, "doctor", "--role", "server")
	if r.code != ExitFailure || !strings.Contains(r.stdout, "[FAIL] usbipd service is not running") {
		t.Fatalf("stopped service: %+v", r)
	}

	m2 := testutil.NewMock()
	r = run(t, m2, "doctor", "--role", "client")
	if r.code != ExitFailure || strings.Count(r.stdout, "[FAIL]") != 2 {
		t.Fatalf("missing binaries: %+v", r)
	}
}

func TestVersionsAndHelp(t *testing.T) {
	m := testutil.NewMock()
	if r := run(t, m, "versions"); r.code != 0 || !strings.Contains(r.stdout, "5.3.0") || !strings.Contains(r.stdout, "0.9.7.7") {
		t.Fatalf("%+v", r)
	}
	if r := run(t, m); r.code != 0 || !strings.Contains(r.stdout, "Usage:") {
		t.Fatalf("%+v", r)
	}
}
