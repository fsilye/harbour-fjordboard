# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: GPL-3.0-or-later

Name:       harbour-fjordboard

Summary:    Kanban boards from the Deck app on your Nextcloud server
Version:    0.6
Release:    1
License:    GPL-3.0-or-later
URL:        https://github.com/fsilye/harbour-fjordboard
Source0:    %{name}-%{version}.tar.bz2
Requires:   sailfishsilica-qt5
# The daemon and the encrypted storage that keep the app password
Requires:   sailfishsecretsdaemon-secretsplugins-default
# The local database
Requires:   qt5-plugin-sqldriver-sqlite
BuildRequires:  pkgconfig(sailfishapp)
BuildRequires:  pkgconfig(Qt5Core)
BuildRequires:  pkgconfig(Qt5DBus)
BuildRequires:  pkgconfig(Qt5Gui)
BuildRequires:  pkgconfig(Qt5Network)
BuildRequires:  pkgconfig(Qt5Qml)
BuildRequires:  pkgconfig(Qt5Quick)
BuildRequires:  pkgconfig(Qt5Sql)
BuildRequires:  pkgconfig(sailfishsecrets)
BuildRequires:  qt5-qttools-linguist
BuildRequires:  desktop-file-utils
BuildRequires:  cmake

%description
FjordBoard is a client for the Deck app on Nextcloud servers: boards, lists
and cards with due dates, labels, people, attachments and comments.

This early version logs in to your server and shows your boards and their
cards: one list at a time, or three side by side when the phone is turned.
Open a card to read its description, attachments and comments. Everything
is kept on the phone and only changes are fetched. Changing cards comes in
a later version.

FjordBoard is not made by or affiliated with Nextcloud GmbH.

%prep
%setup -q -n %{name}-%{version}

%build
%cmake -DAPP_VERSION=%{version}
%make_build

%install
%make_install

desktop-file-install --delete-original \
    --dir %{buildroot}%{_datadir}/applications \
    %{buildroot}%{_datadir}/applications/*.desktop

%files
%defattr(-,root,root,-)
%{_bindir}/%{name}
%{_datadir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png
