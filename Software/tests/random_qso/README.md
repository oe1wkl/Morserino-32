# Random QSO on the host

Off-device checks for **CW Generator → Random QSO** (`MorseQsoGen.cpp`). The test
compiles the firmware's own `MorseQsoGen.cpp` and `qso_content.cpp`, and takes its call
signs from the firmware's `getRandomCall()`, which `../callsign_gen/extract.py` copies
out of `m32_v6.ino`. No device and no PlatformIO are needed.

```sh
make check     # 42,000 QSOs of every type: exit 1 on a fault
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
  to the one given, US/Canadian states matching the call area, `tu qrz?` never from a leaving
  activator and never answered with `e e`;
- pausing mid-over and resuming repeats that over; after the closing "+" it does not.

Design and decisions: `devdocs/random-qso/DESIGN.md`.
