# Third-party components

The wnusb **source repository** contains no code or binaries from the usbipd-win / usbip-win2 projects below. The wnusb Qt apps start them as separate processes (`usbipd.exe`, `usbip.exe`, `sc.exe`) and talk to them only through their command lines and the USB/IP network protocol.

The **wnusb setup program** (`wnusb-setup-<version>.exe`, GitHub Releases) additionally embeds the **unmodified official release installers** of both projects, downloaded by `scripts/fetch-upstream.ps1 -Role all` in CI at build time. Their SHA-256 values (README, "Pinned versions") are checked and the build aborts on a mismatch. The setup runs them silently as separate installers (`msiexec /i ... /qn /norestart`, `/VERYSILENT /NORESTART`); wnusb is not linked against and does not modify them. The setup installs the license texts, the VirtualBox driver GPL declaration and `SOURCES.txt` (links to the exact source tags) in `licenses\` next to the apps.

| Project | Version | License | How wnusb relates to it |
| --- | --- | --- | --- |
| [dorssel/usbipd-win](https://github.com/dorssel/usbipd-win) | v5.3.0 | GPL-3.0-only | Separate program, run as an external process. Not vendored, linked or modified. Its unmodified MSI is embedded in the setup. |
| Oracle VirtualBox `VBoxUSB`/`VBoxUSBMon` drivers (shipped inside usbipd-win) | 7.2.2 | GPL-3.0 (see usbipd-win `Drivers/README.md`; source offer at <https://download.virtualbox.org/virtualbox/>) | Installed by the usbipd-win MSI (bundled in the setup), not by wnusb. |
| [vadimgrn/usbip-win2](https://github.com/vadimgrn/usbip-win2) | v.0.9.7.7 | BSD-2-Clause | Separate program and signed drivers, run as an external process. Not vendored. Its unmodified installer is embedded in the setup. |
| [Qt 6](https://www.qt.io/) (Core, Gui, Widgets, Network) | 6.4+ (CI: 6.8) | LGPL-3.0 / GPL-3.0 / commercial (Qt's open-source modules) | wnusb's apps link Qt. The installer ships the Qt DLLs collected by `windeployqt`; they are dynamically linked and unmodified, so distributing them requires the LGPL notices and a pointer to the Qt sources (<https://download.qt.io/>). |
| [Inno Setup](https://jrsoftware.org/isinfo.php) | 6.3+ | Inno Setup License (build tool only) | Used to compile `installer/wnusb.iss`; the generated installer contains Inno's small setup stub. Not part of the repository. |

Keeping GPL software as separate programs that wnusb merely invokes, distributed together on one medium without modification, is the "aggregate" arrangement (GPL-3.0 section 5, last paragraph). For the GPL parts in the setup (usbipd-win, VirtualBox USB drivers): they are shipped unmodified, the GPL-3.0 text and the VirtualBox declaration are included, and the exact corresponding source is offered per GPL-3.0 section 6 through the source links below and the written offer in `installer/licenses/SOURCES.txt`.

| Exact source | Link |
| --- | --- |
| usbipd-win v5.3.0 | <https://github.com/dorssel/usbipd-win/tree/v5.3.0> (commit `aa3db8b82c4cb5071fd31bc54211606c70886912`) |
| VirtualBox 7.2.2 (USB drivers inside usbipd-win) | <https://download.virtualbox.org/virtualbox/7.2.2/> |
| usbip-win2 v.0.9.7.7 | <https://github.com/vadimgrn/usbip-win2/tree/v.0.9.7.7> (commit `7c219953101cc5d0ec9a0bcb3eb87259cf72bedd`) |

Do not copy upstream source into this repository, and do not link wnusb against GPL code, without a licensing review.

The setup installs the Qt LGPL-3.0 text (fetched from qtbase v6.8.0 in CI) and the Qt source pointer (`SOURCES.txt`) next to the Qt DLLs. wnusb's own license has not been chosen yet.
