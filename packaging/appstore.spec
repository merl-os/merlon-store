# Built with scripts/dev.sh rpm and checked with scripts/rpmtest.sh

Name:           appstore
Version:        0.1.0
Release:        1%{?dist}
Summary:        Application store for Plasma

License:        GPL-3.0-or-later
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  cmake >= 3.22
BuildRequires:  desktop-file-utils
BuildRequires:  extra-cmake-modules
BuildRequires:  gcc-c++
BuildRequires:  gettext
BuildRequires:  ninja-build
BuildRequires:  python3
BuildRequires:  cmake(KF6Archive)
BuildRequires:  cmake(KF6ColorScheme)
BuildRequires:  cmake(KF6Config)
BuildRequires:  cmake(KF6CoreAddons)
BuildRequires:  cmake(KF6Crash)
BuildRequires:  cmake(KF6DBusAddons)
BuildRequires:  cmake(KF6I18n)
BuildRequires:  cmake(KF6IconThemes)
BuildRequires:  cmake(KF6Kirigami)
BuildRequires:  cmake(KF6WindowSystem)
BuildRequires:  cmake(Qt6Core)
BuildRequires:  cmake(Qt6DBus)
BuildRequires:  cmake(Qt6Quick)
BuildRequires:  pkgconfig(flatpak)
# For the tests.
BuildRequires:  breeze-icon-theme
BuildRequires:  flatpak
BuildRequires:  gnupg2
BuildRequires:  kf6-qqc2-desktop-style

Requires:       flatpak
Requires:       hicolor-icon-theme
Requires:       kf6-kirigami
Requires:       kf6-qqc2-desktop-style
# Many pictures of the catalogues are WebP.
Requires:       qt6-qtimageformats%{?_isa}
Requires:       qt6-qtsvg%{?_isa}
# Names and icons of the packages of the system that are applications.
Recommends:     appstream-data
Recommends:     plasmacenter

%description
Application store for KDE Plasma: the Flatpak applications of Flathub and
FlatPark, with their pictures, ratings and permissions, and what is installed
and can be updated. Where the system is an image, such as in Fedora Kinoite, it
also adds RPM packages to it, in a part of its own.

%prep
%autosetup

%build
%cmake -G Ninja
%cmake_build

%install
%cmake_install
%find_lang %{name}

%check
desktop-file-validate %{buildroot}%{_datadir}/applications/%{name}.desktop
%ctest

%files -f %{name}.lang
%{_bindir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/%{name}
%{_datadir}/icons/hicolor/scalable/apps/%{name}.svg
%dir %{_datadir}/systemd/user/graphical-session.target.wants
%{_datadir}/systemd/user/graphical-session.target.wants/%{name}-updates.timer
%{_datadir}/systemd/user/%{name}-updates.service
%{_datadir}/systemd/user/%{name}-updates.timer
%dir %{_datadir}/licenses/%{name}
%license %{_datadir}/licenses/%{name}/LICENSE

%changelog
* Mon Dec 28 2026 PlasmaCenter - 0.1.0-1
- First package
