# Morserino — iPhone app

*Called "M32 Config" up to version 1.2; renamed when the M32 Trainer became its second tab
(Willi, 2026-11-25). The folder, target and bundle ID (`cc.kraml.m32config`) keep the old name:
they are invisible to users, and the bundle ID can never change.*

An iOS app that does what `m32_config_tool.html` does, but over **Bluetooth LE**
instead of USB. It works by hosting the *unmodified* web tool in a `WKWebView`
and replacing only its transport with CoreBluetooth.

```
   SwiftUI shell
        │
        ├── WebToolView ──── WKWebView ──── m32_config_tool.html   (unchanged)
        │                        │                 ▲
        │                        │   bridge.js ────┘  swaps `writer`, `openTransport`
        │                        ▼
        └── M32BleTransport ── CoreBluetooth ── Nordic UART ── Morserino-32
                    │
                    └── M32Client (native request/response — used by the Link test tab)
```

The web tool is **not forked**. `sync-webtool.sh` copies it out of
`Software/Utilities/` at build time, so the browser version and the app version
can never drift apart.

> **Status: 1.4 (build 1) prepared 2026-12-14, not yet uploaded** — a content update: the
> Trainer's QSO phrases fit the sending station's call sign, and the Random QSO help texts
> (V10.1). No app code changed; checks, bench and upload steps in
> [`devdocs/ios-app/RELEASE_1.4.md`](../../../devdocs/ios-app/RELEASE_1.4.md).
>
> **1.3 (build 1) is live in the App Store** (2026-11-29), under the new name **Morserino**:
> the Trainer tab, one Bluetooth link shared by both tabs, and no network requests (fonts and
> libraries bundled in `Resources/Web/vendor`). 1.2 (build 5, snapshot bundle import, working
> JavaScript dialogs) went before it; its upload steps are in
> [`devdocs/ios-app/RELEASE_1.2.md`](../../../devdocs/ios-app/RELEASE_1.2.md) and still describe the
> release routine. Design: [`devdocs/ios-app/DESIGN.md`](../../../devdocs/ios-app/DESIGN.md).
>
> **1.0 history:** version 1.0, build 1, submitted 2026-09-12. On
> 2026-09-13 App Review asked for more information under guideline 2.1, the
> letter a new developer account with limited review history gets; the answer
> went back the same day and is kept in `store-listing.md`. Replying does not
> requeue the version, though — it sat at *Abgelehnt* until it was resubmitted
> on 2026-09-20, a week lost to a step nothing in the letter mentions.
> Bench-tested throughout on real hardware: connecting and the on-device
> consent prompt, reading and changing preferences, the File Builder end to
> end, and the power/battery reporting.
>
> Untested: pushing a large file (an MP3) to the device over BLE.

## What you need

- **Xcode**, free from the Mac App Store (it is a large download — allow an hour).
  After installing, open it once so it can finish setting itself up.
- An **iPhone or iPad** with a Lightning/USB-C cable. The iOS Simulator has **no
  Bluetooth at all**, so it cannot be used to test this app — you need real hardware.
- A **free Apple ID**. That is enough to run the app on your own device. The
  $99/year Apple Developer Program is only needed for TestFlight or the App Store.
- A Morserino-32 running **V9 or newer** firmware.

## Building it

```bash
brew install xcodegen
```

```bash
cd "Software/iOS/M32Config" && cp -n Local.xcconfig.example Local.xcconfig; ./sync-webtool.sh && xcodegen generate && open M32Config.xcodeproj
```

The `cp -n` is there because `xcodegen generate` refuses to run without
`Local.xcconfig`; it never overwrites an existing one, so it is safe to leave in
the command you run every time.

**You do not need to re-run `sync-webtool.sh` after editing the config tool.**
Every build runs it first, as a pre-build phase, so a change in
`Software/Utilities/` is in the app the next time you press ▶. It is still there
to run by hand if you want to sync without building.

Then in Xcode:

