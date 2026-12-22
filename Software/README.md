# Change History
### CHANGES V. 10.1.2

#### Bug Fixes:

### CHANGES V. 10.1.1

#### Bug Fixes:
* **LoRa Trx** and **WiFi Trx**: with **Generator Display** set to *Word by word*, the last word received was shown again and again, without any sound, and filled the whole display until the next word came in. It is now shown once.
* WiFi functions: after **Config WiFi**, **Practice Stats** (M32 Pocket) and the other WiFi functions kept showing the page for entering the WiFi information in the browser, until the Morserino was restarted or had been asleep. In the same way, any WiFi function could get the page of the one used before it. Each function now shows its own page.

### CHANGES V. 10.1

#### New Features:
* **CW Generator** has a new entry, **Random QSO**: you listen in on a band. Two stations work each other, with signal reports, names, QTHs and the usual abbreviations and pro signs. One of them holds the frequency for a while, so you hear it again and again while its partners change, until it says that it is leaving (*qsy* or *qrt*) and somebody else takes the frequency, often after asking *qrl?*. Choose the kind of traffic in the submenu: **SOTA/POTA**, **Standard** (the longer QSOs also with rig, antenna, weather and age) or **Contest** (exchange as set with **Contest Type**). The station holding the frequency is heard at your **Tone Pitch**, its partner one step higher or lower, and each transmission starts on a new line of the display. **Length Calls**, **Calls Region** and **Call Prefixes** apply to the call signs. **Max \# of Words** still counts words, but a run never ends in the middle of a QSO: it ends after the QSO in which the limit is reached. What a station says about itself fits its call sign: its name, QTH, weather and summit or park come from its own country, and for US, Canadian, Japanese, Australian, New Zealand and Austrian calls from its call area – a W6 is in California and sends CQ zone 3, an OE6 is in Styria. As on the air, a station sometimes loses part of a transmission to QSB, QRM or QRN and asks for it again – a half-copied call (*dl2?*), the name, QTH or report (*sri qsb pse rpt ur name*), the whole transmission (*pse agn*), the contest number (*nr?*) or the summit or park (*ref?*) – and its partner repeats it; the weaker the signal, the more often.

#### Feature Modifications:
* **QSO Bot**: the bot's name, QTH, weather and summit or park now fit its call sign in the same way – they come from its own country, and for US, Canadian, Japanese, Australian, New Zealand and Austrian calls from its call area, which also gives its CQ zone in a CQ WW contest. Until now they were only matched to the continent, so a German call could give Warsaw as its QTH, and a station in Nairobi could report snow.
* **M32 Trainer**: in a QSO phrase, the name, town, weather and summit or park come from one country – the sending station's when the phrase has a call sign – so a phrase no longer pairs a Japanese name with a town in Peru.

### CHANGES V. 10.0

#### New Features:
* Two Morserinos can now form a **remote keying link** over the network. You key one of them at your operating position — the new mode **Remote Keyer** — and the other one, at the station, keys the transmitter through its „to Tx" connector: the new mode **Remote Rig**. The station may be in the next room or in another country. What comes out of the transmitter is what you keyed, with your own timing, whether it came from the paddles, from a straight key or from a bug. It is a keying link, not an audio link: you hear your own sidetone locally and immediately, so nothing on the network can disturb your sending rhythm, while what you hear *from* the station comes over whatever remote-control and audio path you already use. The link runs over UDP port 7374, and the address of the rig goes into the **TRX Peer** field of **Config WiFi** — the same field the WiFi transceiver uses. Both ends are described in the manual, including what to do about routers and firewalls.
* The serial protocol used by the Configuration Tool and other programs is now at **version 1.6**: it can read and set the remote-keying settings (the shared secret and the port) as well as the Remote Rig and Remote Keyer preferences, and reports the new commands through its capability list. It also has events and a practice mode for practice programs on a computer. Everything from version 1.4 keeps working unchanged.
* New mode **Transceiver → WinKeyer**: the Morserino behaves like a K1EL WinKeyer (WK2), so logging and contest programs (N1MM Logger+, Win-Test, DXLog, Logger32, RUMlog, CQRLOG, fldigi/flwkey, …) can send CW through it over USB. It keys a transmitter connected to "to Tx" (unless **Key ext TX** is Never), you can break in with the paddle at any time, the ENCODER works as the WinKeyer's speed control, and a click on the ENCODER stops what the program is sending. Keyer mode, paddle polarity, ACS, latency and the side tone pitch stay the Morserino's own settings – the corresponding settings in the program have no effect; everything else about the program's sending (speed, weighting, ratio, compensation, Farnsworth, contest spacing, …) comes from the program, and nothing it sets is stored. The WinKeyer's messages 1 to 6 play the Morserino's keyer memories 1 to 6. There is no PTT output. On the 1st and 2nd edition, start the mode before the program (the USB port then runs at the WinKeyer's 1200 baud); on the M32 Pocket a program can also open the WinKeyer while the Morserino is in the main menu, and the mode starts by itself.
* New mode **Transceiver → Remote WinKeyer** (on the 1st and 2nd edition **Remote WinK**, to fit the display): **WinKeyer** and **Remote Keyer** in one. A logging or contest program drives the Morserino over USB exactly as in **WinKeyer** mode, and its CW – and whatever you key with the paddle – goes to a distant transmitter over the remote keying link, while your own "to Tx" connector stays quiet. Because the transmitter is far away, a few things differ from **WinKeyer**: when the link drops, the program's sending stops and the program is told, as when you break in with the paddle (a repeating CQ stops), and what it sends while the link is down is dropped, so nothing goes on the air late; the program is told the Morserino is busy until the rig has played the CW out, so a program switching PTT over CAT does not cut off the end; and a tune is treated at the rig like a held straight key (**Rig Limit SK** applies). The rig's settings can be changed with a double click while the link is up, as in **Remote Keyer**. On the M32 Pocket the new preference **WinKeyer Tx** decides which of the two WinKeyer modes starts when a program opens the WinKeyer while the Morserino is in the main menu: **Local** (the default, as before) or **Remote**.
* **CW Generator** and **Echo Trainer** have a new entry, **Prefixes**: call sign prefixes – the beginning of a call sign up to and including its call-area digit, like OE3, DL1, KD9, VE3, UA9 or 3B8 – to train the part of a call that tells you where a station is. **Calls Region** and **Call Prefixes** apply as for call signs; **Length Calls** does not.
* New: the **M32 Trainer**, a copy trainer in your browser (`https://www.morserino.info/m32_trainer.html`). The Morserino plays groups, words, phrases, call signs or prefixes made of your Koch lesson, your Practice Set or all characters; you copy them typed on the computer or keyed back on the paddle. The page keeps a record of every character, chooses what comes next by what you still miss, and offers the next Koch lesson when you are ready. It also logs the **Echo Trainer**'s results, with the reaction and keying times the Morserino measures. It needs this firmware (serial protocol 1.6) and Chrome, Edge or Firefox on a computer. Nothing is stored on the Morserino except the Koch sequence and lesson, and only when you change them on the page. See "The M32 Trainer" in the manual.
* M32 Configuration Tool: **snapshot bundles**. A CW course or club can hand out its practice presets as one file, and **Import Snapshot Bundle…** on the Snapshots tab stores them all in one go, each in the slot the course gives it. The tool checks the file against your Morserino before it changes anything, lets you leave out single presets and, where a course offers both, choose wide spacing (for writing down) or Koch spacing (for head copy). Each preset changes only the settings it lists - everything else comes from your own settings - and afterwards your own settings are back as they were. Your CW school points you to the bundle file for its course; how to write one for your own course is described, with an example, in `Documentation/Snapshot Bundles`.
* M32 Pocket: **CW Keyer** can send your keying to a computer over the USB cable, without Bluetooth. The new preference **USB Keying** chooses what goes out: **VBand** makes the Morserino a USB keyboard for vBand (Left Ctrl follows the keyer – nothing to pair, and the battery charges meanwhile), **MIDI Keyer** makes it a USB MIDI device that sends your finished keying, for Vail's web tools such as *learncw.vailmorse.com* and for programs with a straight-key input, and **MIDI Paddles** sends what a CTR2-MIDI interface sends (channel 1: note 20 for the dit paddle, 21 for the dah paddle, 30 for a straight key), for programs such as SmartSDR for macOS that have their own keyer. The default, **Off**, sends nothing extra. While CW Keyer sends to USB there is no serial port, so the Configuration Tool cannot connect; leaving CW Keyer brings it back at once. Thanks to Ian Gilchrist, VK1HF, who wrote it.
* M32 Pocket, Accessibility Edition only: the device now says the new speed whenever you change it - the number spoken as you turn the encoder, so a blind operator can pace their practice without asking anyone. Sweeping the encoder fast speaks only the settled value: any announcement already playing is cut when the newer value comes in, so you never hear both the initial and the final speed with everything between swallowed. The CW generator holds silent while the announcement plays (the shared audio path would otherwise turn CW into clicks) and picks the next element up at the new speed. If you start keying during an announcement, the announcement stops at once, so whatever you key is always heard as side tone - also when it goes out to a transmitter. This works in the training modes, including the Echo Trainer's automatic speed step after each word, and in the QSO Bot, whose CW pauses for the announcement in the same way.
* M32 Pocket, Accessibility Edition only: whenever you leave a training mode and land back in the top menu, the device tells you how the battery is doing — **high**, **medium**, **low**, or **charging** (plus **on USB power** with no battery, and **battery fault** for the rare fault state). This matters specifically here, because the audio codec is the first thing to give up on this build when the cell sags: a blind operator can be left with a working device that says nothing at all, and this warning fires far enough above the codec's cliff to give time to plug in. The message is announced once per mode-to-menu return, not repeated while navigating the menu itself.

#### Feature Modifications:
* When you open the preferences from inside a mode (double click), the settings of that mode now come first – in the Echo Trainer its echo settings before those for the keyer, in the QSO Bot **QSO Difficulty** and **Contest Type** – and the general settings that every mode offers (tone, time-out, display, decoded characters, serial and Bluetooth output, paddle polarity) follow after them – the ones you are most likely looking for are no longer at the end of the list. When you have not used the preferences yet, the list opens at the top.
* The **Practice Set** picker now offers every character the Morserino can generate, whichever **Decoder Chars** set is chosen: after the letters, digits, punctuation and the prosigns \<as\> \<ka\> \<kn\> \<sk\> \<ve\> \<bk\> come ä ö ü and ch, the round brackets and é è à ç ñ å æ ø – so anything a Koch sequence (**Custom Chars** included) may contain can also go into a Practice Set. Until now only the letters of the chosen **Decoder Chars** set were offered. The Accessibility Edition keeps offering ä ö ü and ch only, the characters it can speak.
* **Bluetooth Use** is now one of the general preferences, since it also switches on the serial protocol over Bluetooth, and so is **Decoder Chars**, which matters wherever characters are decoded; **BLT \<AR\>**, which only concerns the Bluetooth keyboard, is now offered only in **CW Keyer**, the one mode that types over Bluetooth.
* Some modes offered preferences that had no effect there, and missed some that did: **CW Generator** now offers **Headphone Output**, **iCW/Ext Trx** offers **Key ext TX** (which decides there whether your transmitter is keyed), and the **File Player** offers **Tone Shift** (used by its tone marker). **Tone Shift** is no longer offered in **iCW/Ext Trx** and the **QSO Bot**, and **Bandwidth** no longer in the **QSO Bot** – they did nothing there.
* Generated call signs are more realistic: their prefixes are rebuilt from call signs heard in contests (Super Check Partial) and the AD1C country file. Prefixes the generator could never make before now come up (KD9, WA2, R3, UA9, IK2, IZ3, TI2, …), the call-area digit follows real use (OE3 often, OE0 never), Asiatic Russia counts as Asia and European Russia as Europe under **Calls Region**, and prefixes no longer in use are gone. This applies wherever call signs are generated: CW Generator, Echo Trainer, the QSO Bot and the games.
* **Ultimatic**: tapping the paddle whose element is being sent once more, while that element or the space after it is still running, no longer adds another element of that kind. Hold the dah paddle and tap the dit paddle twice in quick succession: you now get N, where until now you got D. To repeat an element, keep its paddle closed, as before. A quick touch of the *other* paddle is still remembered and always produces its element. This follows the latest revision of the Ultimatic specification by Paweł, SP5DNA, which now leaves no choice here; thanks to him for letting us know straight away.
* M32 Pocket: the three line-out settings of **Headphone Output** (**line-out**, **l-o: Var. Vol.** and **l-o: Lsp Muted**) now put the sound on the audio jack whether or not the Morserino detects a plug there. It detects a plug electrically, through the fourth contact of the jack, and some cables are not detected – above all a headset splitter cable (one 4-pole plug to two sockets) with nothing in its microphone socket. With such a cable no setting produced any sound on the jack, and the speaker went on playing. With **l-o: Lsp Muted** the speaker is muted only while a plug is detected, so the Morserino does not fall silent when the jack is empty. **Phones** works as before: speaker until a plug is detected, then headphones.
* M32 Pocket, **Trailblazer** and **Fox Hunt**: touching a paddle cuts the tone after a right or wrong entry short, so you can key on at once – above all, try again straight after a wrong letter in Trailblazer, which until now had to wait for the tone to end (up to a second with some sound packs).

