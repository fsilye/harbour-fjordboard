# FjordBoard

FjordBoard is a client for the [Deck](https://github.com/nextcloud/deck) app on
Nextcloud servers, for Sailfish OS: boards, lists and cards with due dates,
labels, people, attachments and comments. It is a native Silica app that talks
to the server through Deck's documented REST API.

**Early work.** Version 0.6 logs in with the server's login page in the browser
and shows your boards, their cards and each card's details, also offline
(only changes are fetched); nothing can be
changed yet. The plan
(in Norwegian) is in [docs/PLAN.md](docs/PLAN.md), and the mockups are in
[docs/mockups](docs/mockups).

FjordBoard is not made by or affiliated with Nextcloud GmbH. Nextcloud is a
trademark of Nextcloud GmbH.

## Requirements

Sailfish OS 5.0 or newer, and a Nextcloud server with the Deck app.

## Building

GitHub Actions builds the RPMs (aarch64 and armv7hl) on every push to `master`;
they are in the run's artifacts. Pushing a tag `vX.Y` also publishes them as a
release. The tag must match `Version` in `rpm/harbour-fjordboard.spec`.

Locally, with the Sailfish SDK:

```
mb2 -t SailfishOS-5.0.0.43-aarch64 build
```

## Licence

GPL-3.0-or-later. See [LICENSE](LICENSE) and [NOTICE](NOTICE).
