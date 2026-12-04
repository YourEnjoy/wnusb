# Third-party components

wnusb contains **no code or binaries from the usbipd-win / usbip-win2 projects below**. Its Qt apps start them as separate processes (`usbipd.exe`, `usbip.exe`, `sc.exe`) and talks to them only through their command lines and the USB/IP network protocol. Users install the unmodified upstream releases themselves, from the pinned URLs in the README. The wnusb installer does not bundle them.

| Project | Version | License | How wnusb relates to it |
| --- | --- | --- | --- |
| [dorssel/usbipd-win](https://github.com/dorssel/usbipd-win) | v5.3.0 | GPL-3.0-only | Separate program, run as an external process. Not vendored, linked or modified. |
| Oracle VirtualBox `VBoxUSB`/`VBoxUSBMon` drivers (shipped inside usbipd-win) | 7.2.2 | GPL-3.0 (see usbipd-win `Drivers/README.md`; source offer at <https://download.virtualbox.org/virtualbox/>) | Installed by the usbipd-win MSI, not by wnusb. |
| [vadimgrn/usbip-win2](https://github.com/vadimgrn/usbip-win2) | v.0.9.7.7 | BSD-2-Clause | Separate program and signed drivers, run as an external process. Not vendored. |
| [Qt 6](https://www.qt.io/) (Core, Gui, Widgets, Network) | 6.4+ (CI: 6.8) | LGPL-3.0 / GPL-3.0 / commercial (Qt's open-source modules) | wnusb's apps link Qt. The installer ships the Qt DLLs collected by `windeployqt`; they are dynamically linked and unmodified, so distributing them requires the LGPL notices and a pointer to the Qt sources (<https://download.qt.io/>). |
| [Inno Setup](https://jrsoftware.org/isinfo.php) | 6.3+ | Inno Setup License (build tool only) | Used to compile `installer/wnusb.iss`; the generated installer contains Inno's small setup stub. Not part of the repository. |

Keeping GPL software as a separately installed program that wnusb merely invokes is the "aggregate" arrangement. If wnusb is ever redistributed together with an upstream installer, ship it unmodified, include the upstream license text and keep the source-offer pointers above. Do not copy upstream source into this repository, and do not link wnusb against GPL code, without a licensing review.

The Qt DLLs shipped by the installer must be accompanied by the Qt LGPL-3.0 text and the Qt source pointer before any public release; that has not been added yet. wnusb's own license has not been chosen yet.
