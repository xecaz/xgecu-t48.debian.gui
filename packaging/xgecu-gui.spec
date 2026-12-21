# SPDX-License-Identifier: GPL-3.0-or-later
#
# Native Fedora/RHEL RPM spec — the RPM counterpart of the debian/ tree.
#
# Build (from the repository root, submodule initialised):
#   make -C third_party/minipro clean        # drop local minipro build artifacts
#   tar --exclude=build --exclude=.git --exclude=.venv \
#       --transform 's,^\.,xgecu-gui-%{version},' \
#       -czf ~/rpmbuild/SOURCES/xgecu-gui-%{version}.tar.gz -C . .
#   rpmbuild -bb packaging/xgecu-gui.spec
#
# The chip catalog (data/chips_merged.json) is committed, so no Python venv
# is needed at build time.

Name:           xgecu-gui
Version:        0.6.0
Release:        2%{?dist}
Summary:        Qt6 GUI for XGecu T48/T56/TL866II+ universal programmers

License:        GPL-3.0-or-later
URL:            https://github.com/xecaz/xgecu-t48.debian.gui
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  cmake
BuildRequires:  gcc-c++
BuildRequires:  make
BuildRequires:  ninja-build
BuildRequires:  pkgconfig
BuildRequires:  pkgconfig(libusb-1.0)
BuildRequires:  qt6-qtbase-devel
BuildRequires:  zlib-devel

# The udev rules shipped by this package need udev to be picked up.
Requires:       udev
# Icon installed under the hicolor theme directory.
Requires:       hicolor-icon-theme
# Qt6 / libusb / zlib come from RPM's automatic shared-library dependency
# generator (libQt6Widgets.so.6, libusb-1.0.so.0, libz.so.1, ...).

%description
A Qt6 desktop GUI for the XGecu T48 / T56 / TL866II+ universal device
programmers, built on top of the open-source minipro library.

Features include programmer auto-detection, a searchable database of
~37 000 chips merged from minipro's XML and the Windows Xgpro list, a
programmer-aware ZIF socket placement preview, separate Code and Data
(EEPROM) tabs with an editable hex view (fill, copy/move range, find,
undo, dirty highlighting), Intel HEX / Motorola S-record I/O, auto
serial numbers, mass-production mode, and the full minipro programming
pipeline: read, verify, blank check, chip ID, erase, write with
auto-verify, plus a mask-aware fuse/config-bit editor.

%prep
%autosetup -n %{name}-%{version}

%build
%cmake -DCMAKE_BUILD_TYPE=Release
%cmake_build

%check
ctest --test-dir redhat-linux-build --output-on-failure

%install
%cmake_install

%files
%license LICENSE
%doc README.md docs/USAGE.md
%{_bindir}/xgecu-gui
%{_datadir}/xgecu-gui/infoic.xml
%{_datadir}/xgecu-gui/logicic.xml
%{_datadir}/applications/xgecu-gui.desktop
%{_datadir}/icons/hicolor/scalable/apps/xgecu-gui.svg
# minipro udev rules: uaccess ACL for the a466:0a53 programmer (no root).
%{_udevrulesdir}/60-minipro.rules
%{_udevrulesdir}/61-minipro-uaccess.rules

%changelog
* Mon Dec 21 2026 Xecaz <xecaz@xecaz.com> - 0.6.0-2
- Add programmer firmware update (Device -> "Firmware update..."), flashed
  via a child process (minipro leaks a claimed USB handle after flashing)
- Fix minipro version generation so release tarballs build cleanly
* Mon Dec 21 2026 Xecaz <xecaz@xecaz.com> - 0.6.0-1
- Initial Fedora package, built from the v0.6.0 sources
- Ships minipro udev rules (60-minipro.rules, 61-minipro-uaccess.rules)
- Declares build/runtime dependencies (Qt6, libusb-1.0, zlib, udev)
