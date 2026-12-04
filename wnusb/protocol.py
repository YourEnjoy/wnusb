"""Wire format: MAGIC(2) | type(1) | seq(1) | len(2, BE) | payload | crc32(4, BE).

The CRC covers type, seq, len and payload. The decoder resynchronises on MAGIC,
so garbage or a half-received frame (e.g. cable replugged) is skipped.
"""

from __future__ import annotations

import enum
import struct
import zlib
from dataclasses import dataclass

MAGIC = b"\xa5\x5a"
HEADER = struct.Struct(">2sBBH")
MAX_PAYLOAD = 4096


class FrameError(ValueError):
    pass


class FrameType(enum.IntEnum):
    PING = 1
    PONG = 2
    DATA = 3
    ACK = 4
    FILE_START = 5
    FILE_CHUNK = 6
    FILE_END = 7


@dataclass(frozen=True)
class Frame:
    type: FrameType
    seq: int = 0
    payload: bytes = b""


def encode_frame(frame: Frame) -> bytes:
    if len(frame.payload) > MAX_PAYLOAD:
        raise FrameError(f"payload too large: {len(frame.payload)} > {MAX_PAYLOAD}")
    head = HEADER.pack(MAGIC, int(frame.type), frame.seq & 0xFF, len(frame.payload))
    crc = zlib.crc32(head[2:] + frame.payload) & 0xFFFFFFFF
    return head + frame.payload + struct.pack(">I", crc)


def decode_stream(buf: bytearray) -> list[Frame]:
    """Consume as many complete, valid frames as possible from ``buf`` (in place)."""
    frames: list[Frame] = []
    while True:
        i = buf.find(MAGIC)
        if i < 0:
            del buf[: max(0, len(buf) - 1)]  # keep a possible trailing first magic byte
            return frames
        del buf[:i]
        if len(buf) < HEADER.size:
            return frames
        _, ftype, seq, length = HEADER.unpack_from(buf)
        if length > MAX_PAYLOAD:
            del buf[:1]
            continue
        total = HEADER.size + length + 4
        if len(buf) < total:
            return frames
        body = bytes(buf[2 : HEADER.size + length])
        (crc,) = struct.unpack_from(">I", buf, HEADER.size + length)
        if zlib.crc32(body) & 0xFFFFFFFF != crc:
            del buf[:1]
            continue
        try:
            t = FrameType(ftype)
        except ValueError:
            del buf[:1]
            continue
        frames.append(Frame(t, seq, bytes(buf[HEADER.size : HEADER.size + length])))
        del buf[:total]
