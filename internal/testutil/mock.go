// Package testutil provides a scripted runner standing in for the upstream CLIs.
package testutil

import (
	"context"
	"fmt"
	"strings"
	"sync"

	"github.com/YourEnjoy/wnusb/internal/runner"
)

// Reply is the scripted outcome for a command.
type Reply struct {
	Stdout   string
	Stderr   string
	ExitCode int
}

// Mock records every command and answers from a script keyed by the joined
// command line ("<basename> <args...>", basename lower-cased, without .exe).
type Mock struct {
	mu      sync.Mutex
	Calls   [][]string
	Replies map[string]Reply
}

func NewMock() *Mock { return &Mock{Replies: map[string]Reply{}} }

func key(name string, args []string) string {
	base := name
	if i := strings.LastIndexAny(base, `\/`); i >= 0 {
		base = base[i+1:]
	}
	base = strings.TrimSuffix(strings.ToLower(base), ".exe")
	return strings.Join(append([]string{base}, args...), " ")
}

// Run implements runner.Runner.
func (m *Mock) Run(_ context.Context, name string, args ...string) (runner.Result, error) {
	m.mu.Lock()
	defer m.mu.Unlock()
	m.Calls = append(m.Calls, append([]string{name}, args...))
	k := key(name, args)
	rep, ok := m.Replies[k]
	if !ok {
		return runner.Result{}, fmt.Errorf("mock: unscripted command %q", k)
	}
	res := runner.Result{Stdout: rep.Stdout, Stderr: rep.Stderr, ExitCode: rep.ExitCode}
	if rep.ExitCode != 0 {
		return res, &runner.ExitError{Name: name, Args: args, Result: res}
	}
	return res, nil
}

// Keys returns the recorded command lines in the same form as Replies keys.
func (m *Mock) Keys() []string {
	m.mu.Lock()
	defer m.mu.Unlock()
	var out []string
	for _, c := range m.Calls {
		out = append(out, key(c[0], c[1:]))
	}
	return out
}
