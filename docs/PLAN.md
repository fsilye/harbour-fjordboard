# FjordBoard – utviklingsplan

**FjordBoard** er et arbeidsnavn. Det er en Sailfish OS-klient for kanban-appen
[Deck](https://github.com/nextcloud/deck) på Nextcloud-servere: tavler, lister
og kort, med frister, etiketter, personer, vedlegg og kommentarer.

Planen bygger på Deck-API-et slik det er dokumentert i `docs/API.md` og
`docs/API-Nextcloud.md` (desember 2026), og på mockupene `board-1.png` (A–D)
og `board-2.png` (E–H) i denne mappen.

Jeg fant ingen Sailfish-app som virker fullt med Deck i dag. Tasks-appen
(harbour-tasks) viste Deck-kort gjennom CalDAV, men kunne ikke endre dem.

---

## 1. Lisens og navn

### Hva lisensene sier

| Kode | Lisens | Betydning for FjordBoard |
|---|---|---|
| Deck (serverappen: PHP og Vue) | AGPL-3.0-or-later | Vi bruker **ikke** koden. En klient som bare snakker med serveren gjennom det dokumenterte REST-API-et, er ikke et avledet verk. Da gjelder ikke AGPL for appen |
| Decks dokumentasjon (`docs/API.md`) | AGPL-3.0-or-later | Vi leser den for å vite hvordan API-et virker, men kopierer ikke teksten inn i appen eller i dokumentasjonen vår |
| Decks ikoner og logo | AGPL og Nextclouds varemerke | Brukes ikke. FjordBoard får eget ikon |
| Deck Android (stefan-niedermann/nextcloud-deck) | GPL-3.0 | Kan brukes som eksempel på hvordan en klient synkroniserer. Hvis vi lar oss inspirere tett av logikken, må FjordBoard være GPL-3.0, og det står i NOTICE. Koden er Java, så den kan uansett ikke kopieres direkte |
| Nextclouds egne API-er (Login Flow v2, OCS, WebDAV, kommentarer, aktivitet, varsler) | Åpne protokoller | Fritt å bruke |

### Anbefaling

- **Lisens for FjordBoard: GPL-3.0-or-later.** Det er samme lisens som
  PixelFish og Hockey Live. Den passer med Deck Android hvis vi vil bruke idéer
  derfra. MIT eller Apache-2.0 er også mulig så lenge vi holder oss strengt til
  API-et.
- **Ikke kopier noe** fra Decks Vue-kode, CSS, tekster eller ikoner. Da blir
  appen AGPL-3.0, og hele appen må publiseres med AGPL.
- Tredjepartskode vi tar med, får lisensen sin i NOTICE (for eksempel en
  Markdown-leser med MIT-lisens).

### Navn og varemerke

- Nextclouds varemerkeregler sier at «Nextcloud» ikke skal stå i navnet på en
  app, enten den er kommersiell eller ikke. Appbutikken deres har samme regel.
- «Deck» er Nextclouds navn på appen. Vi bruker det heller ikke i navnet, for å
  unngå forveksling.
- I beskrivelsen kan det stå: «En klient for Deck-appen på Nextcloud-servere.
  Ikke laget av eller tilknyttet Nextcloud GmbH.» Det er samme løsning som for
  RefSail.
- Hvis vi er i tvil om beskrivelsen, spør vi Nextcloud før appen publiseres.

---

## 2. Rammer

| | Valg | Hvorfor |
|---|---|---|
| Teknikk | QML og Silica, kjernen i C++ (nett, lokal database, synkronisering) | Ingen WebView. Appen blir rask og ser ut som en vanlig Sailfish-app |
| Plattform | Sailfish OS 5.0 og nyere | Ren Qt, så eldre versjoner fungerer også. Testes på Jolla Phone 2026 |
| Arkitektur | aarch64 og armv7hl | Ingen tunge avhengigheter. i486 bare til emulatoren |
| Bygging | Offentlig GitHub-repo, Actions bygger RPM. Du pusher selv | Samme som FjordOffice og PixelFish |
| Versjoner | Trinn N = 0.N. Rettinger = 0.N.1 | Samme som de andre prosjektene |
| Distribusjon | Chum først. Harbour kan være mulig, siden appen er ren Qt | Se trinn 1.0 |
| Test-server | Nextcloud med Deck i Docker, både lokalt og i Actions | Integrasjonstester mot en ekte server ved hver push |

---

## 3. Arkitektur

```
┌──────────────────────────── FjordBoard ────────────────────────────┐
│  QML / Silica                                                      │
│   Tavler (A) · Tavle (B, C) · Kort (E) · Nytt kort (F)             │
│   Kommende (G) · Cover (H) · Innstillinger                         │
│        │ modeller (QAbstractListModel)                              │
│        ▼                                                           │
│  C++-kjerne                                                        │
│   DeckClient      REST /index.php/apps/deck/api/v1.0  (+ OCS)      │
│   SyncEngine      ETag / If-None-Match, If-Modified-Since, kø      │
│   Store           SQLite: tavler, lister, kort, etiketter, …       │
│   Accounts        Login Flow v2, app-passord i Sailfish Secrets     │
│   Notifier        Nextcloud-varsler, påminnelser om frister         │
└────────────────────────────────────────────────────────────────────┘
                         │ HTTPS
                         ▼
          Nextcloud med Deck (kapabiliteter: deck.version,
          deck.canCreateBoards)
```

### Synkronisering

- **Først lokalt.** Alt vises fra den lokale databasen med en gang. Etterpå
  henter appen nytt fra serveren.
- **Bare det som er endret.** Deck sender ETag på tavler, lister, kort og
  vedlegg. Endres et kort, endres også ETag-en til listen og tavlen. Appen
  spør med `If-None-Match` og får `304` når ingenting er nytt.
  `If-Modified-Since` på tavle- og listeoversiktene gir bare det som er endret.
- **Endringer uten nett** legges i en kø og sendes når nettet er tilbake.
- **Konflikt:** hvis serveren har en nyere versjon, henter appen den, viser
  begge og lar deg velge.
- **Sesjoner:** `PUT /session/create`, `/sync` og `/close` (OCS) forteller
  serveren at tavlen er åpen. Da kan endringer fra andre hentes oftere mens du
  ser på den.

### API-et vi bruker

| Område | Endepunkter |
|---|---|
| Tavler | `GET/POST /boards`, `GET/PUT/DELETE /boards/{id}`, `undo_delete`, `clone`, ACL (`/acl`) |
| Lister (stacks) | `GET /boards/{id}/stacks` (med kortene), `archived`, `POST/PUT/DELETE` |
| Kort | `GET/POST/PUT/DELETE`, `archive`/`unarchive`, `reorder` (rekkefølge og annen liste), `assignLabel`/`removeLabel`, `assignUser`/`unassignUser`, `done` (API 1.2) |
| Etiketter | `GET/POST/PUT/DELETE /boards/{id}/labels` |
| Vedlegg | liste, hente, laste opp (`multipart/form-data`), endre, slette, gjenopprette |
| Kommentarer | Deck sitt `/cards/{id}/comments`, og Nextclouds WebDAV-kommentarer |
| Deling | `files_sharing/api/v1/sharees` (brukere, grupper, Circles) |
| Aktivitet | Activity-appens API med filteret `deck` |
| Varsler | Notifications-appens OCS-API (tildelt deg, nevnt, frist) |
| Innstillinger | `GET/POST /config` |
| Kapabiliteter | `deck.version`, `deck.canCreateBoards` |

Alle kall krever `OCS-APIRequest: true`. `done` finnes bare fra API 1.2, så
appen sjekker `deck.version` og skjuler «Marker som ferdig» på eldre servere.

### Markdown

Kortbeskrivelser er Markdown, med sjekklister (`- [ ]`). Sailfish har Qt 5.6,
som ikke kan vise Markdown selv. FjordBoard får derfor en liten Markdown-leser
som lager Qt StyledText: overskrifter, fet, kursiv, lenker, lister og
sjekklister som kan krysses av. Enten skriver vi den selv, eller vi tar inn et
lite bibliotek med MIT-lisens, med lisensen i NOTICE.

---

## 4. Trinn

Et **stoppunkt** betyr at vi måler på telefonen før vi går videre.

### Del A – Lese (0.1–0.6)

| Trinn | Innhold | Mockup | Ferdig når |
|---|---|---|---|
| **0.1** | Repo, QML-skall, Actions som bygger RPM, LICENSE (GPL-3.0), NOTICE, Om-side med «ikke tilknyttet Nextcloud» | | RPM-en installeres med ett trykk og starter |
| **0.2** | Innlogging med Login Flow v2: nettleseren åpnes, appen venter, app-passordet lagres i Sailfish Secrets. Sjekk av kapabiliteter. Utlogging | | Innlogging mot din server og test-serveren. Server uten Deck gir en tydelig melding |
| **0.3** | Tavleoversikten: farge, antall kort, hvem tavlen er delt med, arkiverte tavler | A | Tavlene vises med det samme fra den lokale databasen |
| **0.4** | Én tavle: én liste om gangen, sveip til neste. Kort med etiketter, frist (rød når den er passert), personer, vedlegg og kommentarer. Liggende: tre lister side om side | B, C | **Stoppunkt 1:** en tavle med 300 kort ruller uten hakk |
| **0.5** | Kortsiden: Markdown, etiketter, frist, tildelt, vedlegg, kommentarer | E | Sjekklister i beskrivelsen vises riktig |
| **0.6** | Lokal database og synkronisering (ETag, `If-Modified-Since`). Dra ned for å oppdatere. Viser når du er uten nett | | **Stoppunkt 2:** åpne appen uten nett, så med nett. Bare endringer hentes (sjekket i logg) |

### Del B – Endre (0.7–0.11)

| Trinn | Innhold | Mockup |
|---|---|---|
| **0.7** | Nytt kort og rediger kort: tittel, beskrivelse, liste, frist (DatePicker og TimePicker), etiketter, personer. Marker som ferdig. Arkiver. Slett med RemorseItem. Kø for endringer uten nett | F |
| **0.8** | Flytt kort: hold inne for meny (til annen liste eller tavle), endre rekkefølge, dra mellom lister når telefonen ligger | D, C |
| **0.9** | Lister og tavler: lag, gi nytt navn, sorter, slett og angre. Ny tavle med farge. Arkiver og klon tavler | A, B |
| **0.10** | Etiketter (lag og endre farge) og deling av tavler med brukere, grupper og Circles, med rettighetene lese, endre, dele og administrere | |
| **0.11** | Skrive kommentarer, med @-nevning. Vedlegg: laste opp fra Galleri, Dokumenter eller kamera, og laste ned og åpne | E |

### Del C – Sailfish-funksjoner (0.12–0.15)

| Trinn | Innhold | Mockup |
|---|---|---|
| **0.12** | Kommende: kort med frist fra alle tavler, delt i Forfalt, I dag, I morgen og Denne uka. Cover med kort som snart forfaller, og + for nytt kort | G, H |
| **0.13** | Varsler: Nextcloud-varsler (tildelt deg, nevnt) hentes jevnlig og vises som Sailfish-varsler. Påminnelse før frist med Sailfish sin alarmtjeneste, så den kommer også når appen er lukket | |
| **0.14** | Søk og filtre: i en tavle og på tvers etter tittel, etikett, person og frist. Aktivitet for tavle og kort | |
| **0.15** | Del til FjordBoard: tekst, lenker og bilder fra andre apper blir et nytt kort (Sailfish-deling) | |

### Del D – Ferdigstilling (0.16–1.0)

| Trinn | Innhold |
|---|---|
| **0.16** | Oversettelser: nb, en, fi, sv, de (QML `.ts`) |
| **0.17** | Robusthet: konflikter, flere kontoer, store tavler, minne og batteri (hvor ofte appen synkroniserer). Integrasjonstester mot Nextcloud i Docker i Actions |
| **0.18** | Nettbrett: alle listene i bredden, kortsiden ved siden av tavlen. eInk-vennlig tema (svart-hvitt, ingen animasjoner) til Jollas nettbrett |
| **1.0** | Utgivelse på Chum. Sjekke om Harbour er mulig: det krever at Sailfish Secrets byttes ut med noe Harbour tillater |

---

## 5. Sailjail-tillatelser

| Tillatelse | Til |
|---|---|
| `Internet` | Nextcloud |
| `Secrets` | App-passordet |
| `Pictures`, `Documents`, `Downloads` | Vedlegg inn og ut |
| `Camera` | Ta bilde som vedlegg (0.11) |
| (sjekkes i 0.13) | Varsler og påminnelser: hvilken Sailjail-tillatelse alarmtjenesten (`timed`) krever, må prøves |

---

## 6. Testing

- **Lokalt og i Actions:** Docker-tjeneste med `nextcloud`-imaget,
  `occ app:install deck` og testbrukere. C++-kjernen testes med Qt Test mot
  denne serveren: lag tavle, lister og kort, flytt, synkroniser, konflikt.
- **Flere versjoner:** test mot Deck på den nyeste og den forrige
  Nextcloud-versjonen, fordi `done` og vedlegg (API 1.0 eller 1.1) er
  forskjellige.
- **Telefonen:** RPM-en fra Actions installeres med ett trykk. Resultatene fra
  stoppunktene skrives i `docs/MEASUREMENTS.md`.

---

## 7. Risiko

| Risiko | Sannsynlighet | Følge | Tiltak |
|---|---|---|---|
| API-et endres (1.2 er «unreleased») | Middels | Funksjoner slutter å virke | Sjekke `deck.version`. Teste mot flere versjoner i Actions |
| Ingen push på Sailfish | Sikker | Endringer fra andre kommer litt senere | Hente jevnlig mens appen er åpen, oftere med sesjon på åpen tavle. Coveret oppdateres |
| Dra og slipp finnes ikke ferdig i Silica | Middels | Flytting blir tungvint | Meny for flytting først (0.8), dra og slipp i liggende som tillegg |
| Markdown med Qt 5.6 | Lav | Beskrivelser ser feil ut | Egen liten leser. Mest brukte Markdown først |
| Varemerke | Lav | Må bytte navn | Ikke «Nextcloud» eller «Deck» i navnet. Spør Nextcloud hvis vi er i tvil |
| Store tavler | Middels | Treg app | Lokal database. Bare endringer hentes. Modeller i C++ |

---

## 8. Åpne valg

1. **Navn:** FjordBoard, eller noe annet.
2. **Lisens:** GPL-3.0-or-later (anbefalt), eller MIT/Apache-2.0 hvis vi bare
   holder oss til API-et.
3. **Innlogging:** egen Login Flow v2 (anbefalt), eller også Nextcloud-kontoen
   som allerede finnes i Sailfish sine kontoinnstillinger (bare i Chum).
4. **Tavlevisning på telefon:** én liste om gangen med sveip (B, anbefalt),
   eller alle lister under hverandre.
5. **Minste Sailfish-versjon:** 5.0, eller bare 5.3 som RefSail.
