"""Reliable-ish request/response link on top of any byte stream (pyserial port)."""

from __future__ import annotations

import hashlib
import os
import struct
import time
from typing import BinaryIO, Callable, Optional

from .protocol import MAX_PAYLOAD, Frame, FrameType, decode_stream, encode_frame

CHUNK = 1024


class LinkError(RuntimeError):
    pass


def open_port(port: str, baud: int = 115200, timeout: float = 0.1):
    """Open a serial port (``/dev/ttyACM0``, ``COM5``, or a pyserial URL such as ``socket://``)."""
    import serial

    if "://" in port:
        return serial.serial_for_url(port, baudrate=baud, timeout=timeout)
    return serial.Serial(port, baudrate=baud, timeout=timeout)


class Link:
    """Wraps an object with ``read(n)``/``write(b)`` (pyserial.Serial or compatible)."""

    def __init__(self, port, retries: int = 3, ack_timeout: float = 1.0):
        self.port = port
        self.retries = retries
        self.ack_timeout = ack_timeout
        self._buf = bytearray()
        self._pending: list[Frame] = []
        self._seq = 0

    def close(self) -> None:
        self.port.close()

    def __enter__(self) -> "Link":
        return self

    def __exit__(self, *exc) -> None:
        self.close()

    def send_frame(self, frame: Frame) -> None:
        self.port.write(encode_frame(frame))
        flush = getattr(self.port, "flush", None)
        if flush:
            flush()

    def recv_frame(self, timeout: Optional[float] = None) -> Optional[Frame]:
        deadline = None if timeout is None else time.monotonic() + timeout
        while True:
            if self._pending:
                return self._pending.pop(0)
            data = self.port.read(max(1, getattr(self.port, "in_waiting", 0) or 1))
            if data:
                self._buf.extend(data)
                self._pending.extend(decode_stream(self._buf))
                continue
            if deadline is not None and time.monotonic() >= deadline:
                return None

    def _next_seq(self) -> int:
        self._seq = (self._seq + 1) & 0xFF
        return self._seq

    def _send_reliable(self, ftype: FrameType, payload: bytes) -> None:
        seq = self._next_seq()
        for _ in range(self.retries + 1):
            self.send_frame(Frame(ftype, seq, payload))
            deadline = time.monotonic() + self.ack_timeout
            while (left := deadline - time.monotonic()) > 0:
                f = self.recv_frame(left)
                if f is None:
                    break
                if f.type == FrameType.ACK and f.seq == seq:
                    return
        raise LinkError(f"no ACK for {ftype.name} seq={seq} after {self.retries + 1} tries")

    def ping(self, timeout: float = 1.0) -> float:
        """Round-trip time in seconds; raises LinkError on timeout."""
        start = time.monotonic()
        token = os.urandom(8)
        seq = self._next_seq()
        self.send_frame(Frame(FrameType.PING, seq, token))
        deadline = start + timeout
        while (left := deadline - time.monotonic()) > 0:
            f = self.recv_frame(left)
            if f is None:
                break
            if f.type == FrameType.PONG and f.payload == token:
                return time.monotonic() - start
        raise LinkError("ping timed out (check cable, port, and that the peer is running 'wnusb listen')")

    def send_message(self, text: str) -> None:
        data = text.encode()
        if len(data) > MAX_PAYLOAD:
            raise LinkError("message too long")
        self._send_reliable(FrameType.DATA, data)

    def send_file(self, path: str, progress: Optional[Callable[[int, int], None]] = None) -> str:
        size = os.path.getsize(path)
        name = os.path.basename(path).encode()
        sha = hashlib.sha256()
        self._send_reliable(FrameType.FILE_START, struct.pack(">Q", size) + name)
        sent = 0
        with open(path, "rb") as fh:
            while chunk := fh.read(CHUNK):
                sha.update(chunk)
                self._send_reliable(FrameType.FILE_CHUNK, chunk)
                sent += len(chunk)
                if progress:
                    progress(sent, size)
        self._send_reliable(FrameType.FILE_END, sha.digest())
        return sha.hexdigest()

    def serve(self, out_dir: str = ".", on_event: Callable[[str], None] = lambda s: None,
              stop: Callable[[], bool] = lambda: False, once: bool = False) -> None:
        """Answer pings, print messages, and store incoming files in ``out_dir``."""
        fh: Optional[BinaryIO] = None
        sha = hashlib.sha256()
        expect = 0
        got = 0
        last_seq: Optional[int] = None
        try:
            while not stop():
                f = self.recv_frame(0.2)
                if f is None:
                    continue
                if f.type == FrameType.PING:
                    self.send_frame(Frame(FrameType.PONG, f.seq, f.payload))
                    continue
                if f.type not in (FrameType.DATA, FrameType.FILE_START, FrameType.FILE_CHUNK, FrameType.FILE_END):
                    continue
                duplicate = f.seq == last_seq  # sender retried because our ACK was lost
                last_seq = f.seq
                if not duplicate:
                    if f.type == FrameType.DATA:
                        on_event(f"message: {f.payload.decode(errors='replace')}")
                    elif f.type == FrameType.FILE_START:
                        expect = struct.unpack(">Q", f.payload[:8])[0]
                        name = os.path.basename(f.payload[8:].decode(errors="replace")) or "received.bin"
                        if fh:
                            fh.close()
                        fh = open(os.path.join(out_dir, name), "wb")
                        sha, got = hashlib.sha256(), 0
                        on_event(f"receiving {name} ({expect} bytes)")
                    elif f.type == FrameType.FILE_CHUNK and fh:
                        fh.write(f.payload)
                        sha.update(f.payload)
                        got += len(f.payload)
                    elif f.type == FrameType.FILE_END and fh:
                        fh.close()
                        fh = None
                        ok = got == expect and sha.digest() == f.payload
                        on_event(f"file {'ok' if ok else 'CORRUPT'}: {got}/{expect} bytes sha256={sha.hexdigest()}")
                        if once:
                            self.send_frame(Frame(FrameType.ACK, f.seq))
                            return
                self.send_frame(Frame(FrameType.ACK, f.seq))
        finally:
            if fh:
                fh.close()
