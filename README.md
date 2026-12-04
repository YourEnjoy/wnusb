# wnusb

Minimal PC-to-PC link over USB, written in Python (`pyserial`). It speaks a small CRC-checked framed protocol over a serial port, so it works with any USB link that shows up as a serial port on both PCs. It supports ping, text messages and file transfer with ACK/retry.

## Hardware (real USB required)

Two PCs cannot be connected with a plain USB-A to USB-A cable: both are hosts and it can short or damage the ports. Use one of these:

| Option | Cable | Port on each PC |
|---|---|---|
| A. USB host-to-host bridge cable (Prolific PL-25A1 / ASIX style "USB Easy Transfer" with a chip in the middle) | one bridge cable | appears as a network/serial device, depending on chip and driver |
| B. Two USB-to-serial (UART/TTL) adapters, null-modem wired | 2 adapters; TX1->RX2, RX1->TX2, GND-GND (3.3 V or 5 V logic must match, never connect VCC) | `/dev/ttyUSB0` or `COMx` |
| C. USB gadget mode on one side (Raspberry Pi Zero/4, other SBC with `g_serial`/`g_acm_ms` or a USB-C OTG port) | normal USB cable between PC (host) and gadget-capable device (device) | PC sees `/dev/ttyACM0`; the device side sees `/dev/ttyGS0` |

Roles: with A and B the PCs are symmetric (each opens its own local port). With C the gadget runs `listen` on `/dev/ttyGS0` and the host PC runs `ping`, `send` or `sendfile` on `/dev/ttyACM0`.

## Install

```
pip install -r requirements.txt
```

## Manual test (two PCs)

1. Connect the cable and find the port on each PC: `python -m wnusb list` (Linux: `/dev/ttyUSB*`/`ttyACM*`, you may need `sudo usermod -aG dialout $USER`; Windows: `COMx`).
2. PC-B: `python -m wnusb listen -p <PORT_B> -d ./received`
3. PC-A: `python -m wnusb ping -p <PORT_A>` and expect 4 lines with `ping N: x ms`.
4. PC-A: `python -m wnusb send -p <PORT_A> "hello"`. PC-B prints `message: hello`.
5. PC-A: `python -m wnusb sendfile -p <PORT_A> some.file`. PC-B prints `file ok ...` and PC-A prints the same sha256. Compare with `sha256sum`.

Use `-b` to change the baud rate (default 115200). It is ignored by native USB CDC links but matters for UART adapters.

## Tests (no hardware)

```
pip install pytest
python -m pytest
```

The tests cover framing/resync, ping, message and file transfer, ACK retry after a dropped frame, timeout with no peer, and the CLI end to end over two `pyserial` ports bridged through pseudo-terminals.
