# Random QSO on the host

Off-device checks for **CW Generator → Random QSO** (`MorseQsoGen.cpp`). The test
compiles the firmware's own `MorseQsoGen.cpp`, `qso_content.cpp` and `qso_countries.h`, and
takes its call signs from the firmware's `getRandomCall()` (and the country lookup
`prefixEntryOf()`), which `../callsign_gen/extract.py` copies out of `m32_v6.ino`. No device and no PlatformIO are needed.

```sh
make check     # 60,000 QSOs of every type: exit 1 on a fault
make sample    # a few QSOs of each type, as they would sound
./test_random_qso sample <sota|standard|contest|wpx> <qsos> [seed]
```

What `make check` guards:

- only characters the generator can send, no unexpanded template codes, no empty overs;
- one pitch per over: the occupier at 0, its partner at +1 or −1 for the whole QSO;
- every QSO ends with the occupier, or with the caller's `e e` answering it (about half,
  never in Contest); `qsy`/`qrt` comes exactly in the occupier's last transmission of its
  run, and the frequency changes hands exactly then;
- a CQ is answered with `k`, or `<ar> k` about 1 in 5; half the S2S/P2P chasers are
  acknowledged;
- run lengths (Standard 1–4, SOTA/POTA 3–8, Contest 5–15) and pauses in range;
- SOTA/POTA (Willi's guidelines): the summit in most first SOTA CQs, a location in about half
  the activator reports, 599 mostly as `5nn` and no half-cut reports, a repeated report equal
  to the one given, `tu qrz?` never from a leaving activator and never answered with `e e`;
  every activator has a reference, a hunter one exactly when it is out too (S2S/P2P), and with
  every **Calls Region** activators are found;
- repeat requests (each over is matched to its step): what a station asks for — a half-copied
  call, the whole report, one name / QTH / report, a contest number, a summit or park — comes back
  at least twice in its partner's next over, equal to what was sent the first time (a contest
  number in full); a station does not use a name it has asked for; request phrases (`pse rpt`,
  `pse agn`, `missed`, `name?`) appear only in request overs; every kind occurs, about 1 QSO in 4;
- every station's place (120,000 of them): its country is the one its call leads to
  (`prefixEntryOf()` + `qso_countries.h`); its call-area region fits the call, and there is one
  whenever one fits; its name, town, US/Canadian state and CQ zone are its region's or
  country's; no snow, frost, ice, cold or hail in the tropics, nothing hot near the poles; a
  summit from its own region's (or country's) SOTA regions and within their count, a park from
  its country's POTA program and within its count;
- `qso_countries.h` was built for this `callsign_prefixes.h` (the table hash) — otherwise run
  `Software/tools/qso-content/build_qso_countries.py`;
- pausing mid-over and resuming repeats that over; after the closing "+" it does not.

Design and decisions: `devdocs/random-qso/DESIGN.md`.
