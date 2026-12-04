"""Command line: ``python -m wnusb {list,ping,listen,send,sendfile} ...``."""

from __future__ import annotations

import argparse
import sys

from .link import Link, LinkError, open_port


def main(argv=None) -> int:
    p = argparse.ArgumentParser(prog="wnusb", description="PC-to-PC link over a USB serial connection")
    sub = p.add_subparsers(dest="cmd", required=True)
    sub.add_parser("list", help="list serial ports")
    for name, helptext in (("ping", "round-trip test"), ("listen", "run on the peer: answer pings, receive data"),
                           ("send", "send a text message"), ("sendfile", "send a file")):
        sp = sub.add_parser(name, help=helptext)
        sp.add_argument("-p", "--port", required=True, help="e.g. /dev/ttyACM0, COM5, or a pyserial URL")
        sp.add_argument("-b", "--baud", type=int, default=115200)
        if name == "ping":
            sp.add_argument("-c", "--count", type=int, default=4)
        if name == "listen":
            sp.add_argument("-d", "--dir", default=".", help="directory for received files")
            sp.add_argument("--once", action="store_true", help="exit after one file")
        if name == "send":
            sp.add_argument("text")
        if name == "sendfile":
            sp.add_argument("path")
    args = p.parse_args(argv)

    if args.cmd == "list":
        from serial.tools import list_ports
        for port in list_ports.comports():
            print(f"{port.device}\t{port.description}\t{port.hwid}")
        return 0

    try:
        with Link(open_port(args.port, args.baud)) as link:
            if args.cmd == "ping":
                for i in range(args.count):
                    print(f"ping {i + 1}: {link.ping() * 1000:.1f} ms")
            elif args.cmd == "listen":
                print(f"listening on {args.port} @ {args.baud} (Ctrl-C to stop)", flush=True)
                try:
                    link.serve(args.dir, on_event=lambda s: print(s, flush=True), once=args.once)
                except KeyboardInterrupt:
                    pass
            elif args.cmd == "send":
                link.send_message(args.text)
                print("delivered")
            elif args.cmd == "sendfile":
                digest = link.send_file(args.path)
                print(f"delivered, sha256={digest}")
    except (LinkError, OSError) as e:
        print(f"error: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
