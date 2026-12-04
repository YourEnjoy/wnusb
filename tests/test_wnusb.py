import os
import select
import socket
import subprocess
import sys
import threading
import time

import pytest

from wnusb import Frame, FrameType, Link, LinkError, decode_stream, encode_frame, open_port


class SockPort:
    """Minimal serial-like wrapper over a socket; optionally corrupts/drops writes."""

    def __init__(self, sock, drop_first_n=0):
        self.s = sock
        self.s.settimeout(0.05)
        self.drop = drop_first_n

    def write(self, b):
        if self.drop > 0:
            self.drop -= 1
            return
        self.s.sendall(b)

    def read(self, n):
        try:
            return self.s.recv(n)
        except (socket.timeout, BlockingIOError):
            return b""

    def close(self):
        self.s.close()


def pair(**kw):
    a, b = socket.socketpair()
    return SockPort(a, **kw), SockPort(b)


def test_roundtrip_and_resync():
    f = Frame(FrameType.DATA, 7, b"hello")
    buf = bytearray(b"\x00garbage\xa5" + encode_frame(f)[:-1])
    assert decode_stream(buf) == []
    buf.extend(encode_frame(f)[-1:])
    assert decode_stream(buf) == [f]


def test_bad_crc_skipped():
    good = encode_frame(Frame(FrameType.DATA, 1, b"ok"))
    bad = bytearray(encode_frame(Frame(FrameType.DATA, 2, b"xx")))
    bad[6] ^= 0xFF
    assert decode_stream(bytearray(bytes(bad) + good)) == [Frame(FrameType.DATA, 1, b"ok")]


def run_server(port, out_dir, events, **kw):
    stop = threading.Event()
    t = threading.Thread(target=lambda: Link(port).serve(str(out_dir), events.append, stop.is_set, **kw), daemon=True)
    t.start()
    return stop, t


def test_ping_message_file(tmp_path):
    a, b = pair()
    events = []
    src = tmp_path / "in.bin"
    src.write_bytes(os.urandom(10_000))
    out = tmp_path / "out"
    out.mkdir()
    stop, t = run_server(b, out, events)
    with Link(a) as link:
        assert link.ping() < 1
        link.send_message("hi there")
        link.send_file(str(src))
    stop.set(); t.join()
    assert (out / "in.bin").read_bytes() == src.read_bytes()
    assert "message: hi there" in events
    assert any(e.startswith("file ok") for e in events)


def test_retry_after_dropped_frame(tmp_path):
    a, b = pair(drop_first_n=1)
    events = []
    stop, t = run_server(b, tmp_path, events)
    link = Link(a, ack_timeout=0.3)
    link.send_message("retry me")
    stop.set(); t.join()
    assert events.count("message: retry me") == 1


def test_no_peer_times_out():
    a, _b = pair()
    with pytest.raises(LinkError):
        Link(a).ping(timeout=0.2)


def test_cli_end_to_end_over_pty_bridge(tmp_path):
    """Two CLI processes talk through real pyserial ports (ptys) bridged like a USB link."""
    ma, sa = os.openpty()
    mb, sb = os.openpty()
    for fd in (sa, sb):
        import tty
        tty.setraw(fd)
    names = os.ttyname(sa), os.ttyname(sb)
    done = threading.Event()

    def bridge():
        while not done.is_set():
            r, _, _ = select.select([ma, mb], [], [], 0.1)
            for fd in r:
                data = os.read(fd, 4096)
                os.write(mb if fd == ma else ma, data)

    threading.Thread(target=bridge, daemon=True).start()
    out = tmp_path / "recv"
    out.mkdir()
    src = tmp_path / "hello.txt"
    src.write_text("over usb\n" * 500)
    env = dict(os.environ, PYTHONPATH=os.getcwd())
    py = [sys.executable, "-m", "wnusb"]
    srv = subprocess.Popen(py + ["listen", "-p", names[1], "-d", str(out), "--once"], env=env,
                           stdout=subprocess.PIPE, text=True)
    try:
        assert srv.stdout.readline().startswith("listening")
        r = subprocess.run(py + ["ping", "-p", names[0], "-c", "2"], env=env, capture_output=True, text=True, timeout=20)
        assert r.returncode == 0, r.stderr
        r = subprocess.run(py + ["sendfile", "-p", names[0], str(src)], env=env, capture_output=True, text=True, timeout=30)
        assert r.returncode == 0, r.stderr
        srv.wait(timeout=10)
    finally:
        srv.kill()
        done.set()
    assert (out / "hello.txt").read_text() == src.read_text()
