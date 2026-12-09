# What a generated station says about itself

`build_qso_countries.py` writes `Software/src/Version 6 and newer/qso_countries.h`: the names, towns, weather, SOTA
summits, POTA parks, US/Canadian states and CQ zones that **Random QSO** (CW Generator), the **QSO Bot** and the
**M32 Trainer** give a station, so that they fit its call sign — an OE6 is in Graz and activates OE/ST, a W6 sends CA
and zone 3, a JA station is HIRO from OSAKA, and nobody in Nairobi reports snow.

```sh
python3 build_qso_countries.py cty.dat      # writes qso_countries.h in place
```

## Inputs

| File | What | Committed? |
|---|---|---|
| `countries.txt` | one line per DXCC entity the call generator can produce: name groups, climate flag, towns, SOTA regions, POTA program | yes — curated |
| `regions.txt` | call-area regions where the digit tells the region (W/K with Alaska, Hawaii, Puerto Rico; VE; JA; VK; ZL; OE): state code, CQ zone, towns, SOTA regions | yes — curated |
| `names.txt` | operator name groups by language (`de`, `ja`, `us` …) | yes — curated |
| `cty.dat` | AD1C country file, <https://www.country-files.com/cty/cty.dat>: the entity of each prefix-table entry and call-area digit | no — fetch a current one |
| `callsign_prefixes.h` | the prefix table (`Software/tools/callsign-prefixes/`) | generated there |

The headers of the three text files describe their fields. SOTA regions and summit counts come from the SOTA API
(`api2.sota.org.uk/api/associations/<code>`), POTA programs and park counts from the POTA API
(`api.pota.app/programs/locations`), both read on 2026-12-09; POTA uses ISO country prefixes since 2024 (`us-`, `ca-`,
`de-`, `at-` …). A summit number is drawn from 001 to the region's count (capped at 099), a park number from 0001 to the
program's count — so a reference is plausible, though not every one exists.

## What the generated header holds

- `kQsoNameGroups`, `kQsoCountries`, `kQsoRegions` — the three text files, as `|`-separated strings;
- `kQsoPrefixCountry` — the country of each entry of `callsign_prefixes.h`, by index, and `kQsoPrefixExceptions` — the
  entry + call-area digit pairs whose country or CQ zone differ (UA2 Kaliningrad, EA6 Balearic Islands, BY0 zone 23 …);
- `QSO_PREFIX_TABLE_HASH` — a hash of the prefix table it was built for. **Rebuild this header whenever
  `callsign_prefixes.h` is rebuilt**: the Random QSO host test (`Software/tests/random_qso`) fails when they disagree.

At run time `qso_content.cpp`'s `placeOf(call)` finds the call's entry with `prefixEntryOf()` (in `m32_v6.ino`, next to
the prefix table), its country, and — where `regions.txt` has lines for that country — a region (one of the states of a
US call area at random; for a SOTA activator one with summits). Everything else is picked from that place.

## Checks the script makes

Every entity a prefix leads to has a line; name groups exist; towns and names are 2–15 lowercase letters and never a
QSO procedure word (`de`, `ur`, `tu` …); a state code is never `de` (that is why Delaware is left out — `ur 5nn de de bk`
breaks the answer checks); SOTA and POTA fields are well-formed. It prints the approximate flash cost (about 25 KB).

## After a change

1. `python3 build_qso_countries.py cty.dat`
2. `make -C ../../tests/random_qso check` — every station's name, town, weather, state, zone and reference against its
   own country and region.
3. `make -C ../../tests/callsign_gen run` (the Trainer's call fixtures), then
   `python3 ../trainer-corpus/build_corpus.py` (the Trainer reads the same data from `qso_countries.h`) and
   `node --test ../../tests/trainer/*.test.js`; bump the Trainer's `VERSION` (see `Software/tests/trainer/README.md`).
4. Build Classic and Pocket.