1. Select the **M32Config** target → **Signing & Capabilities**.
2. Set **Team** to your Apple ID (*Add an Account…* if it is not listed yet).
   Then put the Team ID into `Local.xcconfig` so it survives the next
   `xcodegen generate` — the file is git-ignored and exists precisely for this.
   The Team ID is the **OU** field of your certificate —
   `security find-certificate -c "Apple Development" -p | openssl x509 -noout -subject` —
   **not** the code in parentheses that `security find-identity` shows after your e-mail address:
   that identifies you, not your team, and with it Xcode drops back to a wrong team after every
   `xcodegen generate` (this repo's own instructions said otherwise until 2026-10-05).
3. If it complains that the bundle identifier is taken, change
   `cc.kraml.m32config` to anything unique.
4. Plug in your iPhone, pick it in the device menu at the top, and press ▶.

The first install fails on the phone with *"Untrusted Developer"*. On the phone:
**Settings → General → VPN & Device Management → your Apple ID → Trust**. Then
press ▶ again.

With a free Apple ID the app **stops working after 7 days**; re-running it from
Xcode renews it. That is Apple's rule for free accounts, not a bug here.

<details>
<summary>Creating the project by hand instead of using XcodeGen</summary>

File → New → Project → iOS → App; interface SwiftUI, language Swift. Then:

- Delete the generated `ContentView.swift` and `…App.swift`, and drag in
  everything from `Sources/`.
- Drag `Resources/Web` in and choose **Create folder references** (blue folder,
  *not* yellow group) — the code looks for a real `Web` directory in the bundle.
- Set the deployment target to iOS 16.
- In the target's **Info** tab add **Privacy - Bluetooth Always Usage
  Description** with a sentence explaining the app talks to the Morserino.
  Without it the app is killed the instant it touches Bluetooth.
</details>

## On the Morserino side

In the device preferences set **Bluetooth Use → BLE Serial**. The device then
advertises the Nordic UART service, and the app can find it. Nothing else is
needed: no pairing, no PIN — the firmware uses no bonding.

Only **one** central at a time. If your Mac still has the tool open over USB
that is fine, but a second phone will not get in.

## First run: use the Link test tab

Before trusting the Config tab, run the **Link test**. It connects, handshakes,
and times `get hardware` and `get configs`, which is the honest measure of
whether BLE is pleasant or merely possible on your device. The firmware paces
notifications deliberately (at most two chunks per poll, fewer than four in
flight), so everything is slower than USB — the question is by how much.

Only one side may drive the conversation at a time: disconnect in the Config tab
before running the link test.

## Known rough edges

- **All timeouts are multiplied by 3** in `bridge.js` (`BLE_TIMEOUT_FACTOR`)
  rather than tuned per command. Both layers are stretched: `waitForResponse()`
  and `sendAndParse()`, whose own deadline (since the 2026-11 snapshot fix) would
  otherwise stay at USB length when it skips a stray reply. Measured on an M32 Pocket: a small command
  round-trips in ~0.06 s and `get configs` returns in 0.12 s, so the margin is
  ample and there has been no reason to tune it per command.
- **Device picking is automatic**: strongest signal after a short settle window.
  With two Morserinos on the bench you get the nearer one, with no say in it.
  `M32BleTransport.discovered` already publishes the full list — a picker sheet
  is maybe thirty lines of SwiftUI.
- **No background mode.** Lock the phone and the link drops. Fine for a
  configuration tool; wrong for anything that wants to keep logging.
- **File upload over BLE: text tested, sound not yet.** A File Builder text
  with accented letters went from the iPhone app to a Morserino on 9.1 and
  played correctly (Willi, TestFlight 1.1, 2026-10-05). The base64 chunks are
  180 bytes, comfortably under the firmware's 400-character BLE line limit;
  nobody has pushed an MP3 through it yet.

## Before submitting to the App Store

Already in place, and verified in the built bundle:

- **`Resources/PrivacyInfo.xcprivacy`** — declares the one required-reason API
  the app touches (`UserDefaults`, reason `CA92.1`, for remembering the last
  device). Collects nothing, tracks nobody. Its own comment says what a future
  version would have to add.
- **`ITSAppUsesNonExemptEncryption = false`** — so App Store Connect stops
  asking at every upload. The app implements no encryption, and the BLE link is
  unencrypted because the firmware uses no bonding.
- **iPhone only** (`TARGETED_DEVICE_FAMILY: "1"`) — declaring iPad would oblige
  a second full set of 13-inch screenshots.
- **The app icon** — `Resources/Assets.xcassets`, built from the M32 wordmark
  (white on near-black). A single 1024×1024 source is enough since Xcode 14;
  `Resources/AppIcon.svg` is what it was rendered from and carries the
  regeneration recipe, including the alpha-stripping step the build needs.

All of it is done for 1.0 and the app is with the reviewers. What follows is
kept as the recipe for the next version, and for the traps that cost time:

1. **Enrol in the Apple Developer Program** ($99/year). Needed for TestFlight as
   well as the store, so it is unavoidable either way. Decide individual vs
   organization first — an individual listing carries your personal legal name,
   and switching later is a support ticket, not a checkbox.
0. **Bump the build number.** `CURRENT_PROJECT_VERSION` 1 was used by the 1.0
   submission; App Store Connect refuses a second upload that reuses it.
2. **Screenshots, from real hardware.** The simulator has no Bluetooth, so it
   can never show a connected state. A 14 Pro shoots 1179×2556, which no slot
   accepts, so run them through `./store-screenshots.sh <folder>` first — it
   writes a `6.9-inch/` and a `6.5-inch/` folder. **Upload to the 6.9-inch
   tab**; the size selector sits above the upload area, and on the wrong tab
   App Store Connect declares your correct files "required: 1242 × 2688 …",
   which reads like a file problem and is not. Take them all from ONE
   build — a shot from an older build showing "USB · Chrome/Edge" in the
   connection bar is exactly the confusion the bridge now fixes.
3. **A privacy policy URL.** Mandatory for every app, even one that collects
   nothing. A short page on morserino.info is enough.
4. **Reviewer notes and a demo video.** The reviewer has no Morserino, so say
   plainly that the app configures a physical device. Then expect a new
   developer account's first submission to come back under **guideline 2.1 –
   Information Needed** whatever you write: it is triggered by the account's
   limited review history, not by a fault in the app, and 1.0 got exactly that.
   It asks six numbered questions; the answers are in `store-listing.md`.
   - **Answer twice** — as a reply in the Resolution Center, and in App Review
     Information → Notes. No new build is needed; leave Xcode alone.
   - **Then submit the version for review again.** The step that is easy to
     miss, and it cost 1.0 a week. Replying answers their questions but does
     not put the version back in front of anyone: it stays at *Abgelehnt /
     Rejected*, which is not a queue, so nothing happens at all — no reply, no
     second rejection, no progress. Resubmit the same build, and the status
     should move to *Warten auf Prüfung / Waiting for Review*.
   - **The Notes field holds 4,000 bytes** — Apple's unit for this field is
     bytes, not characters, so every em-dash costs three. The 1.0 answers fit
     with about a hundred to spare. Measure after any edit, in bytes.
   - **A screen recording made on the phone** — Control Center, microphone on —
     starting at the home screen and launching the app. A camera video is not a
     screen recording, but attach one too: it is the only thing that shows the
     hardware.
   - **Attach the videos to the reply**, re-encoded first. The 69-second camera
     video went from 103 MB to 8 MB with
     `ffmpeg -i in.mp4 -c:v libx264 -crf 25 -preset slow -pix_fmt yuv420p -c:a aac -b:a 96k -movflags +faststart out.mp4`.
5. **Be ready for guideline 4.2** (repackaged website). This app is defensible:
   it loads **no remote content** — the tool is bundled — and its core function
   is native CoreBluetooth doing something no website can do on iOS. Put that in
   the reviewer notes rather than waiting to be asked.

## File map

| File | What it is |
|---|---|
| `Sources/M32BleTransport.swift` | The BLE byte pipe. Scan, connect, notify, chunked writes. |
| `Sources/M32Client.swift` | Native request/response + JSON assembly. Not used by the web tool. |
| `Sources/WebToolView.swift` | `WKWebView` host and the JS ⇄ CoreBluetooth bridge. |
| `Sources/BundleSchemeHandler.swift` | Serves the bundled tool under `m32app://local/`. |
| `Sources/ContentView.swift` | Four tabs: the Config Tool, the M32 Trainer, the link test, and Help. |
| `Sources/HelpView.swift` | The Help tab. Native, so it reads before any connection exists. |
| `Resources/Web/bridge.js` | Re-points the tool at Bluetooth: transport, timeouts, saving, cosmetics. |
| `Resources/Web/trainer-bridge.js` | Gives the M32 Trainer its `window.M32Host` (Bluetooth transport, timeouts, export, texts). See `devdocs/ios-app/DESIGN.md`. |
| `sync-webtool.sh` | Copies the tool and the trainer's four files out of `Software/Utilities/`, points the copies' CDN and Google Fonts URLs at `Resources/Web/vendor`, and fails the build if a page loads anything else from the web. Runs automatically before every build. |
| `Resources/Web/vendor/` | Checked in: pdf.js 3.11.174, mammoth 1.6.0, JSZip 3.10.1 and the Lato font, so the app makes no network requests (`NoRemoteLoads` in `BundleSchemeHandler.swift` blocks any that slip through). Licences in `THIRD_PARTY_LICENSES.txt`, shown under Help → Open-source components. When a page bumps a library version, download the new file, check it against the cdnjs SRI hash, and update the mapping in `sync-webtool.sh`. |
| `Local.xcconfig.example` | Template for your signing Team ID; copy to the git-ignored `Local.xcconfig`. |
| `Resources/Assets.xcassets` | App icon. Regenerate from `Resources/AppIcon.svg`. |

Design rationale and the firmware constraints this all has to respect:
[`devdocs/ios-app/DESIGN.md`](../../../devdocs/ios-app/DESIGN.md).
