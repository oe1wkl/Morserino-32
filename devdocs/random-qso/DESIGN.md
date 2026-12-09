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
  apply); name, QTH, SOTA/POTA reference matched to the call's continent, rig/antenna/
  weather/age from the QSO Bot's pools (`qso_content.cpp`). Contest exchange: CQ zone of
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
| QTH/reference matched only by continent | OK for now — estimate below requested |
| Zone as plain number, cut zeros only as `t`; contest forms; run lengths and silences | unchanged |

### SOTA/POTA rework (Willi's guidelines, 2026-12-08)

After the first bench listen Willi found too few references and supplied a SOTA/POTA template with
variations. `overSotaPota()` now follows it:

| Over | What it sends |
|---|---|
| CQ | SOTA `cq sota de <act>/p on <summit> k` — the summit in 80 % of a run's first CQs and 40 % of later ones; POTA `cq cq pota de <act> <act> k`, the park in 30 % / 20 % ("spots usually list it") |
| Hunter calls | `<act> de <call> <call> k`, or in a pileup just `<call> <call>`; a hunter who is out too: `de <call> s2s <ref> <ref> k` (the reference always) |
| Repeat requests | activator `<partial>?` (`dl2?`), `agn?` or `?` — 20 % of QSOs in a busy run, 8 % otherwise — and the hunter repeats; hunter `rst?` / `rpt rst?` (8 %), the activator repeats **the same** report |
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
  sends. Everyone else gives the city QTH, matched by continent as before.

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
  the firmware's `getRandomCall()` (via `../callsign_gen/extract.py`) — 42,000 QSOs over
  all types and both contest exchanges: allowed characters only, no unexpanded template
  codes, one pitch per over, occupier at 0 and partner ±1, every QSO ends with the
  occupier or with the caller's `e e` answering it (about half, never in Contest),
  `qsy`/`qrt` exactly in the occupier's last transmission of a run and the frequency changes
  hands exactly then, CQ answers ending `k` or `<ar> k` (about 1 in 5), half the S2S/P2P
  chasers acknowledged, run lengths and pauses in range, rewind/settle behaviour. SOTA/POTA
  also: activators /p for SOTA, the summit in 70–90 % of a run's first CQs, a location in 45–65 %
  of activator reports (never a state from a SOTA activator), 599 cut to `5nn` 85–95 %, never a
  half-cut report, a repeated report equal to the one given, states matching the call area,
  no `qrz?` from a leaving activator, closes with `e e` or `qrz?` only.
  `make sample` prints transcripts.
- `Software/tests/menu_ring/check_menu_ring.py`: all 10 environments OK.
- Built: `heltec_wifi_lora_32_V2`, `pocketwroom`, `pocketwroom-accessibility`,
  `heltec_wifi_kit_32_V3` (no QSO Bot: Contest falls back to CQ WW, no Contest Type).

## Accessibility (CLAUDE.md §8)

One clip owed and rendered: "Random QSO" (`7b8b0000.mp3`, pack stamp `76208d4e`).
SOTA/POTA, Standard and Contest already had clips (QSO Bot). **Listen to how Piper says
"QSO"** on an a11y Pocket; if it reads it as a word, add a `spoken_overrides.tsv` line.
Flash both images (`-t upload` and `-t uploadfs`).

## Open

- Willi: bench on Classic + Pocket, hear the "Random QSO" clip.
- Version: the change log entry sits under 10.0.1 (master's provisional number) — a new
  feature may want 10.1.

## Estimate: QTHs and references by country (requested 2026-12-08)

Today names, QTHs and SOTA/POTA references are matched to the call's **continent**, so a PY5 activator can
be on `ce/ms-001` and a DG2 station in Warsaw. Matching the **country** (DXCC entity):

| Part | What it takes | Flash |
|---|---|---|
| Entity per prefix | `build_prefix_table.py` already reads cty.dat; emit an entity index per table entry (1,076 entries, 14 → 15 bytes) | ~1 KB |
| Content per entity | 2–3 single-word city names, the SOTA association with 2–4 region codes, the POTA prefix — for the ~150 entities that actually come up; the rest fall back to the continent as now | ~8–10 KB |
| Names per country (optional) | language-appropriate first names per entity instead of per continent | ~5 KB |
| Firmware | `pickByContinent` → pick by entity, continent as fallback, in `qso_content` — the QSO Bot gets it too | ~1 KB code |

Total about **10–12 KB flash** on every variant (≈15 KB with names), no RAM; the a11y image is at 78.7 %,
the others lower. Work, roughly **2–3 sessions**: build-script extension (½), scripted data curation from
GeoNames cities (CC BY 4.0, needs attribution), the SOTA summit list and the POTA park list — licences to
check — plus a review of the result (1), firmware + host test (½), and regenerating the M32 Trainer's
call-sign fixture, because the prefix table's format changes (`Software/tests/callsign_gen`, ½). Needs a
fresh cty.dat (not on disk any more; country-files.com).

## Later (not built)

- Stations at their own speeds (the QSO Bot's `gBotWpm` idea), a Mixed type, the last
  caller sometimes inheriting the frequency, QRM/QSB.
