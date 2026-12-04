// Command wnusb is the Phase 0 control app; see README.md.
package main

import (
	"context"
	"os"
	"os/signal"
	"runtime"

	"github.com/YourEnjoy/wnusb/internal/cli"
)

func main() {
	ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt)
	defer stop()
	os.Exit(cli.Run(ctx, cli.DefaultEnv(runtime.GOOS), os.Args[1:]))
}
