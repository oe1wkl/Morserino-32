# Morserino 1.4 (build 1) — what it brings, checks, upload steps

**Live in the App Store since 2026-12-23** (submitted 2026-12-22).

*Prepared 2026-12-14, when 1.3 (build 1, live 2026-11-29) was the current version. 1.4 is a
content update: it carries the M32 Trainer and the Config Tool help texts as they are on master
after the V10.1 release (Random QSO). Not a line of Swift or of the two bridges changed. Willi
archives, uploads and submits; the routine is [`RELEASE_1.2.md`](RELEASE_1.2.md) §5.*

## 1. What 1.4 brings in

Web files changed since 1.3 was built (`6ba5582`, 2026-11-27), from `a4f0c92` and `fd55692`
(Random QSO, 2026-12-09):

| File | Change | What it means in the app |
|---|---|---|
| `m32_trainer_engine.js` | `prefixEntryOf()`, `placeOf()`, `Corpus._placeValues()`; `fill()` rewritten | Phrase templates take names, towns, weather, SOTA and POTA references from the place of the call that sends them (country, and call area for W/K, VE, JA, VK, ZL, OE), as the firmware's `qso_content.cpp` does. Before: only the continent. Needs no firmware change. |
| `m32_trainer_corpus.json` | `places` table added (309 countries, 96 regions) | 276 KB → 331 KB, served by `BundleSchemeHandler` like before |
| `m32_trainer.html`, `m32_trainer_link.js` | VERSION 2026-11-24 → 2026-12-09 only | none |
| `m32_pref_help.json` | Max # of Words, Key ext TX, Contest Type | Help balloons describe Random QSO; Key ext TX warns that Generator output goes on the air |

`m32_config_tool.html` is **unchanged** since 1.3, so `bridge.js` needs no review this time.
The trainer page changed only in its version strings, so `trainer-bridge.js` and the
`window.M32Host` seam are untouched as well.

## 2. Checked without a phone (2026-12-14)

- **Trainer tests:** all six Node suites pass (148 tests, `node --test Software/tests/trainer/*.test.js`).
- **Simulator build, 1.4 (1):** the Config Tool and the Trainer pages load with the bundled font;
  on the Trainer, *Practise* offers Words and Phrases (they are greyed out when the word list fails
  to load, the "HTTP 0" bug of 1.3's screenshots), and there is no "list did not load" note.
- **The new engine code in JavaScriptCore** (WKWebView's engine), from the app bundle's own copies:
  2,000 `name [NAME] = qth [QTH]` fills, every one with name and town of one place; W6 gives
  Californian towns, VK4 Queensland, OE3 Lower Austria; 2,000 weather draws for a 9V1
  station (tropics) gave no snow, cold, frost, ice or hail.
- **Release build for a generic iOS device:** succeeds, signed for team F44LJ6Y4F9;
  `Info.plist` says Morserino 1.4 (1); the bundled trainer files are byte-identical to
  `Software/Utilities/`.

**Not checked:** anything over Bluetooth (the Simulator has none). The bench below covers it.

## 3. Bench (real iPhone, Morserino on 10.1, BLE Serial)

- [ ] Trainer tab → Connect → FN on the device → connected.
- [ ] *Characters* = All characters, *Practise* = Phrases: play a dozen items. Where a phrase
      has a call after `de` and a name or QTH, they fit that call's country. No error in the
      result line, typed answers are checked as in 1.3.
- [ ] Switch to Config: the link follows without asking the device again (1.3 behaviour).
- [ ] Preferences → the "?" of *Max # of Words*, *Contest Type* and *Key ext TX* show the new texts.

## 4. Archive and upload (Willi)

As in [`RELEASE_1.2.md`](RELEASE_1.2.md) §5, with these values:

1. Archive from a fresh sync (`./sync-webtool.sh && xcodegen generate`); Organizer must show **1.4 (1)**.
2. App Store Connect → **+** → version **1.4**. "What's New" is in
   `Software/iOS/M32Config/store-listing.md` (869 characters).
3. Screenshots, description, keywords and promotional text carry over unchanged: the Trainer
   looks the same as in 1.3.
4. App Review Information: **replace the Notes** with the text from `store-listing.md`
   (3,816 bytes, 3,896 with CRLF — under the 4,000 limit). Changes from 1.3: point 1 no
   longer calls the Trainer tab "new" and says the recording starts in the app (it never
   showed the home screen), and point 6 is reworded (§5).
5. **Attach the screen recording again** (App Review Information → Attachment): App Store
   Connect does not carry it over to a new version (found 2026-12-22). It is the 1.3
   recording, `~/Documents/My Videos/m32.mp4` (72 s, 133 MB).

## 5. Points for Willi

Both decided by Willi on 2026-12-14:

- **Version number: 1.4** (rather than 1.3.1), because the Trainer's phrases changed in substance.
- **Review notes, point 6, reworded.** It said the app "controls no transmitter" and the
  Morserino produces Morse "as an audio tone". That was incomplete since 1.0 (the app has always
  been able to set *Key ext TX*), and the new Key ext TX help text now says "goes on the air" in
  so many words. Now: the app "keys no transmitter itself", plus "The Morserino can key a user's
  own transmitter if its owner sets it up to; the app only edits that setting." The closing "No
  amateur radio licence is needed" became "… needed to practise", since keying a transmitter
  does need one.
