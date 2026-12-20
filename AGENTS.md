# Rules for this project

## Facts

- **What:** FjordBoard (`harbour-fjordboard`), a native Sailfish OS client for the Deck app on Nextcloud servers. Plan: `docs/PLAN.md` (Norwegian), mockups in `docs/mockups/`.
- **Licence:** GPL-3.0-or-later. Every source file starts with the copyright line and the SPDX line. Keep `NOTICE` and the About page complete; every third-party library goes into `NOTICE` with its licence.
- **Clean of AGPL:** talk to the server only through Deck's documented REST API (`docs/API.md` and `docs/API-Nextcloud.md` in nextcloud/deck) and Nextcloud's own APIs. Never copy code, CSS, texts, icons or other artwork from Deck (AGPL-3.0) or Nextcloud. Ideas from Deck Android (GPL-3.0) are fine; code taken from it is credited in `NOTICE`.
- **Names:** never "Nextcloud" or "Deck" in the app's name, icon or package. Use them only to say what the app works with, with the line "not made by or affiliated with Nextcloud GmbH".
- **Look:** as native as possible: Silica components and patterns, the system's icons. No background of our own: the user's Ambience shows.
- **Icon:** proposal A in `docs/design/icon-proposals.png` (a board with three lists of cards), chosen by the user; drawn by `tools/render-icon.py`.
- **Toolchain:** Qt 5.6, C++17, Silica, CMake. No `QStringView`, `QRandomGenerator` or `QOverload`. Qt 5.6 can't show Markdown: `qml/js/markdown.js` turns descriptions into blocks (ES5 only). No `Text.topPadding`/`bottomPadding`, no `FontMetrics` with `import QtQuick 2.0`.
- **Check the QML:** the SDK has no qmllint. `tools/check-qml.sh <empty dir>` compiles every QML file against Qt 5.6, Silica and the app's types; keep `tools/qmlcheck.cpp` in step with `src/main.cpp`.
- **Tests:** `tools/run-tests.sh <empty dir>` runs `tests/` (the local database) with Qt 5.6 and SQLite in the SDK's i486 target.
- **Sync:** `SyncEngine` keeps the SQLite `Store` up to date with ETag/If-None-Match (304 when nothing changed); models read only from `Store`. Requests are logged in category `fjordboard.sync`.
- **Platform:** Sailfish OS 5.0 or newer (`versions.env`), aarch64 and armv7hl.
- **Versions:** plan stage N is version 0.N, fixes are 0.N.1, 0.N.2. Each updates `Version:` in `rpm/harbour-fjordboard.spec` and adds an entry at the top of `rpm/harbour-fjordboard.changes`.
- **Texts:** English with `qsTr()` and a `//:` comment for translators; Norwegian Bokmål now, Finnish, Swedish and German later (stage 16). Files in `translations/`, and a `Comment[xx]` line for each language in the `.desktop` file.
- **Sailjail:** ask only for permissions that are used. The app writes only to its own folders (`io.github.fsilye/harbour-fjordboard`), and attachments the user opens to Downloads.
- **Git:** commit locally; the user pushes (GitHub Desktop). GitHub Actions builds the RPMs.

## Layout

| Path | Contents |
|---|---|
| `src/` | The app's C++ |
| `qml/` | `pages/`, `cover/` |
| `icons/` | `harbour-fjordboard.svg` and the PNGs drawn from it by `tools/render-icon.py` |
| `docs/` | Plan and mockups |