#### Bug Fixes:
* QSO Bot: the Morserino now switches itself off after the **Time Out** as in every other mode. Before, a session left idle ended and then waited for a click forever, so an abandoned device never went to sleep.
* **Time Out** after a session with the M32 Configuration Tool, the iPhone app or another program: while such a program is connected the Morserino never switches itself off, but the time-out went on counting, so once the program disconnected after a longer session the Morserino switched off at once. The full time-out now starts when the program disconnects.
* M32 Pocket, **Trailblazer** and **Fox Hunt**: with **Bluetooth Use** set to BLE Serial, the Morserino froze completely at the first letter keyed in the game and had to be switched off. Bluetooth and the game left too little memory for the first "right" or "wrong" jingle, and the Morserino waited for that memory forever. When memory is that short, the games now play a synthesized version of the jingle instead.
* Serial protocol: when a mode could not start (for example **Practice Set** with no characters chosen, or a remote rig that did not answer), the protocol refused every following `PUT menu/start` with "NOT AT MENU" until some mode had run; and a `PUT menu/stop` sent while no mode was running ended the next mode the moment it started. Both fixed.
* Bluetooth keyboard: switching **Bluetooth Use** to a keyboard mode in the preferences while in **CW Keyer** did nothing until you left CW Keyer and started it again; switching it off left the keyboard connected (though silent). The keyboard now starts or stops as soon as you leave the preferences.
* File Player: with **Tone Shift** set to **No Tone Shift**, the tone marker still changed the pitch (down a half tone). It now leaves the pitch alone, as the manual says.
* 1st and 2nd edition only: **Audio In Adj.** (a long press of FN in the main menu) often did not react to a quick press of FN to end it - only a longer press was noticed, because the Morserino checked the button only between two updates of its level display. A short press now ends it reliably.
* M32 Pocket, serial protocol over USB: a reply whose length came out at exactly 64 bytes, or at a multiple of 64 the way it happened to be sent (a 2-digit speed asked for with `GET control/speed`, now and then a longer reply), reached the computer only when the program sent its next command – a program that gave up waiting then read every later reply one step behind. The Pocket now ends every reply properly, as the USB standard requires (with a zero-length packet), so each reply arrives at once.
* Serial protocol: a `PUT cw/play` sent while a `PUT cw/repeat` was still sounding went on repeating forever; it now plays once. A paddle touch that stops `cw/play` no longer sends an `{"ok":...}` that nobody asked for (a program waiting for the answer to a command could take it for that answer).
* Serial protocol: **Interchar Spc** and **InterWord Spc** changed with `PUT config` took effect only after the next speed change or the next start of a mode; they now apply at once.
* Serial protocol and M32 Configuration Tool: a snapshot recalled with `PUT snapshot/recall` was neither applied completely nor saved. A recalled **Theme** did not appear on the screen, a recalled **Font Size** kept the old line spacing, and after the next power-off the Morserino was back on the settings from before the recall. A recall from the computer now works exactly like one from the preferences menu.
* M32 Configuration Tool (and the iPhone app): after **Disconnect** and **Connect** to another Morserino without reloading the page, the tabs still showed the first device. The Snapshots tab kept its slots (**Inspect** then answered `NO SUCH SNAPSHOT`), and the Preferences tab showed its values and option lists until **Reload** was pressed. Disconnecting now clears them, and connecting reloads the tab on screen.
* M32 Configuration Tool on a phone or tablet (and the iPhone app): the help for a preference opened only when the small **?** was hit exactly, and a longer touch selected the preference's name instead. A tap on or near the **?** now opens the help, a tap anywhere else closes it, and the balloon stays on the screen next to a long name.
* Serial protocol over Bluetooth (BLE Serial, the iPhone app): the reply to `GET menus` always arrived cut off, because it is longer than what the Morserino can queue for Bluetooth at once (over 4 KB). In the app this broke the menu selector on the Dashboard, finding the stored menu when importing a snapshot, and importing a snapshot bundle ("Timeout"). It is now sent in portions as the phone takes them, as the file list already was; so is `GET game/scores`, which can get nearly as long.
* CW Keyer: leaving the keyer while a keyer memory or a text sent by a program was being played no longer leaves the rest of it to play the next time a keyer mode is started.
* File Player and **Custom Chars**: when the player file did not end with a space or a new line, its last word was taken as it stood, not cleaned up like every other word. A prosign written `\sk` at the very end was played as three characters, and a `\` (which has no Morse code) became part of the custom character set, so Koch lessons with it sounded nothing for that character. The last word is now treated like all the others. If your custom set shows a `\` as a lesson's character, choose **Custom Chars** under **Koch Sequence** again to read the file anew.
* CW Keyer, CW Trx and Remote Keyer: keyer memories, and text a program sends with `PUT cw/play`, now always play with the standard character space of 3 dits; the word space is **InterWord Spc**, but at least 7 dits. Before, they used **Interchar Spc**, a setting meant for the training modes that these modes neither show in their preferences nor reflect in the speed display - with it set to 4 for Farnsworth practice, a memory played at 20 WpM went out at about 18 WpM. The training modes use **Interchar Spc** as before, and a program's `PUT cw/spacing` during practice still applies.
* CW played by the Morserino with the characters shown one by one: the space after a character that made the display start a new line was up to a dit longer than set, because the time spent scrolling the display was added to it. The space now starts when the tone stops.
* CW Keyer: the space between the dits and dahs of a character was about 5 ms too long (65 instead of 60 ms at 20 WpM), so keyed CW ran up to 4 % slower than set. It is now one dit, as it should be. The same correction applies to the CW played in the games.

#### Other Changes:
* Serial protocol **version 1.6** (capability `trainer-events`): two new unsolicited objects for practice programs on a computer. `{"cw":{"event":"done","reason":"end"}}` (or `"stopped"`) tells a program that the text it sent with `PUT cw/play`, `cw/repeat` or `cw/recall` has finished sounding - at the end of its last element - or was stopped; `{"trainer":{"event":"result",...}}` reports each word the Echo Trainer evaluates, with the prompt, the answer, the verdict and, measured on the device, the time to the first paddle contact and the length of the answer. They are the base of the planned M32 Trainer. Everything from 1.5 keeps working unchanged.
* Serial protocol 1.6 also has `PUT cw/practice`, `PUT cw/spacing` and `PUT cw/display` (capability `cw/practice`), a practice mode in the CW Keyer for such programs. While it is on, the character stream carries only what is keyed, and the program sets how long a keyed pause must be to count as a word space, how far apart the text it plays is spaced, and whether that text appears on the screen; the transmitter is not keyed. Nothing is stored, and the mode ends with the program's session or when you leave the CW Keyer.

### CHANGES V. 9.1

#### New Features:
* A new preference **Decoder Chars** lets the decoder show the letters of other languages, and the brackets of the ITU standard. A few Morse codes mean different letters in different languages – `.--.-` is à in French but å in Swedish, `.-.-` is ä in German but æ in Danish – so you choose a set: **Standard** (as before: `-.--.` is <kn>, plus ä ö ü and ch), **ITU** (`-.--.` is „(“, and „)“ and é are added, as in ITU-R M.1677-1), **Fr/Es/Pt** (à é è ç ñ), **Sv/Fi** (å) or **Da/No** (å, and æ ø instead of ä ö). It applies to CW Keyer, CW Decoder, the transceiver modes and the Echo Trainer; the games and the QSO Bot keep using Standard. Not in the Accessibility Edition, where decoded text is not read from the screen. Thanks to the testers who asked for French, Spanish, Portuguese and Nordic letters, and for the ITU brackets.
* The letters of other languages can now also be practised. The File Player sends ä ö ü, é è à ç ñ and å æ ø with their own Morse code – until now ä ö ü were sent as ae oe ue, and the others were simply left out („café“ came out as „caf“) – other accented letters as the plain letter, and round brackets as `-.--.` and `-.--.-`. Koch **Custom Chars** taken from the file may contain them as well, and the **Practice Set** picker now also offers ä ö ü and ch (or, outside the Accessibility Edition, the letters of the set chosen with **Decoder Chars**). In the Echo Trainer, a code that stands for several letters counts as the one in the word you are to repeat: `.--.-` for the å of a Swedish text is right whatever **Decoder Chars** is set to.
* With Bluetooth keyboard output, letters with umlauts or accents are now typed without them – ä ö ü as ae oe ue, å as aa, and so on – because what a keyboard types for them depends on the computer's keyboard layout. Until now ä ö ü typed nothing at all.
* **Word Length** (until now called **Length Words**) has a new value, **4 or more**, for practising longer words in the CW Generator, the Echo Trainer and the Koch Trainer; the maximum values now read **up to 2** … **up to 6**. In the Koch Trainer the words now come from the same large word list as in the CW Generator (about 4,900 words instead of 373, the more common ones more often), so even early lessons offer many more different words – at lesson 12 of the M32 sequence 229 instead of 46. If no word of 4 or more letters fits your lesson yet, words of any length are used. Programs that set this preference over the serial protocol need to use the new name.
* Bluetooth keyboard: in CW Keyer, a small Bluetooth symbol at the right of the top line now shows while a computer, phone or tablet is connected to the keyboard - until now you could not see on the Morserino whether VBand was actually listening. The Morserino also reports its battery level to the connected device, which shows it next to the keyboard (the M32 Pocket updates it every minute; a Morserino-32 of the 1st or 2nd edition reports the level measured when it was switched on).

#### Bug Fixes:
* Bluetooth keyboard (VBand and the other keyboard modes): every visit to CW Keyer with the keyboard on cost the Morserino about 13 KB of memory that it never got back, so after five or six visits the keyboard simply did not start any more until the Morserino was switched off. Fixed - the memory is now given back each time. Also, when the Bluetooth link dropped, the Morserino waited five seconds before the computer could find it again - now half a second; and if the link dropped (or you left CW Keyer) while the key was down, the computer could go on "keying" - VBand kept sounding - until your next element. The Morserino now tells the computer the key's real state as soon as the link is back, releases the key before the keyboard is switched off, and drops a connection the computer never finished setting up, so it can connect again.
* Bluetooth keyboard: a computer could stay connected to the Morserino and still ignore everything you keyed - seen on a Mac after its Bluetooth had been switched off and on, and from then on after every connection, until the Morserino was removed from the computer and paired anew. The cause was that the Morserino did not always describe itself to the computer in the same order, while the computer remembers that description from the first pairing. It now always uses the same order, and tells the connected device to read the description afresh, so a computer that got into this state recovers by itself, without pairing again.
* Serial protocol over USB (used by the Configuration Tool, the File Manager and other programs): on the M32 Pocket, about one in 50 to 150 longer replies (for example the Koch lesson's character list) stopped halfway, and the rest arrived only when the program sent its next command – so a program waiting for the answer could hang, or take it as the answer to its next question. Now this is rare (about one in 900 in a test of 1,800 exchanges); the remaining cases are being looked into. Also on the M32 Pocket, a command longer than about 256 characters, sent in one go, could lose characters; the tools never send such long commands, but other programs could. And on every Morserino a single command line may now be at most 1024 characters long: a longer one is refused with the error LINE TOO LONG instead of filling the memory.
* File Player: prosigns written in square brackets in the text file – `[ka]`, `[sk]`, and the pause and next-station markers `[p]` and `[t]` – were sent as plain letters, so `[p]` gave you a „p“ instead of a pause. The other two ways of writing them, `<ka>` and `\ka`, always worked. Fixed, as described in the manual.
* With **Bluetooth Use** set to **BLE Serial**, a program asking for the **Practice Set** (`GET practicechars`) got no answer – the reply went out over USB instead. Fixed.
* With Bluetooth keyboard output and **Output Case** set to UPPER, a decoded Ä or Ö typed some unrelated key on the computer. Fixed (they are now typed as AE and OE).
* Generated Morse code — CW Generator, Koch Trainer, the Echo Trainer's prompts, recalled keyer memories, and CW played through the serial protocol — had every dot and dash about 6 ms too short and every pause about 6 ms too long on the key output (at 25 WpM a 48 ms dot came out as 42 ms; a transceiver or a remote station heard it a few WpM too fast). Dots, dashes and pauses now have their exact lengths; the overall speed is unchanged. Keying with the paddles was always exact.
* M32 Pocket only: the side tone you hear sounded every dot and dash about 6 ms longer than it was actually keyed – the tone started 6 ms before the key output closed. The key output itself (to a transmitter, or over WiFi or LoRa) was always correct. The tone now rises and falls exactly with the key output, for every **Tone Softness** setting, so what you hear has the same weight as what is sent.
* M32 Pocket, Accessibility Edition only: the two short Bluetooth messages "BLE Ser. susp." (BLE Serial paused for a WiFi function) and "BLE init fail" were silent; they are now spoken as "Bluetooth serial suspended for wireless mode" and "Bluetooth serial failed to start".
* M32 Pocket, Accessibility Edition only: entering your **Call Sign** or **Op Name** was mostly silent — most letters were not spoken at all, and A, B, E, K, N and S were announced as prosigns. Every letter is now spoken as itself, and a space as "space".
* With **Bluetooth Use** set to **BLE Serial**, every trip into a WiFi function and back (for example **Disp MAC Addr**, or uploading a file) cost the Morserino about 4 KB of memory that it never got back. After about a dozen such trips without switching off, a Morserino-32 of the 1st or 2nd edition could restart by itself, or keep showing up in the Bluetooth list while no longer accepting connections; the M32 Pocket, with more memory to spare, refused BLE Serial after about twenty. This is fixed: the memory is now given back each time.


### CHANGES V. 9.0.1

#### Bug Fixes:
* M32 Pocket only: changing the **Theme** from the Configuration Tool (or any other program using the serial protocol) did not show on the Morserino at first. The new colours only appeared once you turned the ENCODER, and even then the top line stayed in the old ones. The top line got stuck the same way on the device itself when you changed **Theme** in the preferences and then moved on to another setting — and while you were choosing a theme, only its name was shown in the new colours. Setting **Font Size** from the Configuration Tool had a similar fault: the menu disappeared from the screen until the ENCODER was turned. Fixed — the whole screen is now repainted as soon as either setting changes, whether you are in the menu, in the preferences or in a running mode, and turning through the themes in the preferences now previews each one on the whole screen.
* **Echo Think T.** in the Echo Trainer gave you its thinking time twice: once after the prompt, as intended, and then again after your answer, before the next prompt. Answer quickly, and the Morserino still waited out the rest of the think time before sending the next word — with a long setting, many seconds of silence after every answer. Fixed — the think time is now only a grace period for starting your answer; once you have answered, the next prompt follows just as promptly as with the setting at 0.
* In the Koch Trainer menu, **Preview Char** could only be reached turning the ENCODER one way. Coming from **Learn New Chr** you landed on it, but stepping back from **CW Generator** jumped straight over it to **Learn New Chr**. Fixed. Thanks to Christian, OE1CKO, who found and fixed this, and whose check of every menu link in every firmware variant now runs automatically, so this kind of slip cannot come back unnoticed.
* Coming back from the preferences into the **Echo Trainer** (and into the Koch Trainer's echo modes) left the Morserino unresponsive for five seconds: a touch of the paddle did not resume the exercise, and FN and the ENCODER appeared dead as well, because the top line was showing a result („0 errs (0 wds)") instead of the speed. Leaving the preferences was being treated as the end of a set of words — which is when that result is shown, and held for five seconds so you can read it — although nothing had finished. Fixed: leaving the preferences now simply pauses, with the „continue with paddle" prompt, and the paddle carries on at once.
* M32 Pocket only: the click you hear when turning the ENCODER sometimes had a short crackle in it, through headphones just as through the loudspeaker. The click is made of two very short tones, and the second one was started while the first was still fading out, which cut the sound to silence for an instant; how audible that was depended on the exact moment, so it came and went from one click to the next. Fixed — the second tone now waits until the first has faded out completely. The click is also a little quieter than before: its higher tone lies close to the resonance of the small loudspeaker, which could make it rattle at higher **Tone Volume** settings. Thanks to Noe Gonzalez and Travis Howse, who reported it and sent the recordings that pinned it down.
* In the Echo Trainer, a word with four or more e's in a row could never be answered correctly: the fourth e you keyed was taken as the error sign („eeee" wipes what you have entered so far) and cleared your answer. This showed up most with a **Practice Set** of just „e". Fixed — as long as the e's you key still match the word, they count as letters. Thanks to Christian, OE1CKO.


### CHANGES V. 9.0

#### New Features:
* A single firmware installer for every Morserino, at [https://www.morserino.info/install.html](https://www.morserino.info/install.html). It asks the processor in your device which Morserino it is, so you no longer have to know whether to start on the page for the classic M32 or the one for the M32 Pocket - there is only one page now. It also tells you which firmware version is currently on the device before you install anything, and lets you choose whether your settings are kept or erased. The two previous installer pages forward to it, so existing bookmarks keep working.
* M32 Pocket only: the installer can now also install the **Accessibility Edition**, which speaks the menus and settings aloud for blind and partially sighted operators (the games are not included in it). Standard and Accessibility Edition are offered for the same device and you can move between them at any time; your settings are kept.
* M32 Pocket, Accessibility Edition only: the device now tells you when something is wrong with its voice clips, instead of simply staying quiet about it. The clips are stored separately from the program, so re-installing the program on its own - or an installation that is interrupted part-way - can leave a Morserino that runs perfectly well but has nothing left to speak with, or only the clips of an older version. Either way you now hear four pairs of alternating high and low tones on switching on, and the screen says which it is: „No voice clips!“ (nothing there, the device stays silent) or „Wrong voice pack!“ (clips from another version - it goes on speaking, but whatever was added or reworded since those clips were made stays silent). Running the installer again puts it right. The warning is deliberately neither speech nor Morse code: it has to work when speech is exactly what is missing, and it must not assume you can already read Morse.
* There are now three versions of the user manual, each in two languages (English and German): one for the "classic" Morserino-32 (1st and 2nd edition), one for M32 Pocket, and one for the Accessibility Edition of the M32 Pocket. Each variant leaves out the parts that are not relevant for that particular hardware/firmware. 
* The new firmware update utility and the configuration utility now provide links to the respective version of the user manual.
* Extended BLE features. Apart from BLE Keyboard output, there is now also the capability of using BLE for the serial protocol. This means utilities can be written (or ported) to use cable-less connectivity, also to portable devices like phones or tablets.
* M32 Pocket only: It is now possible to set the time constant for the Blackman-Harris tone shaping, which is responsible for the „softness“ of CW Audio (tone without clicks). The default is 5 ms, you can change that between 1 and 9 ms (1ms is rather hard, with clicks, while 9ms is definitely too long for high speed CW).
* M32Pocket only: When you practice with the Koch trainer, the M32Pocket will record statistics about performance; these can either be looked at through the Configuration Tool, or via the M32’s built in web server, so you can use a browser to view the statistics.
* M32Pocket only: after a firmware install with the erase option (or a firmware install to a completely new device), it took up to 10 seconds until something was visible on the screen, while the non-volatile file system was being prepared. To avoid panic, a modified splash with some informative message is being displayed now in such cases.
* M32Pocket only: a new preference **Font Size** lets you switch the scrolling display area between the normal text size and a smaller one, which fits more characters per line and shows five lines instead of four. Handy at higher speeds or with longer words, when you want to see more of what has just been sent.
* The serial protocol used by the Configuration Tool and other utilities has been extended to **version 1.4**. A connected program can now read the full details of all preferences in a handful of requests instead of one request per preference, ask the device which of the optional commands it actually supports (instead of trying them out to find out), and read or clear the stored game scores. Everything from version 1.3 keeps working unchanged, so programs written for it need no adaptation. The protocol is described in the separate *M32 Protocol* document.
* The Configuration Tool's Preferences tab now shows the **default value** of every setting, next to the setting itself, and marks the ones you have changed away from it — one click on the marked value puts that single setting back to its default, without touching anything else. Useful after a spell of experimenting, when you want to know what a setting started out as but do not want to reset the whole device. The Morserino reports its defaults over the serial protocol from this version on; connected to older firmware the Tool simply leaves the column out.
* M32 Pocket only: the Configuration Tool now shows the **game scores** stored on your device - the high score tables of all games, and whether Radio Cave has a saved game - on the User Identity tab, next to the call sign and name they were played under. A button there clears them all, doing the same as „Reset Scores“ in the preferences menu on the device.
* The Koch Trainer has a new entry, **Preview Char**, next to **Learn New Chr**. It opens a list of every character of your Koch course — in the order you learn them — and then plays the one you pick, over and over, exactly the way Learn New Chr does. Useful for going back to a character that never quite stuck, or for hearing what is still ahead of you. While it is playing, the FN button has a third position beyond speed and volume: with the ENCODER set to „character“ you can step through the whole course by ear, without going back to the list, and the top line shows which lesson and character you are on. Thanks to Christian, OE1CKO.
* A new preference **Boost Practice** makes the characters of your **Practice Set** turn up more often — Moderate or Strong — instead of your only being able to drill them on their own. It applies to the Random Characters exercises of CW Generator and Echo Trainer, and to the Koch Trainer's own character generation. It never introduces a character the exercise would not have produced anyway: it only shifts the odds within whatever you already have selected, so a Practice Set digit has no effect while you are practising letters only. Off by default. The **Practice Set** picker itself now sits directly next to it in the preferences of the CW Generator, the Echo Trainer and the Koch Trainer, so you can choose the characters and decide how hard to push them in one place, instead of having to go to the top-level **Set Preferences** for the one and back for the other. Thanks to Christian, OE1CKO.
* A new preference **Echo Think T.** gives you thinking time in the Echo Trainer: after the prompt, the Morserino waits a further 0 to 20 seconds before it starts expecting your answer. This is meant for head copy — hearing a whole call sign or word and putting it together in your head before you touch the paddle. Until now the only way to buy that time was to slow the prompt down or to widen the character and word spacing, and both of those change the exercise itself, on the whole device rather than only in the Echo Trainer. The number you set is the number of seconds waited; 0, the default, leaves the Echo Trainer exactly as it was. Nothing else changes: as soon as you start keying, your answer is judged the moment you finish it, as before. The idea and the original implementation are Ian Gilchrist's, VK1HF, who built it for his own head-copy practice; thanks to him, and to Christian, OE1CKO, who reworked it.

#### Feature Modifications:
* The installer now works in **Firefox** as well (from version 151, which added support for the Webserial API), alongside Chrome, Edge and Opera. Safari still does not support it.
* Custom Characters is now working like any other built-in Koch order, you can use select lesson, learn new character and the other Koch modes in the same way as with the built-in Koch sequences.
* There is a new feature called „Practice Sets“ that takes the place of the previous Custom character sets, which allows you to train a subset of individual characters which you pick directly on the device and then you can use them for CW generator or Echo Trainer.
* On the display, words are not broken up at the end of a line, but starting at a new line whenever the word length is known in advance (all CW generator modes, and Trx modes like LoRa or WiFi Trx), and the word would not fit into the current line.
* „Select Lesson“ now also shows the total # of characters in the selected Koch sequence.
* A few more cosmetic display output fixes.
* The Configuration Tool's Preferences tab now loads in a fraction of the time it used to, because it reads the preferences in a few requests instead of one per preference. The difference is most noticeable over Bluetooth.
* M32 Pocket only: all sound is cleaner. The audio chip's internal gain was set so high that every tone was being clipped inside the chip, before it ever reached the volume control - audible as a harsh, buzzy tone that no Tone Volume setting could cure. The CW sidetone, the spoken menus of the Accessibility Edition and your own uploaded success/error sounds are now all reproduced undistorted. Two things follow from this that you will notice: the sidetone is a clean sine now instead of the harmonically rich sound it was, which on the small built-in loudspeaker can seem slightly less penetrating even though it is not quieter; and sounds you uploaded yourself will be quieter than before, because they are no longer being distorted (see the note in the Echo Trainer section of the manual). Loudspeaker and headphone levels have been rebalanced against each other. Thanks to Christian, OE1CKO, for finding this.
* M32 Pocket only: the two signals that tell you whether your answer was right or wrong - in the Echo Trainer, and in the games - have been reworked. After the clipping fix above they had become much too quiet on the small built-in loudspeaker, having unintentionally been relying on the distortion for their carrying power. They are now built from a full set of harmonics rather than a plain tone, which that loudspeaker reproduces far better: the acknowledgement is bright and trumpet-like, the error signal darker, more like a bassoon. Both are clearly audible again while sitting a little below the volume of the Morse code itself, whatever Tone Volume you have set - they are meant to inform you, not to startle you. The error signal also falls in pitch, the way it always has on the classic Morserino, instead of rising like the acknowledgement; a rising "error" had crept into the M32 Pocket version by mistake. If you would rather have something else entirely, both signals can still be replaced by MP3 files of your own (see the note in the Echo Trainer section of the manual).
* M32 Pocket only: the volume steps for the built-in loudspeaker have been redistributed. A small loudspeaker needs considerably more drive than headphones before it produces anything audible, so with the now undistorted tone the lowest few settings had become inaudible and that part of the range was simply wasted. The steps are now smaller and span a narrower range, so every setting from 1 upwards does something. The maximum is unchanged - but because the steps in between are smaller, your usual setting will now be at a different number than before. Headphones are unaffected and keep their almost-silent lowest setting; they are, however, about 3 dB quieter at maximum, which was too loud.
* A Bluetooth (BLE Serial) connection now has to be allowed on the Morserino itself. When an app asks for a session, the device shows „Allow connect?“ and waits for you to press FN - a USB cable has to be plugged in by someone standing next to your device, while anything within radio range can connect over Bluetooth, so the Morserino asks before it hands over control. You are only asked in the main menu (in a training mode the request is refused without interrupting you), an app that reconnects within a minute is let straight back in, and while a session is open a small Bluetooth symbol in the top line shows that something is connected.
* The **Practice Set** picker is now reachable from the preferences of the CW Generator, the Echo Trainer and the Koch Trainer, and not only from the top-level **Set Preferences** — it sits next to the new **Boost Practice** setting that acts on it.
* The **VK/ZL** setting of **Calls Region** now generates call signs that look like the ones you actually hear on the air down there. It used to pick the call area at random, which made VK8 (the Northern Territory, about a quarter of a million people) as likely as VK2 (New South Wales, over eight million); the areas are now weighted by population, and roughly one call in six is a ZL rather than a VK. Suffixes are two or three letters, as they are in practice. **Calls Region** was also missing from the manual entirely — it has been there since V8.1 — and is now described in both languages. Thanks to Ian Gilchrist, VK1HF, whose setting this is and who worked out the weighting.

#### Bug Fixes:
* M32 Pocket only: the firmware installer left the previous edition's file system behind when you switched between the Standard and the Accessibility Edition. The two editions divide the internal memory differently and their file systems overlap, so up to 3.6 MB of the old one survived untouched - invisible while the new edition ran, but able to come back to life later and make an Accessibility Edition speak from voice clips it was never built for. The installer now clears that space whenever the edition changes. Your settings, snapshots and scores are unaffected; they are stored elsewhere.
* M32 Pocket only: headphones plugged in while the Morserino was running were often not noticed, so the sound kept coming from the loudspeaker until you unplugged them and plugged them in again. Headphones already in the socket when you switched on were always detected correctly. Which headphones were affected looked random, but it actually depended on how their plug bounced in the socket while being inserted. Fixed.
* M32 Pocket only: several faults on the line-out and headphone outputs. With a line-out setting selected, only the left channel was really switched to line-out - the right one carried on working as a headphone output. The line-out level also depended on whether headphones had happened to be plugged in earlier in the same session. And once any line-out setting had been used, headphones went on being driven in line-out mode until the next restart, which made them sound dull and mushy, most noticeably at lower volume settings. All fixed. One of these was a wrong bit in the codec library - thanks to Harald Klein, the library's author, for merging the fix and releasing it the same day.
* M32 Pocket only: There was a bug in Morse Invaders - even when you started a game with a level higher than 1, the speed was initially like Level 1, and only after going into the next level, the speed was the expected one. Fixed.
* The Configuration Tool could be thrown off by a curly brace („{“ or „}“) inside one of your own texts - a CW memory, a WiFi network name, or your operator name - which cut the device's answer short and then garbled the one after it. Fixed (the file manager had the same problem and is fixed as well).
* When the M32 answered the Configuration Tool with an error, the tool ignored it silently and simply showed nothing, leaving you to guess what had gone wrong. It now tells you what the device said.
* The **Ultimatic** keyer mode did not do everything an Ultimatic is supposed to do. With both paddles held down, briefly releasing one of them and closing it again (a „flick“) should hand control back to that paddle - the classic Ultimatic „sequence seizure“ described when the mode was first published in QST in 1955. The Morserino only did this for the paddle you squeezed in second; a flick of the paddle that had started the character was ignored, and it just kept sending the other one's element. Now either paddle can seize control back, at any point in a character. Ordinary squeezing is unchanged. Thanks to Paweł, SP5DNA, for spotting this and for going back to the original 1955 description to pin it down.
* **Ultimatic** again, from the same source: the mode used to borrow the Iambic-B timing machinery, and that caused two further faults. A quick tap of the second paddle was thrown away entirely if it fell in the first part of the element in progress, so a deliberate squeeze simply did not appear; and letting go of both paddles at certain moments spliced in a dah that you never asked for - which sounded random, because whether you hit it depended on your release to within a few hundredths of a second. Ultimatic now keeps its own memory of the paddles, as the 1955 design describes: any closure of a paddle, however brief and wherever it falls, is guaranteed to produce its element, and nothing is sent that you are no longer asking for. The **CurtisB DahT%**, **CurtisB DitT%** and **Latency** settings no longer have any effect in Ultimatic - the mode has its own way of reading the paddles and does not need them; contact bounce is dealt with internally. Iambic A, Iambic B and Non-Squeeze are completely unaffected. Again found and precisely analysed by Paweł, SP5DNA, who also went on to test the fix at 40 WpM and noticed that a high Latency setting was still swallowing the occasional deliberate paddle tap - which is why Latency is now out of the picture in Ultimatic altogether.
* When you train with a **Custom Character Set**, the Koch lesson was ignored by the word-based modes: **English Words**, **CW Abbrevs** and **Mixed** drew on the whole English word list regardless of the lesson you had set - and in fact regardless of your custom set - so you could be given words full of characters you had never asked to learn. Select Lesson, Learn New Character and the random-character modes were correct all along. At lesson N you now only get words and abbreviations that can be built from the first N characters of your set. Thanks to Christian, OE1CKO, for finding this and fixing it.
* Setting the Koch lesson from the Configuration Tool (or any other program using the serial protocol) did not really take effect: the trainer went on using the previous lesson's words until you next opened the preferences menu on the device, and the new lesson was forgotten again at the next switch-on. Built-in Koch sequences were affected just as much as custom ones. Fixed.

* The Configuration Tool marked the wrong characters as learned when **Koch Sequence** was set to **LICW Carousel** with one of the **BC2** entry points: the 18 characters of the Basic Course 1 core were missing from the display altogether, and among those shown, characters you had not reached yet were shown as already learned. The Morserino was only reporting part of the sequence to the tool. Fixed - the whole sequence is reported now. The other Koch sequences were never affected.

* M32 Pocket only: the Configuration Tool (and any other program using the serial protocol over USB) could hang waiting for an answer that the Morserino had already prepared but not yet sent - it went out only when the next command arrived. A program that gave up waiting then read that late answer as the reply to its following command, so everything after it was one step out of line. This was intermittent and had been there since the M32 Pocket's first firmware; the Configuration Tool hid most of it by quietly ignoring the missing answer. Fixed - replies are now sent as soon as the command has been dealt with.
* The Configuration Tool's Files tab showed only the first 30 or so files on the device - the last of them with a size of „NaN KB“ - and the used/free figures at the bottom were missing altogether. The Morserino was assembling that listing in a buffer of fixed size and simply stopped when it was full, without a word about it. Fixed - the listing is now sent in pieces and is complete however many files there are, and it no longer arrives torn over a Bluetooth connection either. Two things in the tool go with it: on the Accessibility Edition, where a complete listing runs to some 500 files, the voice clips are now folded away behind a switch (off by default) so that your own files are not lost among them; and the Device Information panel tells you which edition the connected device is running, Standard or Accessibility - nothing else on the screen could distinguish the two.
* M32 Pocket only: with no cable plugged in - the normal case over Bluetooth - the Configuration Tool reported the power state as „USB - charging“, which was neither true nor useful. Fixed - the Morserino now reports „battery“ when it is running on its own cell, and the tool shows the battery voltage in exactly that case (with a supply connected the voltage sits near 4.2 V straight away and says nothing about the state of charge). The classic M32 is unchanged here: it has no power-good signal and so genuinely cannot tell the two situations apart.
* „Cancel“ in the firmware installer did not really cancel. The Morserino was left sitting in the processor's built-in update mode with a dark screen, doing nothing, until it was unplugged and connected again - which is precisely the confusion Cancel is there to avoid. Fixed - Cancel, and „Install something else“ with it, now restarts the device into the firmware it already has. Two related things: the line telling you what is installed at the moment now names the edition (Standard or Accessibility) as well as the version, and the manual explains why the screen goes dark as soon as the browser connects - at that point no firmware is running at all, only the update mode built into the processor.
* The FN button and the ENCODER knob were dead for about a second between repetitions in the Echo Trainer, in Koch **Learn New Chr** and in the Koch Echo modes — nearly two seconds at slow speeds. A press that began and ended inside that gap was lost altogether, and one still held when the gap ended was acted on late, so the buttons felt unreliable rather than merely slow. The Morserino was sitting out the pause around the OK/ERR verdict without looking at anything else; it now keeps watching the controls while it waits. The pauses themselves are unchanged, so nothing sounds different.
* Selecting **Custom Chars** in **Koch Sequence** a second time could come back with an empty character set, even though your `player.txt` was perfectly fine. Three separate readers of that file shared one "have we just run past the end" marker between them, and if the File Player happened to have stopped exactly at the end, the scan for the custom characters saw that marker on its very first read and gave up immediately. The same re-selection also threw away the File Player's saved reading position — permanently, since that position is written to memory when you leave the preferences — so the next time you opened the File Player it started again from the first word. Both fixed. Thanks to Christian, OE1CKO, for finding these and for the fixes.
* Changing speed or volume while the CW Generator or the Echo Trainer was paused left the top line garbled, e.g. `Con(15)60wWpM paddle`. Writing a small field like the speed only ever repainted its own few characters, so the rest of the wider "Continue with paddle" message stayed behind it. The whole line is now repainted in that situation. And because that clears the message — leaving nothing on screen to say the device is paused — the prompt now comes back on its own after ten quiet seconds. Thanks to Christian, OE1CKO.
* Scrolling onto **Custom Chars** with nothing to load briefly showed "No custom set" and then jumped to the next sequence, leaving a stray character from the previously shown option next to the message. The stray character is gone, and the jump is no longer silent: the Morserino falls back to the **M32** sequence — it will not leave the menu claiming Custom Chars while it is really sending something else — and now says which sequence it fell back to, long enough to read. The Accessibility Edition speaks both messages, where before it said nothing at all and then simply announced the new value. Thanks to Christian, OE1CKO.
* Leaving the preferences with a long press of the ENCODER knob also threw you out of whatever you had been doing. Open the preferences from the CW Generator, change a setting, long-press to leave — and instead of returning to the CW Generator you were back at the top menu, with the mode gone. The long press was being counted twice: once to close the preferences, and then again, a fraction of a second later, by the mode underneath, which reads that same gesture as "leave this mode". Fixed. Thanks to Christian, OE1CKO.
* The same double-counted long press in two more places. Leaving a mode with a long press of the ENCODER knob could land you several menu levels above the mode you had left, instead of on it; and a long press inside the menu itself sometimes climbed two levels rather than one, so that from Koch Trainer::CW Generator::Random you arrived at Koch Trainer. Both fixed. Thanks to Christian, OE1CKO.
* Opening the preferences from a running mode with a double click and leaving them again left the scrolling part of the screen empty — only the top line came back. What had been there reappeared only when you resumed with the paddle, and then briefly alongside the new output. The screen was being cleared without anything painting back the lines the Morserino still had in its scrollback. Fixed. Thanks to Christian, OE1CKO.
* The Morserino seemed to freeze for five seconds at the end of a set of words in the Echo Trainer. With **Max # of Words** set to a number rather than *Unlimited*, the M32 closes each set by sending „+“ — the prosign <ar>, „end of message“ — and then shows how many errors you made; for those five seconds it stopped looking at its buttons altogether. FN and the ENCODER were dead, and a press that both began and ended within that time was lost completely, so it felt as though the device had stopped rather than merely paused. The pause itself is unchanged, since it is there to give you time to read the result, but the controls work throughout it now. Thanks to Rodjo, HB9FUR, who ran into this and asked whether the „+“ was a setting he had overlooked — it was (that is **Max # of Words** doing its job), but the frozen five seconds next to it was not.
* M32 Pocket only: the German umlauts were drawn as an empty rectangle in the scrolling display area whenever **Font Size** was set to **Small**. They come up more often than you might expect: „.-.-“ is a perfectly good **ä**, and it is exactly what you get when you key „+“ („.-.-.“) one element short, so anyone practising prosigns in the Echo Trainer meets it sooner or later — and a rectangle tells you nothing about what you actually sent. The characters were never missing from the font: the small font had been restricted to plain ASCII to keep the lines tight enough to fit five of them on the screen, and anything outside that range was drawn as a placeholder box. It now covers the umlauts — and the „(c)“ of the start-up screen, which had been disappearing the same way — and still shows five lines. **Normal** was never affected. Along with it: with **Output Case** set to UPPER the umlauts stayed lower case while every letter around them was capitalised; ä ö ü now become Ä Ö Ü as they should.


### CHANGES V. 8.2

#### New Features:
* M32 Pocket only: Two more games, both playable as single and multi player games: Trailblazer and Fox Hunt (both inspired by ideas of Theresa, DC1TH, who made similar Morse code games for Android phones - special thanks to her for letting me steal her ideas!). Follow the path through a maze, visually in the one game and hearing the Morse code in the other - both games acknowledge your current Koch lesson settings.
* M32 Pocket only: And one more game, Memory Chain. The device adds one character per round to a growing chain, and you have to key the whole chain from memory every time - it is never replayed for you. In Characters mode the chain grows out of your current Koch lesson, and one error per round is forgiven; in Call Signs mode a single call sign is the chain, revealed letter by letter, and the first mistake ends the game. The new character of each round is either shown on the display or sounded in Morse code - the latter is the harder and the more useful practice.
* M32 Pocket only - experimental at the moment: A Hardware Config. option to use the paddle connector on the PCB (normally used to connect the Pocket’s capacitive touch paddles) for mechanical keys / paddles) - useful if you want to integrate a mechanical key into a case with the M32 Pocket. This can be reached via the „Hardware Config“ menu.

#### Feature Modifications:
* Several improvements of the QSO Bot behaviour, including a new preference (difficulty level). Provides for more varied and more realistic QSOs. QSO partners may now have a different speed than you…
* Custom character sets now behave the same as the built-in Koch character sequences - you can select Koch lesson for example, and this will be homoured for the other Koch methods.

#### Bug Fixes:
* There was a serious problem with storing snapshots, resulting in zero free NVS space, so that after a while snapshots would not be stored correctly. Fixed. Snapshots are now stored in a more memory saving manner, and at first boot after update the will be converted from the existing format into the new one. This happens only once and may take a few seconds when you currently have stored a few snapshots.
* Under certain co0ndition the Preferences menu did not show all preferences. Fixed.
* Audio volume was not properly restored after reboot. Fixed.
* There was a bug in the implementation of the serial protocol, and the menu list sent was truncated because of it. Fixed.
* The Bluetooth keyboard worked exactly once per boot. After the first keyer session, returning to the menu showed "Stop BT Kbd" and any later keyer entry silently never brought the keyboard back. Fixed.
* QSO Bot did not allow call signs with an initial letter K. Fixed.
* QSO Bot did not recognise calls with a prefix starting with a digit (e.g. 2E0XY). Fixed.


### CHANGES V. 8.1

#### New Features:
* The transceiver modes have been extended by a QSO Bot mode; Contest, SOTA/POTA and standard QSOs can be trained. For now this has to be considered experimental, it probably needs a lot of improvement.
* M32Pocket only: Added another game: Morsel. Loosely based on Wordle and Morsle, it is a word guessing game that gives clues in high speed morse, getting slower over time if you guessed wrong. Goal is to find the right word as quickly as possible. Can be played as single-user or multi-player game.

#### Feature Modifications:
* For use as a Bluetooth Keyboard, there is a new setting in Preferences: BLT <AR>, with options „+“ and „Linefeed“. This handles how the <ar> pro Sign is handled: either a the character ‚+‘, or as a linefeed (soft return).
* Added „VK/ZL“ as another call region setting to allow VK and ZL users to train for their local call signs only.
* USB Serial protocol: a few clarifications in the protocol document.
* USB Serial protocol - resetting preferences to default values requires a re-start when done through this protocol.
* USB Serial protocol: device now also reports the build date of the firmware, in addition to the version  number.
* M32Pocket only: Fight the Pileup game has been reworked to be played also as a multi-user game.
* M32Pocket only: a fancier splash screen and more colours throughout ;-)

#### Bug Fixes:
* Serial protocol: The firmware version and the battery status were
*  not reported correctly. Fixed.
* M32Pocket only: There was a bug in the multi-part file player code, which prevented that the device correctly re-started where you had stopped playing a part. Fixed.
* M32Pocket only: Morse invaders: character chosen randomly was not chosen fairly. The distribution is now better.
* M32Pocket only: Sorted some heap memory issues that prevented the implementation of multi-user games.
* M32Pocket only: there was an irritating flicker at boot-up. Fixed.
* Some minor nuisances and inconsistencies in the user interface have been fixed.


### Changes V. 8.0

#### New Features:
* File Player can do multi-part files now (a poor man’s way of supporting several files ;-) - see the user manual how multi-part files are defined and created. If an uploaded text file is recognised as multipart, you will be asked which part you want to use when you start file player. A file can have up to 16 parts.
* For M32Pocket only: There is now a new „Games“ menu. Currently there are three games included: „Morse Invaders“. „Fight the Pileup“ (currently just an incomplete draft, and in single user mode only; this is expected to be a multi-user game), and „Radio Cave“, a text based adventure game inspired by „Colossal Cave“, but with a radio based theme. 

#### Feature Modifications:
* Added a number of commands to the serial protocol to enable a simple file manager for SPIFFS (you need some javascript on the browser side to make use of it - on Github, under Software/Utilities you can find an html file to use in any  browser that supports web serial and which implements the browser side of the file manager.
* The generation of random calls has been improved, to generate more realistic call signs. There are also two new preferences for that, one to select either a single continent, or all, the other to restrict the selection to the more frequent prefixes, or to all.
* In Echo Trainer modes you can now set a limit (in 5 wpm increments) in the preferences menu for the speed of your response; so even if the prompt is set to a faster speed, your response is expected at the capped speed. This also works when you set Adaptive Speed to ON - the prompt will get faster and faster with correct answers, but your response speed will be capped (useful to train copying at higher speed, even when you are not capable to match that speed when you are keying).
* Before you can delete a snapshot, you have to confirm that in a dialog, in order to prevent involuntary deletions.
* The Serial protocol has been extended, and is now at version 1.3, allowing even more configuration and control via a connected computer. 
* For M32Pocket only: the scrolling text areas has now four lines, so we make better use of the screen estate.
* For M32 Pocket only: Improved battery voltage measurement and display (a battery icon which indicates battery status is now visible in the upper right corner whenever you are in main or preferences menu).

#### Bug Fixes:
* After using Bluetooth keyboard, a re-boot had ben forced - the reason was that the Bluetooth heap memory was not completely cleared, and so prevented the use of WiFi. This has been fixed now, and so no re-start is necessary after Bluetooth use.
* Fixed a bug in the JSON implementation of the Get file/text command: this did not escape special characters like newlines, and hence created invalid JSON responses.
* M32Pocket only: fixed a scrolling bug where a character would be scrolled to a line below the bottom line.

#### Other Changes:
* A lot of code clean-up, Main target was to improve heap handling (less heap usage and churning), in order to improve efficiency and stability. The introduction of games for the M32Pocket introduced more memory-based challenges that needed a fix.

#### Notes:
* As far as possible, new features and feature improvements are being brought also to older Morserino generations, and  code clean-up is of benefit for them, too, and results in better stability. But some new features are only made possible with the new and much more capable hardware of the M32Pocket, this is particularly true for the games.
* The code clean-up, bug hunting and designing as well as programming of the games would have been nearly impossible without the assistance of AI, namely Claude by Anthropic.

### Changes V.7.1

#### Feature Modifications:

* In WiFi Select, the selection starts now with the currently selected network, so you can use this to check what is currently selected. If you are happy with the selection just exit the function with a long press of the encoder knob.
* The way headphone / line-out detection was set up for the M32 Pocket did not work correctly (based on wrong assumptions on my side). There is now an additional preference (for the M32 Pocket only), called Headphone Output, with the following options: „Phones“ (= default; speaker will be muted), „line-out“ (fixed volume on line-out, speaker not muted), „l-o: Var. Vol.“ (like line-out, but with variable volume), and „l-o: Lsp Muted“ (like line-out, but with loudspeaker muted). 
**Warning: Never plug in headphones when you are using one of the line-out options - as output might be at full volume, this could damage your hearing and/or your headphones!**

#### Bug Fixes:
* The dit/dah length for non-PWM audio (i.e. M32 Pocket) wa off by 6 ms. Fixed (thanks Hari, OE6HKE).
* M32Pocket: The sensitivity of the touch paddles at start was too low to detect a touch at power up, so it was not possible to enter the hardware config menu with touch paddles. Fixed.
* The option „Serial Output“ was not properly stored when changed. Fixed (This bug might actually have created corruption of permanent memories in certain cases - if you observe strange behaviour, update with the -erase option!)



### Changes V.7.0

#### Bug Fixes
* As of V6, due to a change in the underlying libraries, the audio CW decoder stopped working. Fixed.
* In CW Decoder mode, the top line was showing the CW Keyer mode, which of course is nonsense in decoder mode. This has been fixed, and is showing now a „d“ (for decoding) in its place.

#### New Feature(s)
* ESPNOW: as a WiFi option (you choose it through the menu WiFi functions / Select WiFi) to use the espnow Wifi protocol, allowing peer to peer communication without an access point.

 When used for "WiFi Transceiver" this is being used, creating a similar functionality like "Lora Transceiver".
* Option to output characters in UPPER CASE.
*  Bluetooth keyboard  output with various options (e.g. VBand support) - there is apreference for selecting this.
* You can rain now with 5000 English words, weighted for frequency of occurrence.
* Option to flip the display (useful for left-handed usewof M32Pocket; to be found in Hardware Config).
* Option to reset most preferences to their default value (to be found in Hardware Config).
* For M32 Pocket only: As the Pocket has a color TFT display, color „themes“ have been included, for some nice combinations of foreground and background colors (to be found in preferences).

#### Feature Modifications
* The Preference „Send with LoRa“ is now called „Generator TX“
* The decoder now respects the setting of „Interword Space“ when it decides when to insert a blank after a word.
* Instead of the <err> code (8 dits) you can also use „e e e e“ as a code for input error in Echo Trainer.


### Changes V.6.0

#### Bug Fixes
* There were some parsing errors in the M32 protocol Handel for storing and showing CW memories. Fixed.
* Dits and dahs were 6ms too long (that bug was introduced in 5.1.x). Fixed.

#### Feature Modifications
* Perhaps the most significant change is that - as a result of moving to a more up-to-date platform - firmware update via the browser based method is now working without any strange side-effects!
* Improved Echo Trainer timings: the setting of inter-character space had not been considered when calculating the maximum waiting time for a response, or between characters of the response. This has been improved now.
* Ultimatic mode did not have a memory (remembering the opposite entry while the original is still activated); this has been changed (and reacts similar to the Iambic B timing, i.e. you can also modify the timing by modifying the parameters ‚CurtisB DahT%‘ and ‚CurtisB DitT%’.

#### Other Changes (no functional impact)
* Changed IDE from Arduino to PlatformIO (thanks Hari, OE6HKE, for his help; Framework is still Arduino, and the main file still called .ino, so compilation using Arduino IDE will still work).
* This included changing words and abbreviations from being represented as String objects to arrays, solving a segment size problem that occurred in the PlatformIO IDE.
* Replaced the home-brewed encoder interrupt routine with a standard library, so this should be more stable and have less missing steps (the existing routines worked ok, but there were more missed steps when compiled in notes PlatformIO IDE).


### Changes V.5.1.3

#### Bug Fixes:
* When the loudspeaker / headphones volume was turned down to zero, the line-out audio was also switched off. Fixed.
* When the paramater „Latency“ was set to zero, the Morserino would hang. Fixed.

### Changes V.5.1.2

#### Feature Modifications:
* The timings of echo trainer were still not good enough for very huge settings of inter-word space (you might want these setting to be huge if you want more grace time after the prompt). These have been modified now and should hopefully turn out to be reasonable.
* In echo trainer mode, entering an 'error' character (7 or more dits) would just delete the last character you had entered (like a backspace). This has been changed now to a complete reset of the word. So after you realize you made a mistake, send the 7 or more dits, and then immediately start keyeing the word from the beginning.
* The nomenclature of the pitches that can be selected has been changed. Besides the values in Hz, there were the names of the nearest equivalent musical tones given, but (inconsistently) in the German nomenclature (e.g. a2 for 880Hz). This has been changed to the names common in English (A5 with this example of 880Hz).

#### Bug Fixes:
* The pitches of the side tone did not correspond to the pitches shown in the parameter menu (caused by an index error in an array), and were one step too low. Fixed.
* When connecting a straight key with a two-pole plug to the Morserino, it would always go into „Hardware Config“ at start-up (because the 2-pole plug creates a short for the 3-pole jack ring). Fixed.
* When the option „Keyer&Gen.&RX“ was selected for the parameter „Key ext TX“, the Morserino would not key a transmitter in mode „Transceiver / iCW/Ext Trx“. Fixed.


### Changes V.5.1.1

#### Feature Modifications
* CW Academy has changed the order of characters in their course. This has been taken into account in Morserino’s CWA character sequence.

#### Bug Fixes:
* When using the CW memory, the automatic playing of the memory could only be stopped when using an iambic mode, but you could not stop it when using a straight key. Fixed.
* When an IP address with 4 times 3 digits was displayed, the last digit was not completely visible on screen (because the font was too big for 15 chars on a line). Fixed (using a smaller font).
* When storing snapshots, already used snapshot locations should have been shown in bold face, but this was not the case. Fixed.


### Changes V.5.1

#### Feature Modifications / Improvements
* When selecting a WiFi setting, the peer IP name is displayed together with the SSID.
* In LoRa transceiver mode, sometimes spurious characters are received as a result of local ambient noise. Packet headers are now checked for the correct protocol version etc, which should make this a rather rare occurrence.
* Into the list of common amateur radio abbreviations, „QSZ“ („Send each word or group twice“) and „QAZ“ („Closing because of thunderstorm“) have been included.
* There is a new algorithm for calculating the  waiting time in Echo trainer; especially with very long inter-word spacing that was insanely long, more or less unusable. While it is still to some degree depending on inter-character and inter-word spacing, the differences are not so big anymore.
* The user manual now contains an appendix with all CW abbreviations used by the Morserino-32.

#### Bug Fixes:
* A pause was not played correctly when using the M32Protocol command „put cw/play/…“ or „put cw/repeat/…“. Fixed.
* When he file player reassumed playing after being stopped, it missed a word of the text (the fix in 5.0.2 fixed only part of it). Fixed (hopefully for good).
* The last characters in the CWOps Academy character sequence were in the wrong order. Fixed.


#### New Feature(s)
* Implementation of a memory keyer: 8 memory slots (with max. 47 characters per slot) can be stored permanently (but you need a computer program that implements the serial protocol in order to define these memories). But once defined, you can recall these memories also stand-alone within keyer mode (or within mode iCW/Ext Trx). Memory slots 1 and 2 will be played in a loop (until stopped by touching the paddle or key), e.g. useful for a CQ loop, the other 6 slots play just once when activated.

	For this feature there are new commands in the serial protocol:
    * PUT cw/store/<n>/<content> : store <content> in permanent memory number <n> (n is 1 .. 8); if content is an empty string, this memory is deleted. <content> can be normal Morse code characters, pro signs, e.g. <bk>, and also [p] or  \p for a pause
    * PUT cw/recall/<n>: generate morse code from the content in memory number <n>; if <n> is 1 or 2, do this until stopped by touching a paddle, or by the PUT cw/stop command
    * GET cw/memories : get a list of memory numbers that have some content stored; example:  get cw/memories -> {„CW Memories":{"cw memories in use":[1,3,4]}}
    * GET cw/memory/<n> : get contents of memory number <n>; example:  get cw/memory/1 -> {"CW Memory":{"number":1,"content":"cq cq cq de oe1wkl oe1wkl [p]"}}

	In Keyer mode (or within mode iCW/Ext Trx) you can recall a memory by pressing the black encoder knob quickly once, and then select by rotating the encoder the memory you want to be „played“
	- the number (and beginning of content) are shown in the top display line. You start the generation of content by clicking again with the encoder knob
	(if EXIT is shown and you press the encoder, you leave without anything being generated). Here also memories 1 and 2 are played continuously, until interrupted by manual entry.

### Changes V.5.0.3

#### Bug fixes:
* There was a problem introduced with the last bug fix regarding File Player, so that after uploading a new file, the file player would not start, and the M32 would not react to anything. Fixed.
* As of version 5.0, a bug had been introduced that affected WiFi and LoRa transceiver modes: if an undecodable or unrecognized character was received, a series of spurious dits and dahs were generated. Fixed.

### Changes V.5.0.2

#### Bug fixes:
* In V4.5 two more options were introduced for the feature „Word doubling“ (play each word 2x in Generator and File Player modes), to change a higher  inter-character space value when the word is repeated: "ON (true WpM)" to ignore the higher inter-character space completely , and "ON (less ICS)" to add only half of the excess inter-character space. In V.5 this change was erroneously lost, and now it has been re-introduced.
* There was a problem with the serial protocol: even when there were 8 snapshots stored, the command „GET snapshots“ would only return 7. Fixed.
* The Parameters „Each Word 2x“ and „Stop/Next/Rep“ are mutually exclusive, so if you activate one, the other should be set to OFF. This did not happen, and strange effects occurred if you set both parameters to ON. Fixed.
* When stopping file player and then restarting it, it should continue with the next word after the interruption, but it always skipped another word. Fixed.
* Under certain circumstances a DEBUG message appeared on the serial output . Fixed.



### Changes V.5.0.1

#### Bug fixes:
* A change of values for inter character space and inter word space was registered and shown on display, but only became effective after a restart. Fixed.
* In Koch trainer, the length of words and abbreviations was not handled correctly (generated things were always max l-1 long, not l). Fixed.

#### Feature Modification
* The max value for inter character space was changed from 24 to 45, and the max value for inter word space from  45 to 105, to accommodate the initial settings used by CW Academy.

### Changes V.5.0

#### Bug fixes:

* `<bk>` was not recognized as pro sign in file player. Fixed.
* `<err>` was only recognized once in echo Trainer mode, so you could only correct one error within a word. Fixed: it behaves now like a backspace key.
* Some inconsistencies in displaying snapshot functions and hardware calibration functions. Fixed.
* Paddle polarity was the opposite as shown in the preferences. Fixed.
* Touching touch paddles at power-on to get into hardware configuration menu was not very reliable. Hopefully fixed.

#### Feature Modifications / Improvements:

* `\c` or `<c>` marks the begin of a comment in a file player text file - these characters or the word containing one of these and the rest of the line are ignored.
* The order of parameters in the parameter menu has been changed slightly to make the grouping a bit more logical. The user manual has been changed to make sure the order in the manual is the same as in the M32.

#### New Feature(s):

* Implementation of a serial protocol (see separate documentation on GitHub).

 This allows (through some software on a computer connected through USB) screen or voice output of menus and settings (e.g. making the M32 usable for blind or visually impaired people), and also allows remote control of all Morserino features from the computer (like setting parameters, managing snapshots, changing speed, exiting and entering menus, uploading text files and even automated keying). The protocol is described in a separate document.
* LoRa output power is now configurable through the Hardware Config Menu, and can be set between 10 and 100 mW (10 - 20 dBm); previously it always used the default of 25 mW (14 dBm). Be aware that some countries have restriction regarding maximal power of LoRa - so check your mileage before changing the default to something higher!


### Changes V.4.5.2

#### Bug Fix(es):
* Through a stupid mistake of mine, a nasty bug was introduced into 4.5.1: a few vital bits of information were not written into non-volatile storage, and therefore not preserved through a power-off or re-boot. The information affected by the bug is the selected **Koch lesson**, and **WiFi information**. This has been fixed in this maintenance release. <b>It might mean that you need to update from 4.5.1. by USB</b>, unless you had a WiFi setup with a previous version!

### Changes V.4.5.1

#### Bug Fix(es):
* In the mode „Transceiver / iCW/Ext Trx“ the external transmitter (connected to connector 1, marked as X1_Key on PCB) was not keyed. Fixed.

#### Bug Fix / Feature Modification:
* The implementation of the „Serial Out“ parameter was buggy (and probably also confusing), and has been simplified. There are now 5 possible settings:
    * Nothing (certain errors might still be sent to serial port)
    * Keyed : essentially, what you enter through paddles
    * Decoded: what you enter through a straight key, or decoded audio
    * Keyed+Decoded: the previous 2 options combined
    * Generated: what the Morserino generates (also includes packets received through LoRa or WiFi)
    * All (= Keyed+Decoded+Generated)

#### Feature Change(s) / Improvements:
* The WiFi settings, as well as the setting for „Serial Out“, had been stored in (and retrieved from) snapshots. In most cases this just lead to confusions and unpredictable behavior. These settings are now not stored in snapshots, and never changed by recalling a snapshot. Now the following parameters are never overwritten by recalling a snapshot:
    * WiFi Settings
    * Serial Out
    * Koch lesson
    * Speed
    * Speaker volume

### Changes V.4.5

#### New Feature(s):
* Additional Koch character sequence. Thanks to help of Gavin, M0ETA, Morserino now also supports the character sequence used by the Long Island CW Club (LICW) for their new „carousel“ curriculum, including the option to set the beginning for each carousel entry point. To achieve that, set the option „Koch Sequence“ to „LICW Carousel“, and set the option „LICW Carousel“ to the appropriate starting sequence (there is an option for each LICW lesson for BC1 and BC2 to be used as entry point).
* The pro sign <BK> is now also supported.
* Additional options for word doubler (in CW Generator and File Player): there are now 3 different options for switching this on. The difference is, if the repetition is played with an increased inter-character speed (ICS). Which effectively gives you Farnsworth spacing): ON (same ICS), ON (less ICS) and ON (true WpM). ON (same ICS) works the same way as in the past, I.e. the Inter-character space that had been set is also used for the repetition. ON (true WpM) plays the repetition without additional inter-character space, i.e. play the repetition at true WpM. ON (less ICS) reduces the additional inter-character space to half its value, i.e. plays the repetition at slightly higher effective WpM. This should help the transition from Farnsworth spacing to actual spacing.

#### Bug Fix(es):
* In „Koch / Learn New Character“ blanks were disappearing when the screen scrolled up. Fixed.

### Changes V.4.4.1

#### Improvements:

* Thanks to Michael Lass the battery measurement has been significantly improved for the 2nd edition Morserinos (Board 4.x) - unfortunately this I not possible for the older ones. Re-calibration of the battery measurement is recommended!
* When using a straight key, only the tip of the 3-pole jack is being read, so you can use a 2-pole connector without getting a continuous tone (this became an issue with the last version, when we read the straight key also for starting a session in echo trainer mode etc.)

### Changes V.4.4

#### New features:

* You can set the brightness of the display, by double-clicking the RED button. There are 5 levels of brightness. Each double-click reduces the brightness a bit, when the lowest level has been reached a double click resets the display to full brightness again.
* There is a new option for the parameter „Key ext TX“ (Keyer&Gen.&RX) that allows the Morserino-32 in either LoRa or Internet transceiver mode to key a connected transmitter. This can be useful for remote control of a transmitter with the help of two Morserinos.
* There is a new parameter, „Decoded on I/O“, that can be set to „On“ or „Off“ (which is the default): normally, decoded CW that comes from an external source (when using any of the transceiver modi, or using the decoder to decode audio input) is played on the speaker (or headphones), but not sent to the external audio I/O port. With this parameter set to „ON“, the audio is also sent to the external audio I/O port.

#### Improvement:
* Using a straight key, you can now also start the sessions in Echo Trainer (and Generator) modes by pressing the straight key (so far you had to touch the capacitive paddles or use the black knob to start the session; these methods work as before, of course).

### Changes V.4.3.1

#### Bug fixes: ####

* There was a memory (heap corruption) bug in the Adaptive Random mode (introduced in V.4.3), when you had selected the very last Koch lesson („:“); after a correct response the Morserino would restart itself. This has been fixed (thanks to Oliver, DO1GDO).

### Changes V.4.3

#### New Feature (thanks to Oliver, DO1GDO):

* Adaptive Random Mode for Koch Trainer

	The "Adaptive Random" mode modifies the random selection of characters with feedback from the keyed responses. A wrong character will increase its probability to be selected. A correctly keyed character will reduce its probability.

	To start the adaptive mode start: Koch Trainer > Echo Trainer > Adapt. Rand.

	##### Remarks:

	   * Probabilities will be reset to its default every time you start "Adaptive Random" mode.
	   * The last Koch lessons / characters have a higher probability at the beginning of the session.
	   * At the beginning of the session, every character will be selected once (in random order).
	   * After every character was selected once, the next characters are selected randomly, characters that have been keyed wrong will have a higher probability to be selected.
	   * A wrong keyed character will also increase the probability of the character left and right. E.g. "z/?" is asked and you reply with "g/?". Then the probability of z will be increased and probability of / will also be increased a little.
	   * Only the first wrong character will be analyzed. Subsequent input will not be analyzed. E.g. "z/?" is asked and you reply with "gz/?". Probabilities will be increased the same way as in previous example.
	   * Do not expect to have any fun in this mode. The adaptive mode will tease you with the characters that you cannot key 100% correctly every time. Once you have keyed a character wrong, that will give you the chance to key the character wrong again and thus increasing its probability to be selected again. If you reached a total level of frustration, switch back to koch random mode and relax some time before using the "Adaptive Random" mode again.

### Changes V.4.2.1

#### Bug fixes:
* There was an annoying bug in Echo Trainer for those, who use it with a straight key: the inter-word space chosen in the parameters was not properly considered, so you had to keep really tight pauses between the characters, or the pause was considered as end of word, resulting of course in an error. Fixed (tnx to Roland, DG6RW, for doing the analysis).
### Changes V.4.2

#### Bug fixes:
* <ve> in echo mode showed an error even if entered correctly. Fixed.
* When using a transceiver mode after Koch / Learn New Character, the display would show dots and dashes for each character (as it does in Koch / Learn New Character; that mode had not been reset). Fixed.


#### Improvements:
* If Keyer Mode = Straight Key, you can now use the capacitive paddles like a cootie key / sideswiper.
* In Koch /Learn New Character: There is a blank on the display between the dots and dashes and the characters in clear text (important when the character is either a „.“ or a „-„  ); the cleartext character is also now displayed in bold.

#### New Features:
* For the Koch methods, there is now another sequence of characters that is supported: the sequence as used by CWOps CW Academy.
* In Echo Trainer mode: when you set the parameter „max # of words“ to any value but „Unlimited“ (means the echo trainer will pause after that many words), you will see on the top line of the display how many errors you made in that run (be aware that you can make repeated errors regarding one word). This will be shown for 5 seconds, then you can continue to the next run of words.


### Changes V.4.1

#### Bug Fixes:
* The Setting „Echo Prompt“ - „Display Only“ in Echo Trainer mode did not work correctly (the prompt word did not show up on the display, making this setting completely useless). Fixed.
* When using the „Stop/Next/Repeat“ feature in CW Generator, bouncing of keys could lead to erratic behavior (especially with external paddles - some of them have pretty long bounce times). So it could happen that the M32 thought you would want to stop the whole session, and the next start would begin with „vvv…“ again… Some mechanical paddles are really beasts when it comes to their bouncing behavior! Fixed (hopefully).

#### Improvements:
* Echo Trainer Mode: if you notice during your response that you made an error, you can now finish that word with an „error“ character (8 - or more - dits, will show as <err> on the display), and then do your entry from the start again. In this way you do not need to wait for the ERR message and the repetition of the prompt.

#### New Features:
2 new features have been implemented into the File Player mode:

* When playing a file, it is now possible to introduce pauses (useful e.g., when you play a QSO text - you can have longer pauses between phrases or when switching from station A to station B). Do this by using \<p> or \p (with a space before and after): each \<p> (or  [p] or \p) introduces a pause of three regular inter-word spaces. Use several pause markers (e.g. like \p \p \p ) if you want longer pauses. Be careful to have the pause marker separated with spaces from each other and from the rest of the text - if not, the whole word (e.g. cq\<p> ) will be replaced by a pause! 
You can also  use this feature in Echo Trainer mode, there will just be a longer pause, before the next prompt will be generated.

* You can also introduce tone changes in the file (useful, when you play QSO text, to distinguish station A from station B, e.g.) Do this by inserting \<t> or \t  or \[t] (as a separate word, i.e.  with at least a blank space before and after!) as a tone marker. At this point, the tone will change (unless you have set the parameter „Tone Shift“ to „No Tone Shift“), and at the next occurrence of the tone marker it will change back to the original tone. Be careful to have the tone marker separated with spaces from the rest of the text - if not, the whole word (e.g. cq\<t> ) will be considered as the tone marker, and the rest of the word (in our case „cq“) will be lost!

In Echo Trainer Mode, the tone marker is ignored.


### Changes V.4.0.1

#### Bug Fixes:
* The polarity of connections for the external paddles (and straight key) were reversed; fixed.
* In Decoder mode, the parameter „Keyer Mode“ could not be reached by double-clicking; fixed.
* Starting hardware configuration with only one touch paddle pressed did frequently not start the hardware calibration, and so it was necessary to press both paddles at start-up; fixed.

### Changes V.4.0

#### General:
* Support of new hardware (M32 2nd edition, on PCB board v 4, with Heltec WiFi LoRa module 2.1)
* Hardware Configuration is now started differently: instead of pressing the black knob while switching on (as was the method for Firmware 3.x) you press now the paddle (touch or external, or straight key) while switching on.

#### Improvements:

* Better granularity with respect to speaker output volume (especially for headphone use)
* No „weird“ tone change at very low volumes

#### Bug fixes:
* The combination of parameter „Send with LoRa“ would not send at the correct speed when using a straight key . Fixed.
* From v.3.0 on a bug had been introduced, by which the selected Koch sequence was not stored in Snapshots. Fixed (thanks Rainer, OE9RIR).

#### New Feature(s):
* Also with LoRa Trx and WiFi Trx it is now possible, like with CW Generator, to change the output of received items (or generated items in case of CW Generator) between „Char by char“ (default), „Word by word“ and „Display off“ (forcing you to decode by ear ;-) You do this by setting the parameter „CW Gen Displ“.
* The parameter „Send via LoRa“ has changed its name to „Generator Tx“, and has got three possible values now: „Tx OFF“ (= do not transmit generated CW), „LoRa Tx ON“ (transmit generated code through LoRa) and „WiFi Tx ON“ (transmit generated code through WiFi). This can be used in all CW Generator and Koch / CW Generator modes, including File Player. Could be useful for groups of learners, as you can transmit e.g. contents of a file to a group of people. Obviously this should only be used with caution (and not for extended period of time) on public M32 chat servers, but can be very handy for a group on the same network segment, using broadcast as TrX peer, or a privately set up chat server.
* It is now possible to enter and store three different WiFi configurations (thanks to Martin, EI2HIB); this can be useful when you are regularly using the M32 in different locations, or when you are using different TRX peers ( peer-to-peer, chat servers or broadcasts). There is a menu item under WiFi Functions to select one of these configurations.

### Changes V.3.0.2 (Bug Fix release)

#### Bug fixes:

* Umlaut characters (ö, ä, ü) received in LoRa or WiFi Trx were not shown correctly on the bottom line of the display (but correctly once the display scrolled up; has to do with a problem the Arduino String object has with UTF8 characters). Fixed.
* Empty WiFi Trx packets (keep alive packets as sent by chat servers) were not ignored but displayed as a space. Fixed.
* If you started WiFiTrx without configuring WiFi, and had set the „Quick Start“ option before that, the Morserino-32 would cycle through re-boots without a possibility to intercept it (you had to re-flash through USB with an erase option to completely erase all stored parameters). This has hopefully been fixed now: when you start WiFi Trx, and WiFi is not configured or not found, you will be returned to the main menu.


### Changes V3.0.1 (Bug fix release)

#### Bug fixes:
* After doing a "Check WiFi" a subsequent File Upload or Firmware Update showed IP address "0.0.0.0" and failed. Fixed.
* If you selected a maximum word length or abbreviation length of 6 for CW Generator modes, it actually responded as if the length was set to Unlimited. This bug has been around for a long time, has only been detected recently. Fixed.

#### Feature Changes:
* Wifi Trx uses now port 7373 also for outgoing packets. This should make crossing NAT firewall a bit easier in some cases.
* You can now also set a DNS host name instead of an IP address for your WiFi Trx peer. Unresolvable host names, as well as illegal IP addresses, are replaced by the broadcast address.
* When starting Wifi Trx, you will see the actual peer IP address (or "IP Broadcast") on the display for a moment.


### Changes V3.0

#### General:
* Added a section in the user manual, how to update the software through USB (in case you have trouble using WiFi for the update).
* Cleaned up the code and started to modularize it. First attempts to actually use C++ code and not just C (;-) Use the newest Arduino IDE and the up-to-date libraries from Heltec for the ESP32 (to me it seems, WiFi got a bit more reliable now…). Clickbutton library now included in source code, so no need to find and install it if you want to compile from the source.

#### Bug fix:
* File Player in Echo Trainer mode would always stop at end of file; you had to stop the mode (e.g. with pressing the black knob) and then restart, to continue from the beginning. This has been fixed.
* There was a potential for a buffer overflow using LoRa (pointed out by Timo Tomasini). That has been fixed.

#### Feature Change:
* CW Generator / AutoStop option: This option is available for CW Generator and File Player modi, and is now called „Stop/Next/Rep“ (Stop - Next - Repeat) and works slightly differently than before: it generates one word (also visible on the display), then stops and waits for paddle input. A press of the left paddle will repeat the current word, while a press on the right paddle will generate the next word. This is useful for training your head copy proficiency: let it play a word (without looking at the screen), and try to decode it in your head, if you are not sure, press left for repeat; if you think you got it right, compare it with the display. Now you can either repeat it again (left press), or look away and press the right paddle for the next word. (You can remember the functions of left and right paddle by thinking of typical player buttons - left is back, right is forward.) Please note that the options Word Doubler and Stop - Next - Repeat are incompatible with each other - if you set one to ON, the other will be set to OFF automatically.
* The word list of common English words (used for CW Generator and Echo Trainer, also in Koch mode) has been extended from 204 words to 373 words.]
* In File Player: pro signs can now also be noted with a prepended back slash as \sk, \kn, \ar etc.  (in upper or lower case); this is the notation used by „Just Learn Morse Code“.

#### New Feature(s):
* Support for Straight Key. All functionality, especially Echo Trainer and Koch Echo Trainer, but also the Transceiver modes, now support the use of a straight key. In order to use a straight key, you have to set the Keyer Mode parameter to Straight Key. If this setting is used, the external key may also us a 2-pole jack. (For the „Stop - Next - Repeat“ feature - see above - you will need a paddle; use the built in one, if you don’t have an external paddle.
* In addition to communicate through LoRa between Morserinos, it is now also possible to communicate through WiFi (using UDP), thanks to Dominik Heidler. You can communicate easily on the same local network, but with either VPN or port forwarding on your Internet router you can communicate across the globe… And you don’t need to hook up a computer for that. Another unique feature no other Morse code trainer can offer! You have to set the IP address of your communication partner through WiFi Config, and then select Wifi Trx in the Transceiver menu. If you are inside a firewall, you need to tell your partner your outside IP address, and set up port forwarding for port 7373 to your Morserino inside. Or alternatively you could connect your networks through a VPN.
* CW Generator and Echo Trainer with custom character set. If you want to train a specific set of characters (your weak points…), you can do this now. You upload a text file for the file player that contains the characters you want to train (as one „word“ or several, in one line or more), and then set the parameter „Koch Sequence“ to the new option „Custom Chars“. This reads the characters from the file. Now you can use the Koch Trainer (CW Generator or Echo Trainer), and it will use exactly those characters for your training (the setting of the Koch lesson has no influence at this point). If you want to change the character set, upload a new text file, and re-select the option „Custom Chars“ (even if it had been set before), to prepare the new character set (if you just upload a new text file, the custom character set will not change - you have to go into parameters and re-select „Custom Chars“ again; this is a feature, not a bug: it means you can switch between training your characters, and using a (different) text file for file player…). Setting „Koch Sequence“ to M32 or LCWO will revert to the „normal“ Koch trainer option.

### Changes V2.4

#### Bug fix:
* There was a slight timing error regarding the space between elements of a morse character in all Keyer functions (Keyer, Echo Trainer), making this interval around 5 ms too long (regardless of the speed setting). It was caused by checking the paddles (unnecessarily) several times, and each paddle check added 1-2 ms of delay. This has been fixed.

#### Feature expansion:
* The option to output characters via USB (to a PC, for example) has been extended. Apart from the  options “Keyer“ (default), „Decoder“, „Keyer+Decoder“, or „ERRORS only“ there is now another option „Everything“, that outputs practically all characters in all Modes (including CW Generator, Echo Trainer) to the serial bus; almost everything you see on the display, with the exception of the status line, or any menus.

### Changes V2.3

#### Bug fix:
* After using any of the WiFi functions, battery measurement does not work correctly until the Morserino-32 is powered down and up again (or a reset with the Reset button has been performed). This is due to a hardware problem on the Heltec board. The voltage shown was incorrect. This cannot be fixed, but: In such cases the Morserino-32 displays now “Unknown" instead of the battery voltage, and the battery symbol is shown with an inscribed question mark. After a power cycle (or a rest with the reset button) everything should work OK again.


### Changes V2.2

#### Bug fixes:
* Recalling a snapshot caused a reset of the file pointer for playing a file, so after the recall it would always start at the beginning. Fixed.
* In CW Generator restart using the paddle did not work correctly (the vvv<ka> sequence was missing, and the first element of the next character got lost). Fixed.
* Max Words was incorrectly stored in snapshots; it was impossible to store the value „UNLIMITED“. Fixed.
* When exiting a modus in scroll mode, and having scrolled up one or more lines, the display did not work correctly entering the same or another modus (it still was scrolled and displayed things on a line not shown - entering scroll mode and scrolling down would show everything). Fixed.

#### New features:
* Re-introduced line break after each word in Echo Trainer mode and Koch Learn New Character mode
* Option to output keyed and/or decoded characters on USB. For this there is a new parameter called „Serial Output“, which can be set to Keyer (default), Decoder, Keyer+Decoder, or ERRORS only (this outputs some debugging and error messages to USB, but only when none of the other options has been selected). The serial output works in the following modi: CW Keyer, CW Decoder and Transceiver/iCW/Ext Trx. You could use a simple terminal program to display these characters (115200 baud).
* Possibility to calibrate battery voltage measurement. As the built-in capability of Heltec modules to measure LiPo battery voltage sometimes shows large errors, apparently depending on various factors and batch of production run, there is now an option to calibrate this measurement to get better indications of battery status. See updated manual for more details.
* 2 new abbreviations have been added to the CW and Echo Trainer: mm (maritime mobile) and loc (locator / located).


### Changes V2.1

#### Bug fixes:
* In Generator Mode only vvv<ka> was sent when the option Auto Stop was on. This has been fixed. In addition, the parameter „Max # of Words“ is ignored when „Auto Stop“ is „on“.
* In ‚Echo Trainer' > ‚Random' (length = 1 char) everything was running OK until a '+' occurred. This sign was then repeated in an endless loop, no matter if the answer was correct or not. This has been fixed.
* In The 'echo trainer' with „Max # of Words“ not unlimited, when the last word was repeatedly given wrong, the Morserino hung in a strange state (which could be exited with a press of the black knob). This has been fixed.
* The CW decoder was setting the keyed speed according to the code it was decoding (described in the manual as „bug or feature“). This was a nuisance in Transceiver mode, when you wanted your keyer speed to remain the same no matter what speed the other station was sending with. This has been fixed, decoder speed is now independent from keyer speed. In Transceiver mode both speeds are shown as e.g. r14s18 WpM, which means received 14 WpM, sending at 18 WpM.

### Changes V2.0

#### Bug fixes:
* Time-out Option: the selection „No timeout“ did not get saved, so after restart the selection „5 minutes“ was active again. This has ben fixed now.
* Effective wpm was not correctly calculated (pointed out by kf9up). This has been fixed.
* Cleaned up a few cases where the display was not quite correct


#### New features:
* Auto Stop : Stops the generating of morse characters in CW Generator and Koch Generator modes after one word (or letter group) to help with learning head copying. One word is being played (without being shown); continue by touching the paddle or clicking the black knob, and the word will be shown. Touch again to play the next word. This is enabled by setting the parameter „Auto Stop“ to On.
* Pausing CW generator or Echo Trainer automatically after a certain number of words or groups. There is a new parameter „Max # of words“ , that you can set to Unlimited (= default value) or to a value between 5 and 250 in steps of 5. When the specified number of words or letter groups has been generated, the Morserino-32 will pause automatically (as if you had clicked the black knob) and wait - with a touch of a paddle (or clicking the black knob) it will continue and generate the next n words.
* Snapshots: it will be possible to store up to eight snapshots of the current parameter settings in non-volatile memory. These can be quickly recalled (ans also deleted, if not need anymore). So if your are training with different settings and have to switch these parameters now all the time, you will save a lot of time by using this feature. Ig stores the current value of all parameters (but not the Koch lesson you had selected - that stays the same even when you recall a snap shot).
    * You store a snapshot by a long press of the RED button while in the parameters menu, and you recall a snapshot by a short press of the RED button while in the parameters menu. You can select a snapshot number between 1 and 8 for storage, and for recall only those numbers that have been stored.
* Two virtual „channels“ for LoRa (Standard and Secondary). Both operate on the same frequency, but use the LoRa „Syncword“ to create effectively two independent channels. Useful if you want to set up two independent groups within an area, eg. for training classes. Select the secondary channel by changing the parameter „LoRa Channel“.
* Support for LoRa @ 860 - 925 MHz. If such  a Heltec module for the upper UHF LoRa frequencies is being used, you need to configure the Morserino by pressing the BLACK knob at startup, then you can choose 1. a band, and b. a frequency (QRG) within the band (starting with a default QRG for that band). You can also set a different frequency for the default 433 MHz module if you desire.
* Check Wifi (see below)


#### Other Changes:
* All WiFi functions are now available as a separate entry („WiFi Functions“) in the main menu (instead of the triple click), with the following functions underneath
    * Disp MAC Address - show MAC address of the M32 (same function as before, just relocated into main menu)
    * Config WiFi - same function as before, just relocated into main menu)
    * Check WiFi - new function: checks connectivity with the credentials you supplied; if positive, shows also the IP address
    * Upload File - same function as before, just relocated to main menu
    * Update Firmw - same function as before, just relocated to main menu
* Minor changes in the order of characters for the Koch method (to bring them better in line with Just Learn Morse Code)
* Undecodable / unrecognized characters are now displayed as * on the display
* When setting parameters (or storing / recalling snapshots) while CW Generator or Echo Trainer is active, you will have to re-start the activity when returning from the parameter menu, by touching a paddle.
* The User Manual has been overhauled, and the typography of the pdf version is a lot better now.
