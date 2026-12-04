# Third-party components

wnusb (Phase 0) contains **no code or binaries from the projects below**. It starts them as separate processes (`usbipd.exe`, `usbip.exe`, `sc.exe`) and talks to them only through their command lines and the USB/IP network protocol. Users install the unmodified upstream releases themselves, from the pinned URLs in the README.

| Project | Version | License | How wnusb relates to it |
| --- | --- | --- | --- |
| [dorssel/usbipd-win](https://github.com/dorssel/usbipd-win) | v5.3.0 | GPL-3.0-only | Separate program, run as an external process. Not vendored, linked or modified. |
| Oracle VirtualBox `VBoxUSB`/`VBoxUSBMon` drivers (shipped inside usbipd-win) | 7.2.2 | GPL-3.0 (see usbipd-win `Drivers/README.md`; source offer at <https://download.virtualbox.org/virtualbox/>) | Installed by the usbipd-win MSI, not by wnusb. |
| [vadimgrn/usbip-win2](https://github.com/vadimgrn/usbip-win2) | v.0.9.7.7 | BSD-2-Clause | Separate program and signed drivers, run as an external process. Not vendored. |

Keeping GPL software as a separately installed program that wnusb merely invokes is the "aggregate" arrangement. If wnusb is ever redistributed together with an upstream installer, ship it unmodified, include the upstream license text and keep the source-offer pointers above. Do not copy upstream source into this repository, and do not link wnusb against GPL code, without a licensing review.

wnusb's own license has not been chosen yet.
