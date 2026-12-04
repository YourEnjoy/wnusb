package runner

import (
	"bytes"
	"context"
	"os"
	"strings"
	"testing"
)

func TestHelperProcess(t *testing.T) {
	if os.Getenv("WNUSB_HELPER") != "1" {
		return
	}
	switch os.Getenv("WNUSB_MODE") {
	case "ok":
		os.Stdout.WriteString("hello")
		os.Exit(0)
	case "fail":
		os.Stderr.WriteString("boom")
		os.Exit(3)
	}
}

func helper(t *testing.T, mode string) (string, []string) {
	t.Helper()
	t.Setenv("WNUSB_HELPER", "1")
	t.Setenv("WNUSB_MODE", mode)
	return os.Args[0], []string{"-test.run=TestHelperProcess"}
}

func TestExecRun(t *testing.T) {
	name, args := helper(t, "ok")
	res, err := Exec{}.Run(context.Background(), name, args...)
	if err != nil || res.Stdout != "hello" || res.ExitCode != 0 {
		t.Fatalf("res=%+v err=%v", res, err)
	}
	name, args = helper(t, "fail")
	res, err = Exec{}.Run(context.Background(), name, args...)
	ee, ok := AsExit(err)
	if !ok || res.ExitCode != 3 || ee.Result.Stderr != "boom" || !strings.Contains(err.Error(), "boom") {
		t.Fatalf("res=%+v err=%v", res, err)
	}
}

func TestExecMissingBinary(t *testing.T) {
	_, err := Exec{}.Run(context.Background(), "definitely-not-a-real-binary-wnusb")
	if err == nil {
		t.Fatal("want error")
	}
	if _, ok := AsExit(err); ok {
		t.Fatal("start failure must not look like an exit error")
	}
}

func TestCommandLineAndDryRun(t *testing.T) {
	got := CommandLine(`C:\Program Files\USBip\usbip.exe`, "attach", "--remote", "h")
	if got != `"C:\Program Files\USBip\usbip.exe" attach --remote h` {
		t.Fatalf("got %s", got)
	}
	var b bytes.Buffer
	res, err := DryRun{Out: &b}.Run(context.Background(), "usbipd.exe", "state")
	if err != nil || res != (Result{}) || b.String() != "+ usbipd.exe state\n" {
		t.Fatalf("res=%+v err=%v out=%q", res, err, b.String())
	}
}
