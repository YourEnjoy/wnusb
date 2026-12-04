//go:build !windows

package cli

import (
	"bytes"
	"context"
	"os"
	"path/filepath"
	"strings"
	"testing"

	"github.com/YourEnjoy/wnusb/internal/runner"
)

// Runs the real process runner against stand-in "usbipd"/"usbip" shell scripts
// that print upstream-shaped output and log their argv, covering the exec path
// that the mock-based tests skip.
func TestRealExecAgainstFakeUpstreamBinaries(t *testing.T) {
	dir := t.TempDir()
	log := filepath.Join(dir, "calls.log")
	write := func(name, body string) string {
		p := filepath.Join(dir, name)
		if err := os.WriteFile(p, []byte("#!/bin/sh\necho \"$(basename $0) $*\" >> '"+log+"'\n"+body), 0o755); err != nil {
			t.Fatal(err)
		}
		return p
	}
	fakeD := write("usbipd", `case "$1" in
state) cat <<'JSON'
`+stateJSON+`
JSON
;;
bind) [ "$2" = "--busid" ] && [ "$3" = "9-9" ] && { echo "usbipd: error: There is no device with busid '9-9'." >&2; exit 1; }; exit 0;;
*) exit 0;;
esac
`)
	fakeC := write("usbip", `case "$1" in
attach) echo 4;;
port) printf 'Imported USB devices\n====================\nPort 04: device in use at High Speed(480Mbps)\n         QinHeng : CH340 (1a86:7523)\n           -> usbip://10.0.0.5:3240/1-2\n           -> remote bus/dev 001/002\n';;
esac
`)

	var out, errb bytes.Buffer
	env := Env{Stdout: &out, Stderr: &errb, Runner: runner.Exec{}, Getenv: func(string) string { return "" }, FileExists: func(string) bool { return false }, GOOS: "linux"}
	do := func(args ...string) int {
		out.Reset()
		errb.Reset()
		return Run(context.Background(), env, append([]string{"--usbipd-exe", fakeD, "--usbip-exe", fakeC}, args...))
	}

	if c := do("server", "list"); c != 0 || !strings.Contains(out.String(), "1a86:7523") {
		t.Fatalf("list: %d %s %s", c, out.String(), errb.String())
	}
	if c := do("server", "share", "--busid", "1-2"); c != 0 {
		t.Fatalf("share: %d %s", c, errb.String())
	}
	if c := do("server", "share", "--busid", "9-9"); c != ExitFailure || !strings.Contains(errb.String(), "no device with busid") {
		t.Fatalf("share failure: %d %s", c, errb.String())
	}
	if c := do("client", "attach", "--host", "10.0.0.5", "--busid", "1-2"); c != 0 || !strings.Contains(out.String(), "hub port 4") {
		t.Fatalf("attach: %d %s %s", c, out.String(), errb.String())
	}
	if c := do("client", "status"); c != 0 || !strings.Contains(out.String(), "10.0.0.5:3240/1-2") {
		t.Fatalf("status: %d %s", c, out.String())
	}
	if c := do("client", "detach", "--port", "4"); c != 0 {
		t.Fatalf("detach: %d", c)
	}

	b, _ := os.ReadFile(log)
	want := []string{
		"usbipd state",
		"usbipd bind --busid 1-2",
		"usbipd bind --busid 9-9",
		"usbip attach --remote 10.0.0.5 --bus-id 1-2 --terse",
		"usbip port",
		"usbip detach --port 4",
	}
	if got := strings.Split(strings.TrimSpace(string(b)), "\n"); strings.Join(got, "|") != strings.Join(want, "|") {
		t.Fatalf("argv log:\n%s", b)
	}
}
