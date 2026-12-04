"""wnusb: minimal PC-to-PC link over a USB serial connection."""

from .protocol import Frame, FrameError, FrameType, decode_stream, encode_frame
from .link import Link, LinkError, open_port

__all__ = [
    "Frame", "FrameError", "FrameType", "decode_stream", "encode_frame",
    "Link", "LinkError", "open_port",
]
__version__ = "0.1.0"
