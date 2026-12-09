# Random QSO — CW Generator listening in on a band

Branch `random-qso` (off master `c43ad36`, 2026-12-08). A new CW Generator entry,
**Random QSO**, that generates QSOs between random stations the way you would hear them
on a band.

## Willi's decisions (2026-12-08)

| Question | Decision |
|---|---|
| How is the type chosen? | **Submenu, like the QSO Bot**: CW Generator → Random QSO → SOTA/POTA / Standard / Contest (the bot's order). No new preference, no NVS. |
| What ends a run? | **Max # of Words stays a word count, but a run never stops mid-QSO**: the "+" and the pause come after the QSO in which the limit was reached. (Counting QSOs instead would have needed a new preference: step 5 is too coarse, "even 5 complete QSOs can be too long".) |
| Which station gets which tone? | **The occupier at the user's Pitch, its partner one Pitch step up or down**, chosen at random per QSO (the other way at either end of the 15-note table). As on the air: you tune to the station holding the frequency; the one calling it is slightly off. |
| Key ext TX? | **Allowed, as in every generator mode**, with a caution in the manual that applies to all generator modes (done: a note at the end of the CW Generator section, the Key ext TX table row, the Config Tool help text). |

Original brief: QSO type and length vary; one station occupies a frequency for a while, so
one partner stays the same over a series of QSOs; the occupier signals in its last exchange
that it leaves ("73 OE1WKL qsy ee").

## Band model

- **Occupier**: holds the frequency for a run of QSOs — Standard 1–4, SOTA/POTA 3–8,
  Contest 5–15. A new occupier often starts with `qrl?` (always in Standard and SOTA/POTA,
  half the time in Contest) and then calls CQ; sometimes the first CQ goes unanswered and
  is repeated.
- **Caller**: a new station each QSO. In Contest and SOTA/POTA the next caller is often
  there straight away (no CQ in between), as in a pile-up.
- **Leaving**: the occupier's last QSO ends with `qsy` or `qrt` in its final over
  (`73 dl2xyz qsy e e`, `tu 73 qrt e e`, contest `tu qrt`, SOTA `tu 73 tnx all qrt e e`) —
  never with `qrz?`.
  Then a 3–6 s silence and someone else takes the frequency.
- **Content**: calls from `getRandomCall()` (Length Calls, Calls Region and Call Prefixes
  apply); name, QTH, weather, SOTA/POTA reference, state and CQ zone fit the call's country and
  call-area region (`qso_content.cpp`'s `placeOf()`, see *Country coherence* below); rig, antenna
  and age from the QSO Bot's pools. Contest exchange: CQ zone of
  the sending station's prefix (CQ WW) or a serial number (WPX/Sprint; the occupier's
  counts up), per the QSO Bot's **Contest Type** preference, read when a station starts
  its run. Half the overs cut a serial's leading zeros (`5nn tt7`).
- **Suffixes**: `getRandomCall()` makes every 8th call /p or /m. Occupiers lose it (an
  activator gets /p explicitly: always for SOTA, 30 % for POTA); callers keep it half the time.
- **Pauses** (on top of the generator's normal word space): turnaround 0.6–1.5 s
  (Standard), 0.3–0.9 s (SOTA/POTA), 0.15–0.5 s (Contest); after `qrl?` 1.5–3 s; an
  unanswered CQ 2.5–4 s; between QSOs of one occupier 1.5–3 s / 0.5–1.5 s / 0.15–0.6 s.

## CW procedure — reviewed by Willi (2026-12-08)

The templates are tables in `MorseQsoGen.cpp` (`overStandard`, `overContest`, `overSotaPota`), written
relative to the sending station (`%mc` my call, `%yn` your name, …), so one template serves both sides.
`make sample` in `Software/tests/random_qso` prints transcripts. Willi reviewed every template with sample
transcripts in a review document (claude.ai, "Random QSO — CW procedure review") and answered 14 questions:

| Point | Decision |
|---|---|
| Answering a CQ | usually `k` (4 in 5), rarely `<ar> k` (1 in 5) — never `<ar>` alone |
| `<sk>` in the farewell | after the calls: `73 es gl = <cal> de <occ> <sk>` (unchanged) |
| Closing `e e` | the occupier closes with `e e`; in 50 % of QSOs the caller answers it with `e e` (Standard and SOTA/POTA; Contest has no `e e`) |
| Leaving notice | only in the occupier's last transmission (unchanged) |
| `k` / `<kn>` inside a QSO | `<kn>` 2 in 4 |
| Greeting, `age`, `bk` as letters | unchanged |
| SOTA/POTA reference format | unchanged — "we might need to amend this later" (the *frequency* of references was amended the same day, below) |
| S2S / P2P | the activator acknowledges (`r s2s`, `fb p2p`, …) in 50 % |
| QTH/reference matched only by continent | OK for now — estimate requested; then (2026-12-09) built by country, see *Country coherence* |
| Zone as plain number, cut zeros only as `t`; contest forms; run lengths and silences | unchanged |

### SOTA/POTA rework (Willi's guidelines, 2026-12-08)

After the first bench listen Willi found too few references and supplied a SOTA/POTA template with
variations. `overSotaPota()` now follows it:

| Over | What it sends |
|---|---|
| CQ | SOTA `cq sota de <act>/p on <summit> k` — the summit in 80 % of a run's first CQs and 40 % of later ones; POTA `cq cq pota de <act> <act> k`, the park in 30 % / 20 % ("spots usually list it") |
| Hunter calls | `<act> de <call> <call> k`, or in a pileup just `<call> <call>`; a hunter who is out too: `de <call> s2s <ref> <ref> k` (the reference always) |
| Repeat requests | activator `<partial>?` (`dl2?`), `agn?` or `?` — 20 % of QSOs in a busy run, 8 % otherwise — and the hunter repeats; hunter `rst?` / `rpt rst?` (8 %; since 2026-12-09 5/10/15 % by its own report, and `ref?` instead when the activator's report named no summit/park — see *Repeat requests*), the activator repeats **the same** report |
| Activator's report | `<call> tu ur 5nn 5nn bk`, in 55 % with a location: SOTA its summit (`ref oe/st-002`), POTA its park or its state/QTH (`ur 5nn mo bk`) |
| Hunter's report | `tu ur 5nn 5nn <state/QTH> bk`, sometimes `73`, rarely `op <name>`; an S2S/P2P hunter repeats its reference half the time |
| Activator closes | `tu 73 de <act> e e`; in a busy run 70 % `tu qrz?` (then the next hunter calls at once, no CQ) |
| Hunter's wave | `73 e e` (or `e e`), half of the QSOs that close with `e e` |

- **Busy runs**: half the activators get a pileup: no greetings, hunters send only their call, `tu qrz?`.
- **Reports**: one per station per QSO (so a repeat matches). 599 goes as `5nn` 90 %, other 9s are cut
  (`55n`) half the time; reports mostly twice against QSB. E/A/T cuts of 5/1/0 left out ("5NN is the
  clearest standard").
- **States**: US and Canadian calls give their state/province from the call area (`regionOf()`, ~120
  bytes): W0 co ia ks mn mo ne nd sd, W1 New England, … VE3 on, VE7 bc. KL → ak, KH6/7 → hi, other
  KH/KP none. **Delaware is left out**: its `de` reads as the procedural word (`ur 5nn de de bk`). Other
  abbreviations that are also CW words (`ga`, `ok`, `hi`, `me`, `or`, `in`) stay — that is what the band
  sends. Everyone else gives the city QTH. (Since 2026-12-09 the states come from `regions.txt`,
  see *Country coherence*; `regionOf()` is gone.)

## Repeat requests (Willi, 2026-12-09)

Willi: "we currently have no situation in the QSOs where one station requests a repeat, maybe because of qrm,
qrn or qsb … include some of these randomly, and have the other station react accordingly." (Contest and
SOTA/POTA already had the half-copied call and `rst?`; Standard had nothing.) Wording and rates are my
proposal, **awaiting Willi's listen**:

- **Who asks**: the station that gives the weaker report — it is the one copying badly. Weight 1 / 2 / 3 for a
  report with S 8–9 / S 6–7 / S ≤ 5 or R < 5 (`copyWeight()`); the rates below are for weight 1 and scale with it.
  The reason (`%Q`) is one per station and QSO: `qsb`, `qrm`, `qrn`, and with weight ≥ 2 also `hvy qsb/qrm/qrn`.
- **Standard** (about 27 % of QSOs have at least one):
  - the occupier half copied the answer to its CQ (4 %): `dl2? dl2? de <occ> k`, `dl2? de <occ> k`,
    `qrz? de <occ> k`, `dl2? pse rpt ur call k` → `<occ> de <call> <call> <call> k`;
  - the caller lost the whole report (2.5 %): `sri qsb pse agn <occ> de <call> k`, `pse agn …`,
    `<occ> de <call> sri qrm pse rpt k`, `sri qrn pse agn k` → the occupier sends the essentials again,
    each two or three times: `<call> de <occ> = ok ok = ur rst 579 579 = name hans hans = qth graz graz = hw cpy? … k`;
    the occupier lost the caller's whole report (1.5 %): the same, the other way round;
  - the caller lost one item (5 %: name 2/5, QTH 2/5, report 1/5) and asks inside its own report, after its
    thanks or before its `hw?`: `sri qsb pse rpt ur name =`, `pse rpt ur qth =`, `sri qrn missed ur rprt pse rpt =`,
    `ur name? =`, `rst? =`; the occupier repeats it at the start of its next over (info or farewell):
    `name hans hans =`, `qth is graz graz =`, `ok ur rst 559 559 559 =`. A station that lost the name does not use
    it in its thanks (`r gm om es tnx fer rprt`), one that lost the report does not thank for it;
  - the occupier lost one item of the caller's report (4 % of the QSOs with an info round) and asks in its info
    over (`r fb om = sri qrn pse rpt ur name =`); the caller repeats it in its info over. Without an info round it
    does not ask — asking in the farewell, right before `<sk>`, would be odd.
- **Contest** (6 % each way, plus the existing 15 % half-copied calls — about 25 % of QSOs): after the run
  station's exchange the caller sends `nr?` / `agn?` / `?`, the run station `197 197` / `5nn 197 197` (the
  number in full, never cut); or after the caller's exchange the run station asks and the caller repeats.
  For CQ WW `agn?` is the more frequent form, `nr?` the less — **to check with Willi**.
- **SOTA/POTA**: `rst?` now 5 / 10 / 15 % by the hunter's report (was a flat 8 %); when the activator's report
  named no summit or park, half of those ask `ref?` / `pse ref?` instead, and the activator answers
  `ref oe/st-002 oe/st-002 bk` (or without `ref`, or three times).
- Implementation: steps `S_CALLQ`, `S_CALL_RPT`, `S_AGNQ_*`, `S_RPT_*`, `C_NRQ_*`, `C_NR_*`; items asked inside an
  over are `gCalMiss`/`gOccMiss`, owed answers `gOwedOcc`/`gOwedCal` (`answerOwed()`). `MAX_STEPS` 16 → 24,
  `gOver` 200 → 256 bytes (a report over with a request reaches ~200).

## Implementation

| Piece | Where |
|---|---|
| Engine: band state, QSO steps, over templates, pauses | `MorseQsoGen.cpp/.h` (no CW timing, no display) |
| Content pools, now one flash copy for bot + generator | `qso_content.cpp/.h` (were `static` arrays in the header; ungated from `CONFIG_QSO_BOT`) |
| Call source | `qsoGenRandomCall()` in `m32_v6.ino` (wraps `getRandomCall()`) |
| Words, pauses, Max # of Words | `fetchQsoWord()` in `m32_v6.ino`, a branch of `fetchNewWord()` |
| Partner pitch | `pitch()` in `m32_v6.ino`, via `qsoPitchStep` |
| Resume after a pause repeats the cut-off over | `cleanStartSettings()` → `MorseQsoGen::rewindOver()`; `settle()` after the closing "+" so a new run does not repeat the last over |
| Menu | `_genQso` + `_genQsoSotaPota/Standard/Contest` appended to `menuNo` (menuPtr is persisted raw), spliced between Mixed and File Player; Quick Start remembers the three leaves |
| Preferences | `qsoGenOptions[]` / `qsoGenContestOptions[]` (the latter adds Contest Type): spacing, Length Calls, Calls Region, Call Prefixes, Max # of Words, Stop<Next>Rep, CW Gen Displ, Each Word 2x, Key ext TX, Generator Tx, then the general ones. No new `prefPos`, no NVS. |

- Each over starts on a new display line — display-only, like the word-wrap in
  `dispGeneratedChar()` (a `\n` through `displayGeneratedMorse()` would go to the serial
  echo and type Return on a Bluetooth keyboard). Not with **CW Gen Displ** = off.
  *My choice, not asked — trivially removable if Willi prefers a continuous stream.*
- Stop<Next>Rep and Each Word 2x work per word, as in the other generator modes; with
  Stop<Next>Rep on, Max # of Words is ignored (existing rule).
- All stations send at the user's speed (see "Later" below).
- Cost: `MorseQsoGen.o` 7.3 KB text, 340 B bss; `qso_content.o` 3.1 KB moved, not added,
  in builds that have the QSO Bot. Classic 63.6 % flash, Pocket 73.3 %, a11y 78.7 %.

## Tests

- `Software/tests/random_qso`: `make check` runs the firmware's own `MorseQsoGen.cpp` with
  the firmware's `getRandomCall()` (via `../callsign_gen/extract.py`) — 60,000 QSOs over
  all types and both contest exchanges: allowed characters only, no unexpanded template
  codes, one pitch per over, occupier at 0 and partner ±1, every QSO ends with the
  occupier or with the caller's `e e` answering it (about half, never in Contest),
  `qsy`/`qrt` exactly in the occupier's last transmission of a run and the frequency changes
  hands exactly then, CQ answers ending `k` or `<ar> k` (about 1 in 5), half the S2S/P2P
  chasers acknowledged, run lengths and pauses in range, rewind/settle behaviour. SOTA/POTA
  also: activators /p for SOTA, the summit in 70–90 % of a run's first CQs, a location in 45–65 %
  of activator reports (never a state from a SOTA activator), 599 cut to `5nn` 85–95 %, never a
  half-cut report, a repeated report equal to the one given, no `qrz?` from a leaving
  activator, closes with `e e` or `qrz?` only; activators found under every Calls Region.
  Repeat requests (since 2026-12-09, `checkRepeats()`): each over maps to its step; whatever was asked for — call,
  name, QTH, report, contest number, reference — comes back twice in the partner's next over, equal to what was
  sent first; a station does not use a name it asked for; request phrases appear only in request overs; rates in
  range per type.
  Places (since 2026-12-09): each of the 120,000 stations' country, region, state, zone, name,
  town, weather and summit/park against the tables, and the prefix-table hash.
  `make sample` prints transcripts.
- `Software/tests/trainer`: the Trainer's `prefixEntryOf()`/`placeOf()` against the firmware's
  (4,000 calls), and phrases whose name, town, weather and summit fit one place.
- `Software/tests/menu_ring/check_menu_ring.py`: all 10 environments OK.
- Built: `heltec_wifi_lora_32_V2`, `pocketwroom`, `pocketwroom-accessibility`,
  `heltec_wifi_kit_32_V3` (no QSO Bot: Contest falls back to CQ WW, no Contest Type).

## Accessibility (CLAUDE.md §8)

One clip owed and rendered: "Random QSO" (`7b8b0000.mp3`, pack stamp `76208d4e`).
SOTA/POTA, Standard and Contest already had clips (QSO Bot). **Listen to how Piper says
"QSO"** on an a11y Pocket; if it reads it as a word, add a `spoken_overrides.tsv` line.
Flash both images (`-t upload` and `-t uploadfs`).

## Open

- ~~Willi: bench on Classic + Pocket, hear the "Random QSO" clip.~~ Done 2026-12-09 (both Pocket editions; later rounds standard Pocket only, Willi waived the rest).
- Willi's ear: CQ WW `agn?` vs `nr?`; repeat-request rates.
- Version: **10.1** (Willi, 2026-12-09: a significant new feature), straight as stable.

## Country coherence (Willi, 2026-12-09)

After more listening Willi found continent matching irritating (cities that do not fit the call) and asked for
country matching, the Trainer included. His decisions on the seven questions, all as recommended:

| # | Question | Decision |
|---|---|---|
| 1 | How fine | country (DXCC entity) everywhere; call area where the digit tells the region: W/K, VE, JA, VK, ZL — **and OE** (Willi). The CQ zone follows (W6 → 3, VK6 → 29). |
| 2 | Names | by language group (~40 groups, 5–20 names each), countries map to one or two (VE: us; VE2: fr; HB: de fr it); ASCII as sent (juergen); about one in ten a woman's name; some English handles for East Asia |
| 3 | Cities | hand-picked, 1–7 one-word towns per country, as sent in an English QSO (vienna, munich; graz, linz) — no GeoNames, no attribution |
| 4 | Countries without curated towns | every entity the generator can produce has a line; small islands give their own name (`mauritius` → curepipe; `heard`, `market`) |
| 5 | SOTA/POTA numbers | real association + region codes (SOTA API) with numbers within the region's summit count (capped at 099); POTA ISO prefixes since 2024 (`us-`, `de-`, `at-`) with numbers within the park count (POTA API) |
| 6 | Weather | a tropical flag (no snow, cold, frost, ice, hail) and a polar one (not hot, warm, humid) |
| 7 | Trainer | yes: one country per phrase, the sender's when the phrase has a call; another call is drawn when the place has nothing in the active characters |

**Data** (`Software/tools/qso-content/`, see its README): `countries.txt` (309 entities: name groups, climate flag, towns,
SOTA regions, POTA program), `regions.txt` (96 call-area regions: US states by call area with Alaska, Hawaii and Puerto
Rico as `ak`/`hi`/`pr`, VE provinces with VO/VY, JA 1–0 with 7K–7N as Kanto, VK 1–8, ZL 1–4, OE 1–9), `names.txt`
(39 groups). `build_qso_countries.py` + a fresh `cty.dat` → `qso_countries.h`: the three lists, the country of each
prefix-table entry, 251 entry+digit exceptions (UA2 Kaliningrad, EA6 Balearics, BY0 zone 23, VK9 Norfolk, ZL7–9 …), and
a hash of the prefix table that the host test checks.

**Firmware**: `prefixEntryOf()` in `m32_v6.ino` (beside the prefix table, so the 15 KB table is not copied into a second
translation unit) finds the entry and digit of a call; `qso_content.cpp`'s `placeOf()` turns that into country, region
(several states of a US call area: one at random; for a SOTA activator one with summits) and zone; `pickName/Qth/Wx/
SotaRef/PotaRef`, `stateOf()` take a place. Random QSO: an activator is drawn until its place has a reference (SOTA
falls back to a park after 8 draws); an S2S/P2P hunter likewise, or is not out after 8. A region without summits gives
none — the summits of another state would not fit the state it sends. QSO Bot: `pickBotIdentity()` uses the same, and
an activator whose country has no summits takes a park. The old continent pools are gone.

**Cost**: the Pocket image grew by 24 KB (data ~22 KB, code ~2 KB); the earlier estimate was 10–15 KB — the call-area
regions (~5 KB) and every entity getting a line (rather than ~150) make the difference. No RAM, no NVS.

**Trainer**: `build_corpus.py` reads `qso_countries.h` and `qso_content.cpp` (it read `qso_content.h`, which broke when
the pools moved on this branch); the corpus gains `places` (+47 KB, 323 KB); `m32_trainer_engine.js` ports
`prefixEntryOf()` and `placeOf()`; `fill()` takes every slot once (`name [NAME] [NAME]` repeats one name — it drew two
before). Parity: `Software/tests/callsign_gen` also writes `call_places.json` (4,000 calls, the firmware's entry,
country and zone), which `callsign.test.js` checks against the port.

## Later (not built)

- Stations at their own speeds (the QSO Bot's `gBotWpm` idea), a Mixed type, the last
  caller sometimes inheriting the frequency, QRM/QSB as sound (the repeat requests it causes are built, above).
