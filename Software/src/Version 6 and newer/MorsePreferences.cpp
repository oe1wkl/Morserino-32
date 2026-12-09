/******************************************************************************************************************************
 *  morse_3 Software for the Morserino-32 multi-functional Morse code machine, based on the Heltec WiFi LORA (ESP32) module ***
 *  Copyright (C) 2018-2025  Willi Kraml, OE1WKL                                                                                 ***
 *
 *  This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License
 *  as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty
 *  of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License along with this program.
 *  If not, see <https://www.gnu.org/licenses/>.
 *****************************************************************************************************************************/

#include <Preferences.h>   // ESP 32 library for storing things in non-volatile storage
#include <nvs.h>           // nvs_get_stats() for the NVS space check
#include "MorseOutput.h"
#include "MorsePreferences.h"
#include "MorseBluetooth.h"
#include "MorseJSON.h"
#include "M32ProtocolOut.h"    // protocolActive(): emission gate across transports
#ifdef CONFIG_BLE_SERIAL
#include "MorseBleSerial.h"    // change-switch: stop BLE serial when the pref is turned off
#endif
#include "MorseVoice.h"
#include "MorseTextEntry.h"
#ifdef CONFIG_M32KIP
#include "MorseKipKeyer.h"     // the remote rig's settings, shown in this device's preferences while linked (D17)
#endif
#ifdef CONFIG_CW_GAME
#include "MorseGridScore.h"    // forgetHighScores(): drop the RAM caches when scores are cleared
#include "MorseMemoryChain.h"
#endif
#ifdef CONFIG_PRACTICE_STATS
#include "MorsePracticeStats.h"
#endif
#include "abbrev.h"
#include "english_words.h"
#include "ClickButton.h"   // button control library
#include "goertzel.h"

#ifdef LORA_RADIOLIB
#include <RadioLib.h>
extern RADIO radio;
#endif

using namespace MorsePreferences;

Preferences pref;               // use the Preferences library for storing and retrieving objects

///// the preferences variable and their defaults

//// First, all those that can be changed in the parameters (preferences) menu

#define SizeOfArray(x)       (sizeof(x) / sizeof(x[0]))

static void applySnapshot(const char* repository);   // recall a snapshot (blob or legacy format); defined near decodeSnapshot()

  /* ////////////////// order of preferences //////////// make sure the next twom items are in sync with the following, up to posSerislOut:
  / this has been moved to morsedefs.h
enum prefPos : uint8_t
{
  posClicks, posPitch, posTimeOut, posQuickStart, posSerialOut, posPolarity, posExtPddlPolarity, 
  posCurtisMode, posCurtisBDahTiming, posCurtisBDotTiming, posACS,  posEchoToneShift, posInterWordSpace, 
  posInterCharSpace, posRandomOption, posRandomLength, posCallLength, posCallContinent, posCallCommon, posAbbrevLength, posWordLength, posGeneratorDisplay,
  posWordDoubler,  posEchoDisplay, posEchoRepeats, posEchoConf, posKeyExternalTx, posLoraCwTransmit, posGoertzelBandwidth, 
  posSpeedAdapt, posKochSeq, posCarouselStart, posLatency, posRandomFile, posExtAudioOnDecode, posTimeOut, posQuickStart,
  posOutputCase, posAutoStop, posMaxSequence, posLoraChannel,
#ifdef CONFIG_BLUETOOTH_KEYBOARD
  posBluetoothOut,
#endif
#ifdef CONFIG_TFT
  posTheme, 
#endif
  posSerialOut, 
  /// special cases follow here
  posKochFilter, posLoraBand, posLoraQRG, posSnapRecall, posSnapStore,  posVAdjust, posHwConf, posScreen 
}
  /
  /*/

const char * prefName[] = {
  #ifdef CONFIG_SOUND_I2S
            "lineOut",
            "sidetoneShape",
  #endif
                      "encoderClicks", "sidetoneFreq", "useExtPaddle", "didah",
                      "keyermode", "curtisBTiming", "curtisBDotT", "ACSlength",
                      "echoToneShift", "interWordSpace", "farnsworthMode", "randomOption",
                      "randomLength", "randomBoost", "callLength", "callContinent", "callCommon","abbrevLength", "wordLength",
                      "GeneratorDispl", "wordDoubler", "echoDisplay", "echoRepeats", "echoConf",
                      "KeyExternalTx", "LoraCwTransmit", "goertzelBW", "speedAdapt", "echoSpeedMax", "echoThinkTime",
                      "KochSeq", "carouselStart", "latency", "randomFile", "extAudioOnDecod", "timeOut",
                      "quickStart", "outputCase", "autoStop", "maxSequence", "LoraChannel",
#ifdef CONFIG_BLUETOOTH_KEYBOARD
					  "bluetoothOut", "btARkey",
#endif
#ifdef CONFIG_USB_HOSTIO
            "usbOut",
#endif
#ifdef CONFIG_TFT
            "theme",
#endif
#ifdef CONFIG_SCROLL_FONT_SIZE
            "scrollFont",
#endif
#ifdef CONFIG_CW_GAME
            "invaderOrient",
#endif
#ifdef CONFIG_QSO_BOT
            "qsoBotContest",     // NVS keys are limited to 15 chars: the original "qsoBotContestType" (17) could never be stored
            "qsoBotLevel",
#endif
#ifdef CONFIG_M32KIP
            "kipPlayout", "kipMaxKeyer", "kipMaxManual",                // NVS keys, all well inside 15 chars
            "kipFirstExt", "kipHang",
            "kipGlitch",
#endif
#ifdef WK_TARGET_PREF
            "wkTarget",
#endif
#ifndef CONFIG_AUDIO_A11Y
            "decoderChars",
#endif
            "serialOut"
					};

// rule 9 (CLAUDE.md): prefName[], pliste[] and the prefPos enum are positional
// triplets. A missing or extra entry silently shifts every following
// preference (wrong names, wrong NVS keys, values clamped by the wrong
// limits) — make that a compile error instead.
static_assert(sizeof(prefName) / sizeof(prefName[0]) == posSerialOut + 1,
              "prefName[] out of sync with the prefPos enum (rule 9)");



/* parameter:
     uint8_t value; const uint8_t minimum; const uint8_t maximum; const uint8_t stepValue;
     const char *parName;
     const char *parDescript;
     const boolean isMapped;
     const char *mapping[MAX_MAP_ELEMENTS];
 */
parameter MorsePreferences::pliste[] = {
  #ifdef CONFIG_SOUND_I2S
        {
            0, 0, 3, 1,                                                 // line out on or off
            "Headphone Output",
            "To be used for headphones or I/O (line-out)?",
            true,
            {"Phones", "line-out", "l-o: Var. Vol.", "l-o: Lsp Muted"}
        },
        {
            4, 0, 8, 1,                                                 // attack/release time of the CW sidetone envelope, in ms (value+1); default matches the library's original hard-coded 5ms
            "Tone Softness",
            "Softness of CW tone edges (attack/release time)",
            true,
            {"1 ms", "2 ms", "3 ms", "4 ms", "5 ms", "6 ms", "7 ms", "8 ms", "9 ms"}
        },
  #endif
  {
    1, 0, 1, 1,                                                 // should rotating the encoder generate a click? yes If 1
    "Encoder Click",
    "Click when encoder is turned",
    true,
    {"Off", "On"}
  },
  {
    10, 0, 14, 1,                                                // side tone frequency    0-14  was  1 - 15
    "Tone Pitch",
    "Pitch of CW tone",
    true,
    {"233 Hz Bb3", "262 Hz C4", "294 Hz D4", "311 Hz E4", "349 Hz F4", "392 Hz G4", "440 Hz A4", "466 Hz Bb4", "523 Hz C5", "587 Hz D5", "622 Hz E5", "698 Hz F5", "784 Hz G5", "880 Hz A5", "932 Hz Bb5"}
  },
  {
    0, 0, 1, 1,                                                   // true (1) when we need to reverse the polarity of the ext paddle
    "External Pol.",
    "Polarity of external paddle",
    true,
    {"Normal", "Reversed"},
    "External polarity"
  },
  {
    1, 0, 1, 1,                                                 // paddle polarity
    "Paddle Polar.",
    "Where are dits and dahs",
    true,
    {"-. dah dit", ".- dit dah"},
    "Paddle polarity"
  },
  {
    2, 1, 5, 1,                                                 // keyer modes (Curtis modes etc.)
    "Keyer Mode",
    "Iambic Modes, Non-squeeze Mode, Straight Key Mode",
    true,
    {"", "Iambic A", "Iambic B", "Ultimatic", "Non-Squeeze", "Straight Key" }
  },
  {
    45, 0, 100, 5,
    "CurtisB DahT%",                                          // keyer: timing for enhanced Curtis mode: dah                    0 - 100
    "Timing for CurtisB Dahs in %",
    false,
    {},
    "Curtis B dah timing"
  },
  {
    75, 0, 100, 5,                                              // keyer: timing for enhanced Curtis mode: dit                    0 - 100
    "CurtisB DitT%",
    "Timing for CurtisB Dits in %",
    false,
    {},
    "Curtis B dit timing"
  },
  {
    0, 0, 3, 1,                                                   // AutoChar Spacing: extend the pause between chars; 0=off, 1-3 ==> 2-4
    "AutoChar Spc",
    "ACS: Minimum spacing between characters",
    true,
    {"Off", "2 dits", "3 dits", "4 dits"},
    "Auto character spacing"
  },
  {
    1, 0, 2, 1,                                                 // 0 = no shift, 1 = up, 2 = down (a half tone)                   0 - 2
    "Tone Shift",
    "Shift tones up or down (at receive, or echo input)",
    true,
    {"No Tone Shift", "Up 1 Half", "Down 1 Half"}
  },
  {
    7, 6, 105, 1,                                                // Generator: normal interword spacing in lengths of dit,          6 - 105 ; default = norm = 7
    "InterWord Spc",
    "The time (in dits) that is inserted between generated words",
    false,
    {},
    "Inter-word spacing"
  },
  {
    3, 3, 45, 1,                                                  // for generators: intercharacter space, in dit dit lengths; default = 3
    "Interchar Spc",
    "Space between generated characters, in dits",
    false,
    {},
    "Inter-character spacing"
  },
  {
    0, 0, 9,  1,                                                // Generators: from which pool are we generating random characters?
    "Random Groups",
    "Which character subsets should be used for generating",
    true,
    {"All Chars","Alpha", "Numerals", "Interpunct.", "Pro Signs", "Alpha + Num", "Num+Interp.", "Interp+ProSn","Alph+Num+Int","Num+Int+ProS"}
  },
  {
    3, 1, 10, 1,                                                // generators: length of randomchar groups 2-6; 7-10 for rnd length 2 to 3-6
    "Length Rnd Gr",
    "How many characters in each group of random characters?",
    true,
    {"", "1", "2", "3", "4", "5", "6", "2 to 3", "2 to 4", "2 to 5", "2 to 6"},
    "Random group length"
  },
  {
    0, 0, 2, 1,                                                 // Random Characters (non-Koch): raise the odds of drawing a
                                                                 // "Practice Set" character, intersected with the active
                                                                 // Random Groups subset - never pulls in a char outside it
    "Boost Practice",
    "Draw Practice Set characters more often in Random Characters exercises",
    true,
    {"Off", "Moderate", "Strong"},
    "Boost practice characters"
  },
  {
    0, 0, 4, 1,                                                 // Generators: max length of call signs generated (0 = unlimited)    0, 3 - 6
    "Length Calls",
    "Maximum length of generated call signs",
    true,
    {"Unlimited", "3", "4", "5", "6"}
  },
  {
    0, 0, 7, 1,                                                 // Generators: continent for generated call signs   0 = all, 1-6 = specific continents, 7 = VK/ZL only
    "Calls Region",
    "Continent(s) for generated call signs",
    true,
    {"All", "Europe", "N America", "S America", "Africa", "Asia", "Oceania", "VK/ZL" }
  },
  {
    1, 0, 1, 1,                                                 // Generators: only generate common call signs?   0 = no, 1 = yes
    "Call Prefixes",
    "Only generate call signs with common prefixes?",
    true,
    {"All", "Common only"}
  },
  {
    0, 0, 5,  1,                                                // Generators: max length of abbreviations generated (0 = unlimited) 0, 1-5 = 2-6
    "Length Abbrev",
    "Maximum length of generated common CW abbreviations",
    true,
    {"Unlimited", "2", "3", "4", "5", "6"}
  },
  {
    0, 0, 6,  1,                                                // Generators: length of english words generated: 0 = unlimited, 1-5 = up to 2-6, 6 = 4 or more
    "Word Length",                                              // (was "Length Words" until 9.1; NVS key and snapshots: "wordLength")
    "Length of generated common English words: up to a maximum, or 4 letters or more",
    true,
    {"Unlimited", "up to 2", "up to 3", "up to 4", "up to 5", "up to 6", "4 or more"}
  },
  {
    1, 0, 2,  1,                                                // Generator: how we display what the trainer generates: nothing, by char, or by word  0-2
    "CW Gen Displ",
    "No, char by char or word by word display",
    true,
    {"Display off", "Char by char", "Word by word"},
    "Generator display"
  },
  {
    0, 0, 3,  1,                                                // in CW trainer mode: repeat each word?
    "Each Word 2x",
    "Repeat each generated word",
    true,
    {"OFF", "ON", "ON (less ICS)", "ON (true WpM)"},
    "Repeat each word"
  },
  {
    1, 1, 3,  1,                                                //  1 = CODE_ONLY 2 = DISP_ONLY 3 = CODE_AND_DISP
    "Echo Prompt",
    "Echo Trainer prompt by sound, display, or both?",
    true,
    {"", "Sound only", "Display only", "Sound & Disp"}
  },
  {
    3, 0, 7, 1,                                                 // how often will echo trainer repeat after an error?             0 - 7, 7=forever, default = 3
    "Echo Repeats",
    "Maximum repetition of words in Echo Trainer after error",
    true,
    {"0", "1", "2", "3", "4", "5", "6", "Forever"}
  },
  {
    1, 0, 1,  1,                                                // true if echo trainer confirms audibly too, not just visually
    "Confrm. Tone",
    "Audible confirmation in Echo Trainer",
    true,
    {"OFF", "ON"},
    "Confirmation tone"
  },
  {
    1, 0, 3, 1,                                                 // key TX in generator/player/receiver mode?
    "Key ext TX",
    "When to key an external transmitter",
    true,
    {"Never", "CW Keyer only", "Keyer & Gen.", "Keyer&Gen.&RX"},
    "Key external transmitter"
  },
#ifdef LORA_DISABLED
 {
    0, 0, 1,  1,                                                // transmit generated/played things via LoRa or WiFi?
    "Generator Tx",
    "Generated CW to be sent by WiFi?",
    true,
    {"WiFi Tx OFF",  "WiFi Tx ON"}
  },
#else
  {
    0, 0, 2,  1,                                                // transmit generated/played things via LoRa or WiFi?
    "Generator Tx",
    "Generated CW to be sent by LoRa or WiFi?",
    true,
    {"Tx OFF", "WiFi Tx ON", "LoRa Tx ON" }
  },
#endif
  {
    0, 0, 1, 1,                                                 //  0: "Wide" 1: "Narrow"
    "Bandwidth",
    "Audio bandwidth of the CW decoder",
    true,
    {"Wide", "Narrow"}
  },
  {
    0, 0, 1, 1,                                                 //  true: in echo modes, increase speed when OK, reduce when not ok
    "Adaptv. Speed",
    "Adaptive Speed of Echo Trainer?",
    true,
    {"OFF", "ON"},
    "Adaptive speed"
  },
  {
    0, 0, 10, 1,                                                // Echo trainer: max response speed (0 = no limit, 5-60 wpm)
    "Echo Speed Max",
    "Maximum response speed in echo trainer (0=no limit)",
    true,
    {"No limit", "5 wpm", "10 wpm", "15 wpm", "20 wpm", "25 wpm", "30 wpm", "35 wpm", "40 wpm", "45 wpm", "50 wpm"}
  },
  {
    0, 0, 20, 1,                                                // Echo trainer: thinking time in seconds before a response is expected (0 = no extra wait); unmapped so value == seconds (see PR #207)
    "Echo Think T.",
    "Seconds to wait before echo trainer expects your response",
    false,
    {},
    "Echo think time in seconds"
  },
  {
    0, 0, 4, 1,                                                 // select Koch sequence: 0 = native/JLMC, 1 = LCWO, 2 = CW Academy, 3 = LICW, 4 = Custom
    "Koch Sequence",
    "Sequence of characters for the Koch method",
    true,
    {"M32", "LCWO", "CW Academy", "LICW Carousel", "Custom Chars"}
  },
  {
    0, 0, 13,  1,                                               // Offset for LICW Carousel
    "LICW Carousel",
    "Entry Point into the LICW Carousel curriculum",
    true,
    {"BC1: r e a", "BC1: t i n", "BC1: p g s", "BC1: l c d", "BC1: h o f", "BC1: u w b",
      "BC2: k m y", "BC2: 5 9 ,", "BC2: q x v", "BC2: ar sk =", "BC2: 1 6 .",
      "BC2: z j /", "BC2: 2 8 bk", "BC2: 4 0"}
  },
  {
    4, 0, 7, 1,                                                 //  time span after currently sent element during which paddles are not checked; in 1/8th dits
    "Latency",
    "How long (in dit) after generating dit or dah the resp. paddle will be insensitive",
    true,
    {"0%", "12.5%", "25%", "37.5%", "50%", "62.5%", "75%", "87.5%", "100%"}
  },
  {
    0, 0, 1,  1,                                                // if 0, play file word by word; if 1, skip random number of words (0 - 255) between reads
    "Randomize File",
    "Should file player skip words randomly",
    true,
    {"OFF", "ON"}
  },
  {
    0, 0, 1, 1,                                                 // send decoded audio also to external audio  I/O port
    "Decoded on IO",
    "Decoded audio to be sent to the I/O port)",
    true,
    {"OFF", "ON"},
    "Decoded audio on I O port"
  },
  {
    1, 0, 3,  1,                                                // time-out value: 0 = no timeout, 1 = 5 min, 2 = 10 min, 3 = 15 min
    "Time-out",
    "Time of inactivity before the device will go to sleep mode",
    true,
    {"No time-out", "5 min", "10 min", "15 min"}
  },
  {
    0, 0, 1, 1,                                                 // should we start the last executed command immediately?
    "Quick Start",
    "Bypass initial menu selection and start with mode used last",
    true,
    {"OFF", "ON"}
  },
  {
    0, 0, 1, 1,                                                 // What character case should decoded output be printed
    "Output Case",
    "Upper or lower case Decoded Morse output",
    true,
    {"lower", "UPPER"}
  },
  {
    0, 0, 1, 1,                                                 // Stop after each word in CW generator modes?
    "Stop<Next>Rep",
    "Stop after each word; choose repeat or next word with paddle",
    true,
    {"OFF", "ON"},
    "Stop after each word"
  },
  {
    0, 0, 250, 5,                                               // max # of words generated before the Morserino pauses, 0 = no limit; allow step = 5 only
    "Max # of Words",
    "Stop after selected number of words",
    false,
    {},
    "Maximum number of words"
  },
  {
    0, 0, 1,  1,                                                // allows to set different LoRa sync words, and so creating virtual "channels"; 0 = 0x27, 1 = 0x66
    "Trx Channel",
    "Which virtual channel is used by LoRa or EspNow Trx",
    true,
    {"Standard", "Secondary"},
    "Transceiver channel"
  },
#ifdef CONFIG_BLUETOOTH_KEYBOARD
  {
    // one selector for everything Bluetooth: 0 = off, 1-4 = the historic
    // keyboard modes (order is load-bearing for stored settings), 5 = the
    // M32 serial protocol over BLE (builds with CONFIG_BLE_SERIAL only)
#ifdef CONFIG_BLE_SERIAL
    0, 0, 5, 1,
#else
    0, 0, 4, 1,
#endif
    "Bluetooth Use",
    "Select what Bluetooth is used for (keyboard output or M32 serial protocol)",
    true,
    {"No Bluetooth", "VBand Kbd", "Decoded output", "VBand+Decoded", "Generic Kbd"
#ifdef CONFIG_BLE_SERIAL
     , "BLE Serial"
#endif
    },
    "Bluetooth use"                 // spoken name (a11y): the selector covers keyboard AND serial protocol
  },
  {
    0, 0, 1, 1,                                                 // in Generic Kbd mode: 0=send '+', 1=send Shift+Enter (soft return)
    "BLT <AR>",
    "Generic Kbd: send <AR> as '+' or as Linefeed (Shift+Enter)",
    true,
    {"+", "Linefeed"},
    "Bluetooth A R character"
  },
#endif
#ifdef CONFIG_USB_HOSTIO
  {
    USB_OUT_OFF, USB_OUT_OFF, USB_OUT_MIDI_KEYER, 1,            // see USB_OUT_* in morsedefs.h
    "USB Keying",
    "CW Keyer: what the USB cable sends - nothing, vBand keyboard (Left Ctrl), MIDI paddle events (notes 20/21) or the M32's keying as MIDI (notes 0+30). The serial port is off while one of these is active",
    true,
    {"Off", "VBand", "MIDI Paddles", "MIDI Keyer"},
    "USB keying"
  },
#endif
#ifdef CONFIG_TFT
  {
    0, 0, 8, 1,
    "Theme",
    "Select Display Color Scheme",
    true,
    {"Plain", "Blues", "ePaper", "Mandarin", "Darkroom", "Veggie", "Garnet", "Lemonade", "Complements"}
  },
#ifdef CONFIG_SCROLL_FONT_SIZE
  {
    0, 0, 1, 1,
    "Font Size",
    "Scroll area text size: Normal, or Small for more characters per line",
    true,
    {"Normal", "Small"}
  },
#endif
#endif   // CONFIG_TFT (closes the Theme + Font Size entries)
#ifdef CONFIG_CW_GAME
  {
    0, 0, 1, 1,
    "Invader Orient.",
    "Invader character orientation",
    true,
    {"Portrait", "Landscape"},
    "Invader orientation"
  },
#endif
#ifdef CONFIG_QSO_BOT
  {
    0, 0, 1, 1,                                                 // Contest type: 0=CQ WW, 1=WPX/Sprint
    "Contest Type",
    "Which contest exchange QSO Bot and Random QSO use in Contest",
    true,
    {"CQ WW", "WPX/Sprint"}
  },
  {
    1, 0, 2, 1,                                                 // QSO Bot difficulty: 0=Beginner, 1=Intermediate, 2=Advanced
    "QSO Difficulty",
    "How forgiving and how chatty the QSO Bot partner is",
    true,
    {"Beginner", "Intermediate", "Advanced"}
  },
#endif
#ifdef CONFIG_M32KIP
  {
    0, 0, 9, 1,                                                 // index into kipPlayoutMs(): 0 = adaptive
    "Rig Delay",
    "Remote Rig: fixed delay between keying and transmitter, or Adaptive",
    true,
    {"Adaptive", "50 ms", "100 ms", "150 ms", "200 ms", "250 ms", "300 ms", "400 ms", "500 ms", "600 ms"},
    "Remote rig playout delay"
  },
  {
    3, 1, 30, 1,                                                // seconds (spec §11: 3000 ms)
    "Rig Limit Kyr",
    "Remote Rig: longest mark from a paddle keyer before the rig lifts the key (s)",
    false,
    {},
    "Remote rig key down limit, keyer"
  },
  {
    10, 1, 30, 1,                                               // seconds (spec §11: 10000 ms)
    "Rig Limit SK",
    "Remote Rig: longest mark from a straight key or bug before the rig lifts the key (s)",
    false,
    {},
    "Remote rig key down limit, straight key"
  },
  {
    0, 0, 30, 1,                                                // ms, 0 = off (D16)
    "Rig 1st Ext",
    "Remote Rig: start the first element after a break-in pause this much early (ms), 0 = off",
    false,
    {},
    "Remote rig first element extension"
  },
  {
    5, 0, 60, 1,                                                // 50 ms steps (0-3000 ms)
    "Rig Hang",
    "Remote Rig: the transceiver's break-in delay, in 50 ms steps",
    false,
    {},
    "Remote rig hang time"
  },
  {
    3, 1, 5, 1,                                                 // ms (spec §11: 3, range 1-5)
    "Glitch Filter",
    "Remote Keyer: how long a straight-key contact must hold to count (ms)",
    false,
    {},
    "Remote keyer glitch filter"
  },
#endif
#ifdef WK_TARGET_PREF
  {
    0, 0, 1, 1,                                                 // DESIGN.md §9.1 R1: Pocket only, default Local
    "WinKeyer Tx",
    "What a logger opening a WinKeyer session at the top menu starts: WinKeyer (local transmitter) or Remote WinKeyer",
    true,
    {"Local", "Remote"},
    "Win Keyer transmitter"
  },
#endif
#ifndef CONFIG_AUDIO_A11Y
  {
    0, 0, 4, 1,                                                 // decoderCharSets (morsedefs.h): national letters / ITU brackets
    "Decoder Chars",
    "Letters and brackets decoded for national and ITU codes",
    true,
    {"Standard", "ITU", "Fr/Es/Pt", "Sv/Fi", "Da/No"}
  },
#endif
  {
    5, 0, 5, 1,        // Serial Output entry (unchanged)                                                // output characters on USB serial? 0 = none (but DEBUG/ERR) 1= keyed, 2 = decode, 3=both, 4=generated, 5=all
    "Serial Output",
    "Select what is sent to the serial (USB) port",
    true,
    {"Nothing", "Keyed", "Decoded", "Keyed+Decoded", "Generated", "All"}
  }
};

static_assert(sizeof(MorsePreferences::pliste) / sizeof(MorsePreferences::pliste[0]) == posSerialOut + 1,
              "pliste[] out of sync with the prefPos enum (rule 9)");

// Positional against the special-case region of the prefPos enum, exactly like pliste[]/prefName[] are positional
// against its first part: an entry out of order mislabels every item after it, silently. The six "Rig:" entries
// carry the prefix Willi asked for so they cannot be mistaken for local settings (D17).
const char* const extraItems[] = {"Koch Lesson", "LoRa Band",  "LoRa Frequ", "LoRa Power", "RECALLSnapshot", "STORE Snapshot", "Calibrate Batt", "Hardware Conf", "Call Sign", "Op Name", "Reset Scores", "Practice Set"
#ifdef CONFIG_M32KIP
    , "Rig: Delay", "Rig: Lim Kyr", "Rig: Lim SK", "Rig: 1st Ext", "Rig: Hang"
    , "Pass Phrase"
#endif
#ifdef CONFIG_PRACTICE_STATS
    , "Practice Stats"
#endif
};
// The same positional trap as prefName[]/pliste[], guarded the same way: the last special-case position decides.
static constexpr int lastExtraPos =
#if defined(CONFIG_PRACTICE_STATS)
    posPracticeStatsOn;
#elif defined(CONFIG_M32KIP)
    posKipPassPhrase;
#else
    posPracticeChars;
#endif
static_assert(sizeof(extraItems) / sizeof(extraItems[0]) == lastExtraPos - posKochFilter + 1,
              "extraItems[] must have one label per prefPos from posKochFilter to the last special case");

#ifdef CONFIG_TFT
themes MorsePreferences::themeList[] = {
  //  foreground  background  morse   ok      err     (M6 palette — tune on device)
  {0,      0,      0x073F, 0x3ECA, 0xFAC9},     // 0: Plain — cyan / green / red
  {0xFFFF, 0x09f3, 0xFEA0, 0x5F11, 0xFBCD},     // 1: Blues — gold / green / coral
  {0x3a08, 0xc616, 0x9963, 0x1BE7, 0xB943},     // 2: ePaper — ink red / deep green / deep red
  {0x18c2, 0xfd2a, 0x114C, 0x1325, 0xB0E3},     // 3: Mandarin — navy / dark green / dark red
  {0xd1a4, 0x0000, 0xFD80, 0x370E, 0xFA88},     // 4: Darkroom — amber / green / bright red
  {0x1eef, 0x10e2, 0x5F58, 0xAF08, 0xFAA8},     // 5: Veggie — turquoise / lime / red
  {0xf79d, 0xa0c3, 0xFE66, 0x6F53, 0xFC4C},     // 6: Garnet — gold / light green / coral
  {0x4a42, 0xff74, 0x034B, 0x14A8, 0xC163},     // 7: Lemonade — dark teal / green / deep red
  {0xf3e5, 0x01b0, 0x4E9C, 0x5F11, 0xFAED}      // 8: Complements — cyan / green / pink-red

};
#endif


///// used like a parameter, but not in parameter menuPtr


uint8_t MorsePreferences::loraBand = 0;                     // 0 = 433, 1 = 868, 2 = 920
uint32_t MorsePreferences::loraQRG = QRG433;                // for 70 cm band
uint8_t MorsePreferences::loraPower = 14;                   // default 14 dBm = 25 mW
boolean MorsePreferences::leftHanded = false;               // to flip screen for left-handed use in Pocket
boolean MorsePreferences::cn3Mechanical = false;            // CN3 connector: false = capacitive touch (default), true = mechanical paddle/key

  ///// stored in preferences, but not adjustable through preferences menu:

  uint8_t MorsePreferences::version_major = VERSION_MAJOR;
  uint8_t MorsePreferences::version_minor = VERSION_MINOR;

  uint8_t MorsePreferences::sidetoneVolume = 14;              // side tone volume, as a value between 0 and 19   0 -19
  extern const uint8_t MorsePreferences::volumeMin = 0;
  extern const uint8_t MorsePreferences::volumeMax = 19;

  uint8_t MorsePreferences::wpm = 15;                         // keyer speed in words per minute                  5 - 60
  extern const uint8_t MorsePreferences::wpmMin = 5;
  extern const uint8_t MorsePreferences::wpmMax = 60;

  uint8_t MorsePreferences::kochFilter = 5;                   // constrain output to characters learned according to Koch's method 2
  uint8_t MorsePreferences::kochCharsLength = 52;             // # of chars for Koch training
  uint8_t MorsePreferences::kochMinimum = 1;
  uint8_t MorsePreferences::kochMaximum = 52;
  String  MorsePreferences::customCharSet = "";               // a place to store the custom character set
  boolean MorsePreferences::useCustomChars = false;           // flag if we should use custom characters

  String  MorsePreferences::practiceCharSet = "";             // "Practice Set" character pool (CW Gen/Echo); own NVS key, unrelated to customCharSet above
  boolean MorsePreferences::usePracticeChars = false;          // flag: current CW Gen/Echo run should draw from practiceCharSet
  uint8_t MorsePreferences::previewCharIndex = 0;              // Koch Preview Char: picked index, runtime only

  uint8_t MorsePreferences::menuPtr = 1;                      // current position of menu
  uint8_t MorsePreferences::newMenuPtr = 1;                   // current position of menu when changed
  String  MorsePreferences::wlanSSID = "";                    // SSID for connecting to the Internet
  String  MorsePreferences::wlanPassword = "";                // password for connecting to WiFi router
  String  MorsePreferences::wlanTRXPeer = "";                 // peer Morserino for WiFI TRX
  String  MorsePreferences::wlanSSID1 = "";                    // SSID for connecting to the Internet
  String  MorsePreferences::wlanPassword1 = "";                // password for connecting to WiFi router
  String  MorsePreferences::wlanTRXPeer1 = "";                 // peer Morserino for WiFI TRX
  String  MorsePreferences::wlanSSID2 = "";                    // SSID for connecting to the Internet
  String  MorsePreferences::wlanPassword2 = "";                // password for connecting to WiFi router
  String  MorsePreferences::wlanTRXPeer2 = "";                 // peer Morserino for WiFI TRX
  String  MorsePreferences::wlanSSID3 = "";                    // SSID for connecting to the Internet
  String  MorsePreferences::wlanPassword3 = "";                // password for connecting to WiFi router
  String  MorsePreferences::wlanTRXPeer3 = "";                 // peer Morserino for WiFI TRX
  boolean MorsePreferences::useEspNow = false;                 // use Wifi for ESPNow broadcast mode?
  uint8_t MorsePreferences::wlanChoice = 0;                    // which of the 4 stored WLAN settings to use

  uint32_t MorsePreferences::fileWordPointer = 0;             // remember how far we have read the file in player mode / reset when loading new file
  touch_value_t MorsePreferences::tLeft = 20;                       // threshold for left paddle
  touch_value_t MorsePreferences::tRight = 20;                      // threshold for right paddle

  uint8_t MorsePreferences::vAdjust = DEFAULT_VADJUST;                    // correction value: 155 - 250


  uint8_t MorsePreferences::snapShots = 0;                    // keep track which snapshots are being used ( 0 .. 7, called 1 to 8)

  uint8_t MorsePreferences::boardVersion = 0;                 // which Morserino board version? v3 uses heltec Wifi Lora V2, V4 uses V2.1

  uint8_t MorsePreferences::oledBrightness = 255;

//////// variables for storing CW memories
char MorsePreferences::cwMem[8][48];                                            // to be stored as String objects in permamnent memory
uint8_t MorsePreferences::cwMemMask = 0;

//////// end of variables stored in preferences

//// temporary buffer for conversions, local to this file, and some other items neeeded for preference menus
char numBuffer[16];

String topLine; //topLine.reserve(20);
String itemLine; //itemLine.reserve(20);
const int topMax = 17;  const int elseMax = 13;
const String emptyLine = "                    ";

/// variables for managing snapshots
uint8_t MorsePreferences::memories[8];
uint8_t MorsePreferences::memCounter;
uint8_t MorsePreferences::memPtr = 0;

/// variables for managing multi-part file player
uint8_t  MorsePreferences::filePartCount = 0;
uint8_t  MorsePreferences::filePartSelected = 0;
FilePart MorsePreferences::fileParts[MAX_FILE_PARTS];
 


#ifdef CONFIG_SOUND_I2S
#define TONESOFTNESS posSidetoneShape,
#else
#define TONESOFTNESS
#endif
#define PREFPOS_COMMON_CORE posClicks, posPitch, TONESOFTNESS posTimeOut, posQuickStart, posOutputCase,
#ifdef CONFIG_SOUND_I2S
#define LINEOUT posLineOut,
#else
#define LINEOUT
#endif
#ifdef CONFIG_TFT
#define THEME posTheme,
#else
#define THEME
#endif
#ifdef CONFIG_SCROLL_FONT_SIZE
#define SCROLLFONT posScrollFont,
#else
#define SCROLLFONT
#endif
#ifdef CONFIG_CW_GAME
#define INVORIENT posInvaderOrient,
#else
#define INVORIENT
#endif
#ifdef CONFIG_USB_HOSTIO
#define USBOUT posUsbOut,
#else
#define USBOUT
#endif
#ifdef CONFIG_BLUETOOTH_KEYBOARD
#define BLUEUSE posBluetoothOut,         // what the BLE radio is for (keyboard, MIDI, serial protocol): a general setting
#define BLTAR posBluetoothARkey,         // how the keyboard types <AR>: only CW Keyer starts the BLE keyboard
#else
#define BLUEUSE
#define BLTAR
#endif
#ifdef CONFIG_QSO_BOT
#define QSOBOT posQsoBotLevel, posQsoBotContestType,
#else
#define QSOBOT
#endif
#ifdef WK_TARGET_PREF
#define WKTARGET posWkTarget,            // Pocket only: what the WinKeyer auto-detect starts (DESIGN.md §9.1 R1)
#else
#define WKTARGET
#endif
#ifndef CONFIG_AUDIO_A11Y
#define DECCHARS posDecoderChars,
#else
#define DECCHARS
#endif


// Inside a mode the operator scrolls through that mode's own settings first, then the general block - the
// mode's settings are the likeliest to be sought (Willi, V10 preference review B16, 2026-10-14). The general
// block is the same in every mode; Paddle Polar. / External Pol. close it (set-once hardware settings).
// Decoder Chars belongs to it (Willi, 2026-10-14): it decides how characters are decoded and shown wherever
// that happens, and which national letters the Practice Set picker offers. In the Echo Trainer lists the
// Echo settings come before the keyer settings, and the QSO Bot leads with its own two (same review).
#define PREFPOS_GENERAL PREFPOS_COMMON_CORE DECCHARS LINEOUT THEME SCROLLFONT posSerialOut, BLUEUSE
#define PREFPOS_PADDLES posPolarity, posExtPddlPolarity,

  prefPos MorsePreferences::keyerOptions[] =     { posCurtisMode, posCurtisBDahTiming, posCurtisBDotTiming, posACS,  posInterWordSpace, posLatency,
                                                   BLTAR USBOUT
                                                   PREFPOS_GENERAL PREFPOS_PADDLES
                                                 };
  prefPos MorsePreferences::generatorOptions[] = { posInterCharSpace, posInterWordSpace,
                                                   posRandomOption, posRandomLength, posPracticeChars, posRandomBoost, posCallLength, posCallContinent, posCallCommon, posAbbrevLength,  posWordLength,
                                                   posMaxSequence, posAutoStop, posGeneratorDisplay, posWordDoubler,
                                                   posKeyExternalTx, posLoraCwTransmit, posLoraChannel,
                                                   PREFPOS_GENERAL PREFPOS_PADDLES
                                                 };
 // Random QSO: the call sign settings shape the stations on the band (Length Calls, Calls Region, Call Prefixes);
 // Max # of Words still counts words but ends a run only after a complete QSO (Willi, 2026-12-08). Its Contest entry
 // also takes the QSO Bot's Contest Type for the exchange. Tone Shift does not act: the stations' pitch steps do.
#ifdef CONFIG_QSO_BOT
#define QSOGENCONTEST posQsoBotContestType,
#else
#define QSOGENCONTEST
#endif
 prefPos MorsePreferences::qsoGenOptions[] =     { posInterCharSpace, posInterWordSpace,
                                                   posCallLength, posCallContinent, posCallCommon,
                                                   posMaxSequence, posAutoStop, posGeneratorDisplay, posWordDoubler,
                                                   posKeyExternalTx, posLoraCwTransmit, posLoraChannel,
                                                   PREFPOS_GENERAL PREFPOS_PADDLES
                                                 };
 prefPos MorsePreferences::qsoGenContestOptions[] = { posInterCharSpace, posInterWordSpace,
                                                   posCallLength, posCallContinent, posCallCommon, QSOGENCONTEST
                                                   posMaxSequence, posAutoStop, posGeneratorDisplay, posWordDoubler,
                                                   posKeyExternalTx, posLoraCwTransmit, posLoraChannel,
                                                   PREFPOS_GENERAL PREFPOS_PADDLES
                                                 };
 // Tone Shift: the file's tone marker (<t>, \t, [t]) switches to the shifted pitch (pitch() in m32_v6.ino)
 prefPos MorsePreferences::playerOptions[] =     { posInterCharSpace, posInterWordSpace,
                                                   posMaxSequence, posAutoStop, posGeneratorDisplay, posRandomFile, posWordDoubler, posEchoToneShift,
                                                   posKeyExternalTx, posLoraCwTransmit, posLoraChannel,
                                                   PREFPOS_GENERAL PREFPOS_PADDLES
                                                 };

 prefPos MorsePreferences::echoPlayerOptions[] = { posInterCharSpace, posInterWordSpace,
                                                   posMaxSequence, posRandomFile, posEchoRepeats, posEchoDisplay, posEchoConf, posEchoToneShift, posSpeedAdapt, posEchoSpeedMax, posEchoThinkTime,
                                                   posCurtisMode, posCurtisBDahTiming, posCurtisBDotTiming, posACS,  posLatency,
                                                   PREFPOS_GENERAL PREFPOS_PADDLES
                                                 };

 prefPos MorsePreferences::echoTrainerOptions[]= { posInterCharSpace, posInterWordSpace,
                                                   posRandomOption, posRandomLength, posPracticeChars, posRandomBoost, posCallLength, posCallContinent, posCallCommon, posAbbrevLength,  posWordLength,
                                                   posMaxSequence, posEchoRepeats, posEchoDisplay, posEchoConf, posEchoToneShift, posSpeedAdapt, posEchoSpeedMax, posEchoThinkTime,
                                                   posCurtisMode, posCurtisBDahTiming, posCurtisBDotTiming, posACS,  posLatency,
                                                   PREFPOS_GENERAL PREFPOS_PADDLES
                                                 };

 prefPos MorsePreferences::kochGenOptions[] =    { posKochSeq, posCarouselStart,
                                                   posInterCharSpace,  posInterWordSpace, posRandomLength, posPracticeChars, posRandomBoost, posAbbrevLength,  posWordLength,
                                                   posMaxSequence, posAutoStop, posGeneratorDisplay, posWordDoubler,
                                                   posKeyExternalTx, posLoraCwTransmit, posLoraChannel,
                                                   PREFPOS_GENERAL PREFPOS_PADDLES
                                                 };

 prefPos MorsePreferences::kochEchoOptions[] =   { posKochSeq, posCarouselStart,
                                                   posInterCharSpace, posInterWordSpace, posRandomLength, posPracticeChars, posRandomBoost, posAbbrevLength,  posWordLength,
                                                   posMaxSequence, posEchoRepeats, posEchoDisplay, posEchoConf, posEchoToneShift, posSpeedAdapt, posEchoSpeedMax, posEchoThinkTime,
                                                   posCurtisMode, posCurtisBDahTiming, posCurtisBDotTiming, posACS,  posLatency,
                                                   PREFPOS_GENERAL PREFPOS_PADDLES
                                                 };

 prefPos MorsePreferences::loraTrxOptions[] =    { posCurtisMode, posCurtisBDahTiming, posCurtisBDotTiming, posACS,  posInterWordSpace, posLatency, posGeneratorDisplay,
                                                   posEchoToneShift, posKeyExternalTx, posLoraChannel, posExtAudioOnDecode,
                                                   PREFPOS_GENERAL PREFPOS_PADDLES
                                                 };

 prefPos MorsePreferences::wifiTrxOptions[] =    { posCurtisMode, posCurtisBDahTiming, posCurtisBDotTiming, posACS, posInterWordSpace, posLatency, posGeneratorDisplay, posEchoToneShift,
                                                   posKeyExternalTx, posLoraChannel, posExtAudioOnDecode,
                                                   PREFPOS_GENERAL PREFPOS_PADDLES
                                                 };

 // CW Trx: Key ext TX keys the transmitter here (keyOut(): morseTrx); Tone Shift does not act (not read for morseTrx)
 prefPos MorsePreferences::extTrxOptions[] =     { posCurtisMode, posCurtisBDahTiming, posCurtisBDotTiming, posACS, posInterWordSpace, posLatency,
                                                   posKeyExternalTx, posGoertzelBandwidth, posExtAudioOnDecode,
                                                   PREFPOS_GENERAL PREFPOS_PADDLES
                                                 };

#ifdef CONFIG_WINKEYER
 // WinKeyer: the CW Keyer's paddle settings stay the M32's (D7), plus the transmit gate. The general
 // block without Serial Output - the port belongs to the WinKeyer host while the mode runs.
 prefPos MorsePreferences::winKeyerOptions[] =   { WKTARGET posCurtisMode, posCurtisBDahTiming, posCurtisBDotTiming, posACS, posInterWordSpace, posLatency,
                                                   posKeyExternalTx,
                                                   PREFPOS_COMMON_CORE DECCHARS LINEOUT THEME SCROLLFONT BLUEUSE
                                                   PREFPOS_PADDLES
                                                 };
#endif

#ifdef CONFIG_QSO_BOT
 // The bot decodes the operator's key, not audio (no Bandwidth), and keeps its own pitch (no Tone Shift)
 prefPos MorsePreferences::qsoBotOptions[] =     { posQsoBotLevel, posQsoBotContestType,
                                                   posCurtisMode, posCurtisBDahTiming, posCurtisBDotTiming, posACS, posInterWordSpace, posLatency,
                                                   PREFPOS_GENERAL PREFPOS_PADDLES
                                                 };
#endif

 prefPos MorsePreferences::decoderOptions[] =    { posInterWordSpace, posGoertzelBandwidth, posExtAudioOnDecode,
                                                   PREFPOS_GENERAL PREFPOS_PADDLES
                                                 };

 // The order here is the order the user sees in the "All" preferences view
 // (i.e. when entering preferences from the start menu). Grouped per the
 // user manual's section structure: General -> Key/Paddles/Keyer -> Koch
 // sequence -> CW Generation -> Echo Trainer -> Transmitting/Decoding/QSO
 // Bot. The conditionally-compiled features (LINEOUT, THEME, INVORIENT,
 // BLUEUSE, BLTAR, USBOUT, QSOBOT) are macro-expanded into their groups so the order
 // stays stable across build configurations.
 prefPos MorsePreferences::allOptions[] =        { PREFPOS_COMMON_CORE DECCHARS LINEOUT THEME SCROLLFONT INVORIENT posSerialOut, BLUEUSE USBOUT posPolarity, posExtPddlPolarity,

                                                   posCurtisMode, posCurtisBDahTiming, posCurtisBDotTiming, posACS,  posLatency, BLTAR
                                                   posKochSeq, posCarouselStart,
                                                   posInterCharSpace, posInterWordSpace, posRandomOption, posRandomLength, posPracticeChars, posRandomBoost, posCallLength, posCallContinent, posCallCommon, posAbbrevLength,  posWordLength,
                                                   posMaxSequence, posAutoStop, posGeneratorDisplay, posRandomFile, posWordDoubler,
                                                   posEchoRepeats, posEchoDisplay, posEchoConf, posEchoToneShift, posSpeedAdapt, posEchoSpeedMax, posEchoThinkTime,
                                                   posKeyExternalTx, WKTARGET posLoraCwTransmit,
                                                   posLoraChannel,
                                                   posGoertzelBandwidth, posExtAudioOnDecode,
                                                   QSOBOT
#ifdef CONFIG_M32KIP
                                                   posKipPlayout, posKipMaxKeyer, posKipMaxManual,
                                                   posKipFirstExt, posKipHang, posKipGlitch, posKipPassPhrase,
#endif
                                                   posPlayerCall, posPlayerName, posResetScores,
#ifdef CONFIG_PRACTICE_STATS
                                                   posPracticeStatsOn,
#endif
                                                 };

#ifdef CONFIG_M32KIP
 // Remote Rig runs its own loop and offers no preferences gesture, so this list matters only to tools reading the
 // current mode's parameters; the settings are reached on the device through the "All" view above. No paddles.
 prefPos MorsePreferences::kipRigOptions[] =     { posKipPlayout, posKipMaxKeyer, posKipMaxManual,
                                                   posKipFirstExt, posKipHang,
                                                   PREFPOS_GENERAL
                                                 };
 // Remote Keyer is the CW Keyer plus a link: the keyer's own settings, and nothing that keys a local transmitter or
 // decodes received audio (the Keyer unit forces noTx, D12d). No BLT <AR>: the BLE keyboard is a CW Keyer feature.
 prefPos MorsePreferences::kipKeyerOptions[] =   { posCurtisMode, posCurtisBDahTiming, posCurtisBDotTiming, posACS, posInterWordSpace, posLatency,
                                                   posKipGlitch, posKipPassPhrase,
                                                   PREFPOS_GENERAL PREFPOS_PADDLES
                                                 };
 // Same as kipKeyerOptions, but led by the remote rig's own settings (D17). Used only while the link is up AND the
 // rig answers configuration requests: the operator sees what they can change at the far end first, then their own.
 prefPos MorsePreferences::kipKeyerRigOptions[] = { posRigDelay, posRigLimitKyr, posRigLimitSK,
                                                    posRigFirstExt, posRigHang,
                                                    posCurtisMode, posCurtisBDahTiming, posCurtisBDotTiming, posACS, posInterWordSpace, posLatency,
                                                    posKipGlitch, posKipPassPhrase,
                                                    PREFPOS_GENERAL PREFPOS_PADDLES
                                                  };
#ifdef REMOTE_WINKEYER
 // Remote WinKeyer (DESIGN.md §9.1 R8): WinKeyer's list without Key ext TX - the local transmitter is never keyed
 // here (D12d) - plus Remote Keyer's Glitch Filter and Pass Phrase. The rig's own settings lead the second list,
 // used while a link is up to a rig that answers configuration requests (D17), exactly as in Remote Keyer.
 prefPos MorsePreferences::remoteWinKeyerOptions[] =    { WKTARGET posCurtisMode, posCurtisBDahTiming, posCurtisBDotTiming, posACS,
                                                          posInterWordSpace, posLatency, posKipGlitch, posKipPassPhrase,
                                                          PREFPOS_COMMON_CORE DECCHARS LINEOUT THEME SCROLLFONT BLUEUSE
                                                          PREFPOS_PADDLES
                                                        };
 prefPos MorsePreferences::remoteWinKeyerRigOptions[] = { posRigDelay, posRigLimitKyr, posRigLimitSK, posRigFirstExt, posRigHang,
                                                          WKTARGET posCurtisMode, posCurtisBDahTiming, posCurtisBDotTiming, posACS,
                                                          posInterWordSpace, posLatency, posKipGlitch, posKipPassPhrase,
                                                          PREFPOS_COMMON_CORE DECCHARS LINEOUT THEME SCROLLFONT BLUEUSE
                                                          PREFPOS_PADDLES
                                                        };
int MorsePreferences::remoteWinKeyerOptionsSize    = SizeOfArray(MorsePreferences::remoteWinKeyerOptions);
int MorsePreferences::remoteWinKeyerRigOptionsSize = SizeOfArray(MorsePreferences::remoteWinKeyerRigOptions);
#endif
int MorsePreferences::kipRigOptionsSize      = SizeOfArray(MorsePreferences::kipRigOptions);
int MorsePreferences::kipKeyerOptionsSize    = SizeOfArray(MorsePreferences::kipKeyerOptions);
int MorsePreferences::kipKeyerRigOptionsSize = SizeOfArray(MorsePreferences::kipKeyerRigOptions);
#endif

prefPos *MorsePreferences::currentOptions = MorsePreferences::allOptions;

int MorsePreferences::keyerOptionsSize = SizeOfArray(MorsePreferences::keyerOptions);
int MorsePreferences::generatorOptionsSize = SizeOfArray(MorsePreferences::generatorOptions);
int MorsePreferences::qsoGenOptionsSize = SizeOfArray(MorsePreferences::qsoGenOptions);
int MorsePreferences::qsoGenContestOptionsSize = SizeOfArray(MorsePreferences::qsoGenContestOptions);
int MorsePreferences::playerOptionsSize = SizeOfArray(MorsePreferences::playerOptions);
int MorsePreferences::echoPlayerOptionsSize = SizeOfArray(MorsePreferences::echoPlayerOptions);
int MorsePreferences::echoTrainerOptionsSize = SizeOfArray(MorsePreferences::echoTrainerOptions);
int MorsePreferences::kochGenOptionsSize = SizeOfArray(MorsePreferences::kochGenOptions);
int MorsePreferences::kochEchoOptionsSize = SizeOfArray(MorsePreferences::kochEchoOptions);
int MorsePreferences::loraTrxOptionsSize = SizeOfArray(MorsePreferences::loraTrxOptions);
int MorsePreferences::wifiTrxOptionsSize = SizeOfArray(MorsePreferences::wifiTrxOptions);
int MorsePreferences::extTrxOptionsSize = SizeOfArray(MorsePreferences::extTrxOptions);
#ifdef CONFIG_WINKEYER
int MorsePreferences::winKeyerOptionsSize = SizeOfArray(MorsePreferences::winKeyerOptions);
#endif
#ifdef CONFIG_QSO_BOT
int MorsePreferences::qsoBotOptionsSize = SizeOfArray(MorsePreferences::qsoBotOptions);
#endif
int MorsePreferences::decoderOptionsSize = SizeOfArray(MorsePreferences::decoderOptions);
int MorsePreferences::allOptionsSize = SizeOfArray(MorsePreferences::allOptions);


int currentOptionSize;

extern double voltage_raw;
extern int16_t volt;

// Repaint the preferences screen in place after the theme (or Font Size) changed underneath it -
// from the config tool, or by the live preview while Theme itself is being adjusted: the same
// layout, with the ">" marker while a value is being adjusted. Drawn only, not announced: the
// entry on screen did not change, so there is nothing new to say or to send.
static void repaintPreferencesScreen(prefPos pos, boolean adjusting) {
    MorseOutput::clearDisplay();
    MorsePreferences::displayKeyerPreferencesMenu(pos, false);
    MorseOutput::printOnScroll(2, adjusting ? INVERSE_BOLD : REGULAR, 0, adjusting ? ">" : " ");
}

////// setup preferences ///////

// Where the preferences menu opens. Normally it resumes wherever the operator last was - which is why
// prefPos 1 ("Tone Softness" on a Pocket with I2S sound) greets you after a boot. A caller can ask for a
// particular entry instead, for one opening only: Remote Keyer does, so the remote rig's settings are not
// merely first in the LIST but actually the first thing on SCREEN (D17).
static int prefsOpenAt = -1;

#ifdef CONFIG_M32KIP
void MorsePreferences::startPreferencesAt(prefPos pos) { prefsOpenAt = (int) pos; }
#endif

boolean MorsePreferences::setupPreferences(uint8_t atMenu) {
  // enum morserinoMode {morseKeyer, loraTrx, morseGenerator, echoTrainer, shutDown, morseDecoder, invalid };
  static int oldPos = -1;                   // nothing used yet: open at the top of the list
  if (prefsOpenAt >= 0) { oldPos = prefsOpenAt; prefsOpenAt = -1; }
  int t;

  int ptrIndex, ptrMax;
  prefPos posPtr;

  m32state = preferences_loop;
  ptrMax = currentOptionSize;

  ///// we should check here if the old ptr (oldIndex) is contained in the current preferences collection (currentOptions)
  ///// If not (or nothing was used yet), open at the top: inside a mode that is the mode's own first setting (B16).
  ptrIndex = 0;
  for (int i = 0; i < ptrMax; ++i) {
      if (currentOptions[i] == oldPos) {
          ptrIndex = i;
          break;
      }
  }
  posPtr = currentOptions[ptrIndex];
  keyOut(false, true, 0, 0);                // turn the LED off, unkey transmitter, or whatever; just in case....
  keyOut(false,false, 0, 0);
  displayKeyerPreferencesMenu(posPtr);
  MorseOutput::printOnScroll(2, REGULAR, 0,  " ");

  while (true) {                            // we wait for single click = selection or long click = exit - or single or long click or FN button, or for a serial event
        serialEvent();
#ifdef CONFIG_AUDIO_A11Y
        MorseVoice::tick();                 // drive async preference-label/value announcements
#endif
        if (goToMenu) {
            MorseJSON::jsonActivate(ACT_EXIT);
            goToMenu = false;
            goto exitFromHere;
        }
#ifdef CONFIG_M32KIP
        // The rig's settings are only shown while a link is up (D17). If it drops, leave at once rather than let
        // the operator edit values that can no longer be sent anywhere - and rather than wait for a timeout.
        if ((currentOptions == MorsePreferences::kipKeyerRigOptions
#ifdef REMOTE_WINKEYER
             || currentOptions == MorsePreferences::remoteWinKeyerRigOptions
#endif
            ) && !MorseKipKeyer::linked())
            goto exitFromHere;
#endif
        Buttons::modeButton.Update();
        switch (Buttons::modeButton.clicks) {            // button was clicked
          case 1:     if (adjustKeyerPreference(posPtr))
                         goto exitFromHere;
                      break;
          case -1:    //////// long press indicates we are done with setting preferences - check if we need to store some of the preferences

          exitFromHere: Buttons::modeButton.clicks = 0;   // swallow the long-press that ended preferences, so the
                        // mode we return to doesn't read this same stale -1 as its own exit gesture
                        // (ClickButton fires long-press while still held, then leaves `clicks` at -1
                        // until the release resolves ~20-270ms later - see ClickButton.cpp:97-133)
                        if (MorsePreferences::useCustomChars && MorsePreferences::customCharSet.length() == 0) {
                            // Bootstrap only: pull from the file player exclusively when no
                            // custom set is active yet (mirrors handleKochSequence()'s guard).
                            // Previously ran unconditionally on every preferences exit, which
                            // silently replaced an already-active custom set (however it was
                            // set - on-device, the web tool's direct text field, ...) with
                            // whatever /player.txt currently contains, even when the exit was
                            // triggered by an unrelated preference change. Found via user
                            // testing: exiting after changing Interword Space alone discarded
                            // a working custom sequence.
                            String chars = getCustomChars(); //// get custom characters
                            if (chars.length() > 0)
                                koch.setCustomChars(chars);
                            // else: an empty re-upload keeps the previously active custom
                            // set/bounds rather than silently wiping a working configuration
                        }
                        if (protocolActive() && posPtr < posKochFilter)
                            MorseJSON::jsonActivate(ACT_EXIT);

#ifdef CONFIG_M32KIP
                        // D17 decision 2: a set may still be in flight, and the rig commits it to NVS - a flash
                        // erase - as soon as it has a moment with the key up. This is the one window where that
                        // could collide with keying, because the operator is about to key again. Hold briefly so
                        // the rig gets its quiet moment first. Bounded, so a lost reply cannot hang the exit.
                        for (uint8_t waited = 0; waited < 5 && MorseKipKeyer::rigCfgPending(); waited++)
                            delay(10);
#endif
                        writePreferences("morserino");
                        MorseOutput::clearDisplay();
                        //DEBUG("Exiting preferences menu\n");
                        //delay(200);
                        return false;
                        break;
          }

          Buttons:: volButton.Update();                 // FN button
          switch (Buttons:: volButton.clicks) {         // was clicked
            case 1:     // recall snapshot
                        if (MorsePreferences::recallSnapshot()) {
                          writePreferences("morserino");
                          if (protocolActive()) {
                              MorseJSON::jsonActivate(ACT_RECALLED);
                              //delay(1000);     // to allow the user to see/hear the "recalled" message on the display before we switch back to the main menu
                          }
                        }
                        //else if(m32protocol)
                        //  MorseJSON::jsonActivate(ACT_CANCELLED);
                        return true;
                        break;
            case 2:     MorseOutput::decreaseBrightness();
                        displayKeyerPreferencesMenu(posPtr);
                        break;
            case -1:    //store snapshot
                        if (MorsePreferences::storeSnapshot(atMenu)) {
                          // writePreferences("morserino"); now in writePreferences()
                          if (protocolActive())
                              MorseJSON::jsonActivate(ACT_SET);
                        }
                        else if (protocolActive())
                          MorseJSON::jsonActivate(ACT_CANCELLED);
                        while(Buttons:: volButton.clicks)
                          Buttons:: volButton.Update();
                        return false;
                        break;
          }


          //// display the value of the preference in question

         if ((t=checkEncoder())) {
            MorseOutput::pwmClick(MorsePreferences::sidetoneVolume);         /// click
            ptrIndex = (ptrIndex +ptrMax + t) % ptrMax;
            posPtr = currentOptions[ptrIndex];
                                                             // remember menu position
            oldPos = posPtr;

            displayKeyerPreferencesMenu(posPtr);
            MorseOutput::printOnScroll(2, REGULAR, 0, " ");

            MorseOutput::refreshDisplay();
          }    // end if (encoderPos)
          if (MorseOutput::takeRepaintRequest())       // theme changed underneath us, e.g. from the config tool
              repaintPreferencesScreen(posPtr, false);
#ifdef CONFIG_MCP73871
          MorseOutput::checkPowerpathState();
          MorseOutput::updateBatteryDisplay();
#endif
          checkShutDown(false);         // check for time out
  } // end while - we leave as soon as the button has been pressed long
}   // end function setupKeyerPreferences()


//////// Display the preferences menu - we display the following preferences

//// new way of displaying it

void MorsePreferences::displayKeyerPreferencesMenu(prefPos pos, boolean announce) {
  const int maxLength = 14;

  // MorseOutput::clearDisplay();

  if (pos < posKochFilter)
    topLine = "Set Preferences:";
  else if (pos < posLoraBand)
    topLine = "Set Lesson #:";
  else if (pos < posSnapRecall)
    topLine = "Config LoRa:";
  else if (pos < posVAdjust)
    topLine = "Manage Snapshots:";
  else if (pos < posHwConf)
    topLine = "Calibrate Voltage";
  else if (pos == posHwConf)
    topLine = "Hardware Config.";
#ifdef CONFIG_PRACTICE_STATS
  else if (pos == posPracticeStatsOn)
    topLine = "Practice Stats:";
#endif
  else if (pos == posPracticeChars)              // nestled among the "Set Preferences:" items, in allOptions
                                                 // and in the four generator/echo/koch option sets
    topLine = "Set Preferences:";
#ifdef CONFIG_M32KIP
  else if (pos == posKipPassPhrase ||            // sits with the remote-keying settings it belongs to
           (pos >= posRigDelay && pos <= posRigHang))   // the remote rig's own settings (D17): they fell through
    topLine = "Set Preferences:";                        // to "Player & Scores:" below (TODO B12)
#endif
  else
    topLine = "Player & Scores:";

  topLine += emptyLine.substring(0,topMax - topLine.length());
  MorseOutput::clearStatusLine();
  MorseOutput::clearScrollLines();
  MorseOutput::printOnStatusLine( true, 0, topLine);

  itemLine = (pos <= posSerialOut ? MorsePreferences::pliste[pos].parName : extraItems[pos-posKochFilter]);
  itemLine += emptyLine.substring(0,maxLength - itemLine.length());
  MorseOutput::printOnScroll(1, BOLD, 0, itemLine);
  // a11y: the heading + value are announced together by displayValueLine() (called next).
  displayValueLine(pos, itemLine, false, true, announce);
}

/// posKochFilter, posLoraBand, posLoraQRG, posSnapRecall, posSnapStore,  posVAdjust, posScreen, posHwConf



// delay() that keeps the voice engine turning, so a message shown with a plain delay() is
// actually heard while it is on screen instead of only after control returns to a loop that
// polls tick(). Same shape as splashPause() in m32_v6.ino. Defined for every build - it is
// called from adjustKeyerPreference(), which is not a11y-only - and is a plain delay() where
// there is no voice engine to turn.
void MorsePreferences::voicedPause(uint32_t ms) {
#ifdef CONFIG_AUDIO_A11Y
    uint32_t start = millis();
    do { MorseVoice::tick(); delay(5); } while (millis() - start < ms);
#else
    delay(ms);
#endif
}

#ifdef CONFIG_AUDIO_A11Y
/// a11y: speak a preference value.
/// Most value lines are one clip, looked up whole. The dynamic ones are assembled at runtime
/// from a number and/or a character, so no clip can exist for the finished string -- those are
/// COMPOSED from number / character atoms instead (see voiceCharLookup[] in voice_clips.h).
/// Without this they were simply silent, which left a blind operator unable to tell which Koch
/// lesson, or which snapshot slot, they were about to select.
/// The total ("of 51") is spoken on entry only: it never changes while the encoder turns, and
/// repeating it on all 51 detents makes the list far slower to scan by ear.
static boolean a11yFresh;                                  // next clip starts a new utterance?

static void a11ySay(const String& text) {
    if (a11yFresh) { MorseVoice::announce(text); a11yFresh = false; }
    else             MorseVoice::announceMore(text);
}

static void announceValue(prefPos pos, const String& valueLine, boolean withTotal) {
    switch (pos) {
      case posKochFilter:                                  // "21 of 51, Yankee"
        // Built from the live values, not by parsing the display string: the character has to
        // be the RAW one (koch.getNewChar(), before cleanUpProSigns) for the prosign clips to
        // match, and this stays correct if the value-line format is ever reworded.
        a11ySay(String(MorsePreferences::kochFilter));
        if (withTotal) { a11ySay("of"); a11ySay(String(MorsePreferences::kochMaximum)); }
        MorseVoice::announceMoreChar(koch.getNewChar());
        return;
      case posSnapRecall:
      case posSnapStore:
        if (valueLine.startsWith("Snapshot ")) {           // else "NO SNAPSHOTS" / "Cancel ..." -- one clip
            a11ySay("Snapshot");
            a11ySay(valueLine.substring(9));               // idFor() trims the value-line padding
            return;
        }
        break;
      case posVAdjust: {                                   // "3 point 9 8 0 volts": the integer atoms stop at
        int mv = valueLine.toInt();                        // 250, so the millivolts after the point are spelled
        if (mv > 1000) {                                   // digit by digit - exactly what the display shows
            a11ySay(String(mv / 1000));
            a11ySay("point");
            a11ySay(String((mv / 100) % 10));
            a11ySay(String((mv / 10) % 10));
            a11ySay(String(mv % 10));
            a11ySay("volts");
            return;
        }
        break;
      }
      case posPracticeChars:
        if (MorsePreferences::practiceCharSet.length()) {  // else "(not set)" -- one clip
            a11ySay(String(MorsePreferences::practiceCharSet.length()));
            a11ySay("characters");
            return;
        }
        break;
#ifdef CONFIG_M32KIP
      case posKipHang: {                                   // "250 milliseconds", "1 thousand 250 milliseconds" (D16)
        // Composed from the number atoms (0-60, 65-250 in 5s), which is all the voice store has room for:
        // "1 thousand 250", "2 thousand 3 hundred 50".
        uint16_t ms = (uint16_t)(MorsePreferences::pliste[posKipHang].value * 50u);
        if (ms >= 1000) { a11ySay(String(ms / 1000)); a11ySay("thousand"); }
        uint16_t r = ms % 1000;
        if (r > 250) {
            a11ySay(String(r / 100)); a11ySay("hundred");
            if (r % 100) a11ySay(String(r % 100));
        } else if (r || ms < 1000) {
            a11ySay(String(r));
        }
        a11ySay("milliseconds");
        return;
      }
#endif
      default:
        break;
    }
    a11ySay(valueLine);                                    // everything else: the whole line is one clip
}
#endif

void MorsePreferences::displayValueLine(prefPos pos, const String& itemText, boolean jsonOnly, boolean withHeading, boolean announce) {
    String valueLine; valueLine.reserve(20);
    const String emptyLine = "                    ";
    const int maxLength = 14;
    String jsonValueLine; jsonValueLine.reserve(48);
    String item; item.reserve(18);
    int value;


    value = pos <= posSerialOut ? (int) pliste[pos].value : getValue(pos);
    valueLine = (pos <= posSerialOut ? (pliste[pos].isMapped ? pliste[pos].mapping[pliste[pos].value] : String(pliste[pos].value)) : getValueLine(pos));
    if (pos == posMaxSequence && pliste[pos].value == 0)                  /// we do a "mapping" for 0 here
        valueLine = "Unlimited";
#ifdef CONFIG_AUDIO_A11Y
    if (!jsonOnly && announce) {                                          // a11y: heading+value on entry, value-only when adjusting
        a11yFresh = true;
        if (withHeading) {                                               // extraItems have no pliste[] entry:
            MorseVoice::announce(pos <= posSerialOut                     // they announce by their display label
                                   ? (pliste[pos].spokenName ? String(pliste[pos].spokenName)
                                                             : String(pliste[pos].parName))
                                   : itemText);
            a11yFresh = false;
        }
        announceValue(pos, valueLine, withHeading);                      // totals on entry only
    }
#endif
#ifdef CONFIG_M32KIP
    if (pos == posKipMaxKeyer || pos == posKipMaxManual)                // display-only unit suffixes, as Think Time below
        valueLine += "s";
    if (pos == posKipGlitch || pos == posKipFirstExt)
        valueLine += "ms";
    if (pos == posKipHang)                                              // 50 ms steps, shown in ms (D16)
        valueLine = String(pliste[posKipHang].value * 50) + " ms";
#endif
    if (pos == posEchoThinkTime)                                        // display-only unit suffix: kept out of the
        valueLine += "s";                                                // a11y announce above so it still speaks the bare
                                                                           // number, matching the existing integer atoms
    if (valueLine.length() < maxLength)             // guard: for a >14-char value the subtraction wraps
        valueLine += emptyLine.substring(0,maxLength - valueLine.length());  // unsigned and appends the whole emptyLine

    if (protocolActive() && announce) {
      jsonValueLine = valueLine;
      jsonValueLine.trim();
      switch (pos) {
        case posKochFilter:
                item = "Select Lesson";
                break;
        case posSnapRecall:
                item = "Recall Snapshot";
                break;
        case posSnapStore:
                item = "Store Snapshot";
                break;
        default:
                item = itemText;
                item.trim();
                break;
      }
      if (pos < posKochFilter || pos == posSnapRecall || pos == posSnapStore) {
          MorseJSON::jsonConfigShort(item, value, jsonValueLine);
      }
      else if (pos == posKochFilter)
          MorseJSON::jsonMenu(MorseMenu::getMenuPath(MorsePreferences::menuPtr) + "/" + jsonValueLine, (unsigned int) MorsePreferences::menuPtr,
              (m32state == menu_loop ? false : true), MorseMenu::isRemotelyExecutable(MorsePreferences::menuPtr));
    }
    if (! jsonOnly) {
      if (pos == posSnapStore) {
        uint8_t mask = 1;
        mask = mask << MorsePreferences::memPtr;
        MorseOutput::printOnScroll(2, MorsePreferences::snapShots & mask ? BOLD : REGULAR, 1, valueLine);
        }
      else
        MorseOutput::printOnScroll(2, REGULAR, 1, valueLine);
    }
}

int MorsePreferences::getValue(prefPos pos) {     /// a value to return for m32protocol
  switch (pos) {
    case posKochFilter:
          return (int) MorsePreferences::kochFilter;
          break;
    case posSnapRecall:
          if (MorsePreferences::memCounter && MorsePreferences::memPtr != MorsePreferences::memCounter)
            return MorsePreferences::memories[MorsePreferences::memPtr] +1;
          break;
    case posSnapStore:
          if (MorsePreferences::memPtr < 8)
            return MorsePreferences::memPtr+1;
          break;
  }
  return 0;
}

String MorsePreferences::getValueLine(prefPos pos) {
  String str; str.reserve(14);
  uint8_t mask;
  const int a = (int) QRG433;
  const int b = (int) QRG866;
  const int c = (int) QRG920;
  const char* const milliWatt[] = {"10", "12.5", "16", "20", "25", "32", "40", "50", "63", "80", "100"};

  switch (pos) {
    case posPlayerCall:
    case posPlayerName: {
        Preferences pp; pp.begin("morserino", true);
        str = pp.getString(pos == posPlayerCall ? "playerCall" : "playerName", "");
        pp.end();
        if (str.length() == 0) str = "(not set)";
        break;
    }
    case posResetScores:
        str = "clear all";
        break;
#ifdef CONFIG_M32KIP
    case posKipPassPhrase:                              // write-only: whether one is set, never what it is
        str = MorsePreferences::kipPsk.length() >= 12 ? "(set)" : "(not set)";
        break;
    // The remote rig's settings (D17). The values live on the OTHER device - these come from the cache the Keyer
    // keeps, which is seeded at link-up and corrected by the rig's own reply to every set. Each is formatted
    // exactly as its local twin in pliste[], so an operator sees the same words at both ends.
    case posRigDelay: {
        uint8_t v = MorseKipKeyer::rigCfgValue(0);
        uint16_t ms = MorsePreferences::kipPlayoutMs(v);
        str = ms ? (String(ms) + " ms") : String("Adaptive");
        break;
    }
    case posRigLimitKyr:
        str = String(MorseKipKeyer::rigCfgValue(1)) + "s";
        break;
    case posRigLimitSK:
        str = String(MorseKipKeyer::rigCfgValue(2)) + "s";
        break;
    case posRigFirstExt:
        str = String(MorseKipKeyer::rigCfgValue(3)) + "ms";
        break;
    case posRigHang:
        str = String(MorseKipKeyer::rigCfgValue(4) * 50) + " ms";
        break;
#endif
#ifdef CONFIG_PRACTICE_STATS
    case posPracticeStatsOn:
        str = MorsePracticeStats::enabled() ? "On" : "Off";
        break;
#endif
    case posPracticeChars:
        if (MorsePreferences::practiceCharSet.length() == 0)
            str = "(not set)";
        else {
            sprintf(numBuffer, "%d chars", MorsePreferences::practiceCharSet.length());
            str = String(numBuffer);
        }
        break;
    case posKochFilter:
      str = cleanUpProSigns(koch.getNewChar());
      // "N-M: x": lesson N of M total (kochMaximum tracks the active sequence's
      // lesson count, incl. the LICW carousel window), then the new character.
      // Kept compact: the OLED value line is printed at column 1 of a 14-char line,
      // so only 13 columns are usable, and a prosign character costs 4 of them.
      // NOT a slash: this value line is also emitted over the serial protocol as the
      // last element of getMenuPath() + "/" + value, and the protocol defines menu
      // path elements as slash-separated (M32 Protocol.md) - a "/" here would split
      // the leaf into two bogus elements for every lesson.
      sprintf(numBuffer, "%2i-%d: %s", MorsePreferences::kochFilter, MorsePreferences::kochMaximum, str.c_str());
      str = String(numBuffer);
      break;
    case posLoraBand:
      switch (MorsePreferences::loraBand) {
          case 0: str = "433 MHz";
                  break;
          case 1: str = "868 MHz";
                  break;
          case 2: str = "920 MHz";
                  break;
      }
      break;
    case posLoraQRG:
      sprintf(numBuffer, "%6d kHz", MorsePreferences::loraQRG / 1000);
      str = String(numBuffer);
      switch (MorsePreferences::loraQRG) {
         case a:
         case b:
         case c: str += " DEF";
      }
      break;
    case posSnapRecall:
      if (MorsePreferences::memCounter) {
        if (MorsePreferences::memPtr == MorsePreferences::memCounter)
          str = "Cancel Recall";
        else {
          sprintf(numBuffer, "Snapshot %d", MorsePreferences::memories[MorsePreferences::memPtr] +1);
          str = String(numBuffer);
        }
      }
      else
        str = "NO SNAPSHOTS";
      break;
    case posSnapStore:
      mask = 1; mask = mask << MorsePreferences::memPtr;
      if (MorsePreferences::memPtr == 8)
        str = "Cancel Store";
      else {
        sprintf(numBuffer, "Snapshot %d", MorsePreferences::memPtr+1);
        str = String(numBuffer);
      }
      break;
    case posVAdjust:
    #ifdef CONFIG_BATMEAS_PIN
      // (reading - 200 + MorsePreferences::vAdjust)
      //DEBUG("Voltage raw: " + String(voltage_raw));
      //DEBUG("VAdjust: " + String(MorsePreferences::vAdjust));
      //volt = (int16_t)((voltage_raw * MorsePreferences::vAdjust) / DEFAULT_VADJUST) * 3.43 ; 
      //DEBUG("Volt: " + String(volt));
    #else
    #ifndef ARDUINO_heltec_wifi_kit_32_V3
      volt = (int16_t) (voltage_raw *  (MorsePreferences::vAdjust * VOLT_CALIBRATE));   // recalculate millivolts for new adjustment
      //DEBUG("Voltage raw: " + String(voltage_raw));
      //DEBUG("VAdjust: " + String(MorsePreferences::vAdjust));
      //DEBUG("Volt: " + String(volt));
      #else
      // (reading - 200 + MorsePreferences::vAdjust)
      volt = (int16_t) (voltage_raw - 200 + MorsePreferences::vAdjust) * VOLT_CALIBRATE;
     #endif
    #endif
      sprintf(numBuffer, "%4d mV", volt);
      str = String(numBuffer);
      break;

    case posHwConf:
      switch (hwConf) {
        case 1:   str = "Calibr. Batt.";
                  break;
        case 2:   str = "Flip Screen";
                  break;
        case 3:   str = "Reset Defaults";
                  break;
#ifndef LORA_DISABLED
        case 4:   str = "LoRa Config.";
                  break;
#endif
#ifdef CONFIG_CN3_PADDLE
        case HWCONF_CN3_SLOT:
                  str = MorsePreferences::cn3Mechanical ? "CN3: Mechan." : "CN3: Touch";
                  break;
#endif
        default:  str = "Cancel";
                  break;
        }
      break;
    case posLoraPower:
      str = milliWatt[MorsePreferences::loraPower - 10];
      str += " mW";
  }
  return str;
}

//// confirmation dialog for deleting a snapshot – mimics the normal preference UI
boolean MorsePreferences::confirmDelete(uint8_t ptr)  {
    const String emptyLine = "                    ";
    const int maxLength = 18;
    String valueLine;
    int8_t t;
    uint8_t choice = 0;                     // 0 = No, 1 = Yes
    const char* options[] = {"No", "Yes"};

    // set up the display just like displayKeyerPreferencesMenu does
    MorseOutput::clearStatusLine();
    MorseOutput::clearScrollLines();
    MorseOutput::printOnStatusLine(true, 0, "Manage Snapshots:");
    uint8_t snapNumber = MorsePreferences::memories[ptr];
    String itemLine = "Delete Snapshot" + String(snapNumber +1) + "?";
    itemLine += emptyLine.substring(0, maxLength - itemLine.length());
    MorseOutput::printOnScroll(1, BOLD, 0, itemLine);

    // show initial value with ">" cursor
    valueLine = String(options[choice]);
    valueLine += emptyLine.substring(0, maxLength - valueLine.length());
    MorseOutput::printOnScroll(2, REGULAR, 1, valueLine);
    if (protocolActive())                   // was ungated (pre-tee, un-handshaken USB received it) — see DESIGN.md
        MorseJSON::jsonConfigShort(itemLine, choice, options[choice]);
    MorseOutput::printOnScroll(2, INVERSE_BOLD, 0, ">");

    while (true) {
        serialEvent();
        if (goToMenu) {
            MorseJSON::jsonActivate(ACT_EXIT);
            goToMenu = false;
            return false;
        }
//#ifdef INTERNAL_PULLUP
//        pinMode(modeButtonPin, INPUT_PULLUP);
//#else
//        pinMode(modeButtonPin, INPUT);
//#endif
        Buttons::modeButton.Update();
        switch (Buttons::modeButton.clicks) {
          case -1 : // long press = cancel
                    return false;
          case  1 : // short press = confirm current selection
                    return (choice == 1);
        }

        if ((t = checkEncoder())) {
            MorseOutput::pwmClick(MorsePreferences::sidetoneVolume);
            choice = (choice + 1) % 2;      // toggle between 0 and 1
            valueLine = String(options[choice]);
            valueLine += emptyLine.substring(0, maxLength - valueLine.length());
            MorseOutput::printOnScroll(2, REGULAR, 1, valueLine);
            if (protocolActive())
                MorseJSON::jsonConfigShort(itemLine, choice, options[choice]);

        }
    }
}
//// function to adjust the selected preference

// --- Phase E: player identity entry + game-score reset (preferences actions) ---
static const uint8_t IDENT_MAX_LEN = 8;   // matches FTP_MAX_IDENT_LEN (player call/name)

void MorsePreferences::editPlayerIdentity(prefPos pos) {
    const bool  isCall = (pos == posPlayerCall);
    const char *key    = isCall ? "playerCall" : "playerName";
    Preferences p;
    p.begin("morserino", true);
    String cur = p.getString(key, "");
    p.end();
    char buf[IDENT_MAX_LEN + 1];
    MorseTextEntry::enterText(isCall ? "Call Sign:" : "Op Name:", buf, IDENT_MAX_LEN,
                              isCall ? MorseTextEntry::CHARSET_CALLSIGN
                                     : MorseTextEntry::CHARSET_NAME,
                              cur.c_str(), false, nullptr,
                              true);    // a11y: upper case here is a letter, not a prosign code
    p.begin("morserino", false);
    p.putString(key, buf);
    p.end();
    Buttons::modeButton.clicks = 0;   // swallow the long-press that ended entry
    Buttons::volButton.clicks  = 0;
}

#ifdef CONFIG_M32KIP
// --- Remote keying pass phrase (M32KIP) ---
// The third way in, beside the Config WiFi web form and PUT kip/psk: none of them needs another device's browser
// or a computer, and this one needs neither. Write-only like the other two - entry starts empty, the stored phrase
// is never shown, and an empty or too short entry leaves it unchanged (fail safe: a stray long-press must not
// wipe a working key). The character set is lower case, digits and . , : - / = ? @ + only: those are the
// characters the Accessibility Edition can speak as themselves (upper case letters are prosign codes there).
static const uint8_t KIP_PSK_MIN = 12;   // MorseKipKeyer/MorseKipRig refuse a shorter key, and so does PUT kip/psk
static const uint8_t KIP_PSK_MAX = 32;   // on-device entry only; the web form and the protocol accept longer ones

// Show a short result and keep the voice running while it is up - a bare delay() would leave the
// Accessibility Edition mute and swallow a button press.
static void showKipResult(const String &line1, const String &line2) {
    MorseOutput::clearScrollLines();
    MorseOutput::printOnScroll(1, BOLD, 0, line1);
    if (line2.length()) MorseOutput::printOnScroll(2, REGULAR, 0, line2);
    MorseOutput::refreshDisplay();
    uint32_t until = millis() + 1500;
    while ((int32_t)(millis() - until) < 0) {
#ifdef CONFIG_AUDIO_A11Y
        MorseVoice::tick();
#endif
        checkShutDown(false);
        delay(10);
    }
    Buttons::modeButton.clicks = 0;
    Buttons::volButton.clicks  = 0;
}

void MorsePreferences::editKipPassPhrase() {
    char buf[KIP_PSK_MAX + 1];
    MorseTextEntry::enterText("Pass Phrase:", buf, KIP_PSK_MAX, MorseTextEntry::CHARSET_PASSPHRASE, "");
    Buttons::modeButton.clicks = 0;   // swallow the long-press that ended entry
    Buttons::volButton.clicks  = 0;
    size_t len = strlen(buf);
    if (len == 0) {
        MorseVoice::announce("Unchanged");
        showKipResult("Unchanged", "");
    }
    else if (len < KIP_PSK_MIN) {
        MorseVoice::announce("Too short");                 // "Too short, 12 characters" - composed from atoms
        MorseVoice::announceMore(String(KIP_PSK_MIN));
        MorseVoice::announceMore("characters");
        showKipResult("Too short", "min 12 chars");
    }
    else {
        writeKipPsk(String(buf));
        MorseVoice::announce("Phrase saved");
        showKipResult("Phrase saved", "same on both");
    }
    memset(buf, 0, sizeof(buf));      // do not leave the key lying on the stack
}
#endif

// --- "Practice Set" character picker (CW Generator / Echo Trainer) ---
static const uint8_t PRACTICE_WHEEL_LEN = 51;   // CWchars[0..50]: letters+digits+punct+prosign codes; then
                                                 // the rest of CWchars (Accessibility Edition: the Decoder Chars letters)
static const uint8_t PRACTICE_MAX_LEN   = 24;   // generous for a "chars I struggle with" set; bounds the on-screen line

// Display-only glyph for the picker wheel; never touches what gets stored.
// CWchars mixes plain letters with uppercase single-char prosign codes that
// reuse the same letters (a/n/k/s/e/b) - rendering both as a bare uppercase
// letter would make e.g. the letter "s" and the <sk> prosign indistinguishable
// once "Output Case" uppercases the letter too. Route through cleanUpProSigns()
// (the one canonical prosign table, CLAUDE.md hard rule 4) so a prosign code
// always draws as its tag ("<sk>", "<as>", ...); only a genuine single
// character - i.e. not a prosign - gets the cosmetic Output Case treatment.
static String practiceGlyph(char c) {
    String s = cleanUpProSigns(String(c));
    if (!s.startsWith("<") && MorsePreferences::pliste[posOutputCase].value)
        toUpperCaseM32(s);                       // also the two-byte national letters (é -> É)
    return s;
}

// Shared by the on-device picker below and the serial-protocol "practicechars"
// command (m32_v6.ino): assigns + persists immediately to its own NVS key -
// like playerCall/playerName, never part of the pliste[]-on-exit write or any
// snapshot. Both entry points funnel through here so there is one place that
// enforces the length cap and one place that writes the NVS key.
void MorsePreferences::setPracticeChars(const String& chars) {
    MorsePreferences::practiceCharSet = chars.length() > PRACTICE_MAX_LEN
        ? chars.substring(0, PRACTICE_MAX_LEN) : chars;

    Preferences p;
    p.begin("morserino", false);
    p.putString("practiceChars", MorsePreferences::practiceCharSet);
    p.end();
}

void MorsePreferences::editPracticeChars() {
#ifdef CONFIG_AUDIO_A11Y
    // the plain characters, then the letters of the (fixed Standard) Decoder Chars set: ä ö ü ch. The other
    // national letters and the brackets have no voice clip (decided 2026-10-02), so they stay off this wheel.
    char wheel[PRACTICE_WHEEL_LEN + 12];
    memcpy(wheel, CWchars, PRACTICE_WHEEL_LEN);
    strlcpy(wheel + PRACTICE_WHEEL_LEN, decoderSetLetters(), sizeof(wheel) - PRACTICE_WHEEL_LEN);
#else
    // every character the generator knows - so anything a Koch sequence (Custom Chars included) can hold,
    // whichever Decoder Chars set is chosen: ä ö ü ch ( ) é è à ç ñ å æ ø after the prosigns
    const char* wheel = CWchars;
#endif

    String cur = MorsePreferences::practiceCharSet;
    if (cur.length() > PRACTICE_MAX_LEN)             // defensive; shouldn't happen, cap matches storage
        cur = cur.substring(0, PRACTICE_MAX_LEN);

    char buf[PRACTICE_MAX_LEN + 1];
    MorseTextEntry::enterText("Practice Set:", buf, PRACTICE_MAX_LEN, wheel, cur.c_str(),
                               true,             // noDuplicates: each character makes sense at most once
                               practiceGlyph);   // always on: prosign-tag expansion + cosmetic Output Case

    MorsePreferences::setPracticeChars(String(buf));
    Buttons::modeButton.clicks = 0;   // swallow the long-press that ended entry
    Buttons::volButton.clicks  = 0;
}

// The wipe itself, with no UI: shared by the preferences-menu item below and
// by the protocol's PUT game/scores/clear, so the two can never clear
// different sets of keys.
void MorsePreferences::clearGameScores() {
    Preferences p;
    p.begin("m32game",   false); p.clear();                      p.end();   // Invaders high-score table
    p.begin("morsel",    false); p.remove("hi"); p.remove("hv"); p.end();   // Morsel scores (keep wlen)
    p.begin("radiocave", false); p.remove("save");               p.end();   // Radio Cave save/progress
    p.begin("gridgame",  false);                                            // Trailblazer + Fox Hunt + Memory Chain
    p.remove("tb");  p.remove("tbv");  p.remove("fh");  p.remove("fhv");    //   high-score tables
    p.remove("mc");  p.remove("mcv");  p.remove("mcc"); p.remove("mccv");   //   (keep "mcopt" — Memory Chain's lobby settings)
    p.end();
#ifdef CONFIG_CW_GAME
    // Those two modules cache their tables in RAM behind a sticky "loaded"
    // flag, so without this they would keep showing — and, on the next
    // qualifying run, re-save — the scores just wiped from NVS.
    MorseGridScore::forgetHighScores();
    MorseMemoryChain::forgetHighScores();
#endif
}

void MorsePreferences::resetGameScores() {
    MorseOutput::clearScrollLines();
    MorseOutput::printOnScroll(0, BOLD,    0, "Clear scores?");
    MorseOutput::printOnScroll(1, REGULAR, 0, "FN = yes");
    MorseOutput::printOnScroll(2, REGULAR, 0, "click = no");
    MorseOutput::refreshDisplay();
    Buttons::modeButton.clicks = 0;
    Buttons::volButton.clicks  = 0;
    boolean confirmed = false;
    while (true) {
        Buttons::modeButton.Update();
        if (Buttons::modeButton.clicks != 0) break;                       // encoder click = cancel
        Buttons::volButton.Update();
        if (Buttons::volButton.clicks != 0) { confirmed = true; break; }  // FN = confirm
        checkShutDown(false);
        serialEvent();
        delay(20);
    }
    Buttons::modeButton.clicks = 0;
    Buttons::volButton.clicks  = 0;
    if (!confirmed) return;
    clearGameScores();
    MorseOutput::clearScrollLines();
    MorseOutput::printOnScroll(1, BOLD, 0, "Scores cleared");
    MorseOutput::refreshDisplay();
    delay(1200);
}

boolean MorsePreferences::adjustKeyerPreference(prefPos pos) {        /// rotating the encoder changes the value, click returns to preferences menu
                                                                      /// returns true when a long button press ended it, and false when there was a short click
    // Phase E action items are not encoder-adjusted: run the action, then repaint
    // the item so the result shows at once. setupPreferences does NOT repaint
    // after a click that returns false (it only repaints on encoder navigation),
    // so without this the editor screen would linger and the user would have to
    // long-press again — which setupPreferences then reads as "exit preferences".
    if (pos == posPlayerCall || pos == posPlayerName) {
        editPlayerIdentity(pos);
        displayKeyerPreferencesMenu(pos);
        return false;
    }
    if (pos == posResetScores) {
        resetGameScores();
        displayKeyerPreferencesMenu(pos);
        return false;
    }
#ifdef CONFIG_PRACTICE_STATS
    if (pos == posPracticeStatsOn) {
        MorsePracticeStats::setEnabled(!MorsePracticeStats::enabled());
        displayKeyerPreferencesMenu(pos);
        return false;
    }
#endif
    if (pos == posPracticeChars) {
        editPracticeChars();
        displayKeyerPreferencesMenu(pos);
        return false;
    }
#ifdef CONFIG_M32KIP
    if (pos == posKipPassPhrase) {
        editKipPassPhrase();
        displayKeyerPreferencesMenu(pos);
        return false;
    }
    // The remote rig's settings (D17). Handled here, ahead of the generic path, because these six have no pliste[]
    // entry at all - their values live on the other device. The range comes from the local twin's entry, so the
    // limits an operator meets are the same at both ends; the change goes out as a set, and the rig's reply
    // corrects the cache if it clamped anything.
    if (pos >= posRigDelay && pos <= posRigHang) {
        static const prefPos twin[] = { posKipPlayout, posKipMaxKeyer, posKipMaxManual,
                                        posKipFirstExt, posKipHang };
        uint8_t idx = (uint8_t)(pos - posRigDelay);
        uint8_t lo = pliste[twin[idx]].minimum, hi = pliste[twin[idx]].maximum;
        MorseOutput::printOnScroll(2, INVERSE_BOLD, 0, ">");
        while (true) {
            serialEvent();
#ifdef CONFIG_AUDIO_A11Y
            MorseVoice::tick();
#endif
            if (goToMenu) return true;
            if (!MorseKipKeyer::linked()) return true;   // the link went: leave, do not edit into the void
            Buttons::modeButton.Update();
            if (Buttons::modeButton.clicks) {
                boolean longPress = (Buttons::modeButton.clicks == -1);
                Buttons::modeButton.clicks = 0;
                displayKeyerPreferencesMenu(pos);
                return longPress;
            }
            int8_t t = checkEncoder();
            if (t) {
                MorseOutput::pwmClick(MorsePreferences::sidetoneVolume);
                int v = (int)MorseKipKeyer::rigCfgValue(idx) + t;
                if (v < lo) v = lo;
                if (v > hi) v = hi;
                MorseKipKeyer::rigCfgSet(idx, (uint8_t)v);
                displayValueLine(pos, extraItems[pos - posKochFilter], false, false, true);
                MorseOutput::refreshDisplay();
            }
            checkShutDown(false);
        }
    }
#endif

    MorseOutput::printOnScroll(2, INVERSE_BOLD, 0, ">");
    uint8_t seq;
    int8_t t;

    uint16_t val, maxi, mini, vstep, temp;

    while (true) {                            // we wait for single click = selection or long click = exit
        serialEvent();
#ifdef CONFIG_AUDIO_A11Y
        MorseVoice::tick();                 // drive async preference-value announcements
#endif
        if (goToMenu) {
            MorseJSON::jsonActivate(ACT_EXIT);
            goToMenu = false;
            return true;
        }
#ifdef INTERNAL_PULLUP
        pinMode(modeButtonPin, INPUT_PULLUP);
#else
        pinMode(modeButtonPin, INPUT);
#endif

        Buttons::modeButton.Update();
        switch (Buttons::modeButton.clicks) {
          case -1 : // long press = return and exit pref menu
                    return true;
                    break;
          case  1 : // short press = set & return, but stay in pref menu
                    MorseOutput::printOnScroll(2, REGULAR, 0,  " ");
                    return false;
        }
        if (pos == posSnapRecall) {         // here we can delete a memory....
          Buttons:: volButton.Update();
          if (Buttons:: volButton.clicks) {
            if (MorsePreferences::memCounter && MorsePreferences::memPtr != MorsePreferences::memCounter) {
              // show a confirmation dialog, styled like a normal preference
              if (confirmDelete(MorsePreferences::memPtr)) {
                clearMemory(MorsePreferences::memPtr);
                //if (m32protocol) {
                //  MorseJSON::jsonActivate(ACT_CLEARED);
                //  delay(200);
                //}
              }
            }
            return true;
          }
        }
        if ((t=checkEncoder())) {                                            /// t == 1 or -1
            MorseOutput::pwmClick(MorsePreferences::sidetoneVolume);         /// click;

            if (pos <= posSerialOut) {                                       /// "normal" procedure through preferences menu
                  /// val = (((val + maxi - 2*mini + vstep  + t*vstep) % (maxi - mini +vstep)) + mini); we calculate the new value, step up or down
                  val = pliste[pos].value;
                  mini = pliste[pos].minimum;
                  maxi = pliste[pos].maximum;
                  vstep = pliste[pos].stepValue;
                  if (mini == 0) {
                      temp = val + maxi + vstep + t*vstep;
                      pliste[pos].value = temp % (maxi + vstep);
#ifdef CONFIG_TFT
                      if (pos == posTheme)          // live preview: setTheme() requests the repaint below
                          MorseOutput::setTheme(MorsePreferences::pliste[posTheme].value);
#endif
                      if (pliste[pos].value != 0) {
                        if (pos == posWordDoubler) {
                            pliste[posAutoStop].value = 0;
                            displayValueLine(posAutoStop, MorsePreferences::pliste[posAutoStop].parName, true);
                        }
                        else if (pos == posAutoStop) {
                            pliste[posWordDoubler].value = 0;
                            displayValueLine(posWordDoubler, MorsePreferences::pliste[posWordDoubler].parName,  true);
                        }
                      }
                  } else {
                      temp = val + maxi - 2*mini + vstep  + t*vstep;
                      pliste[pos].value = (temp % (maxi - mini +vstep)) + mini;
                  }
                  if (pos == posKochSeq) {
                      if (!MorsePreferences::handleKochSequence(true)) {    // explicit on-device (re-)selection: force a file reload
                          // handleKochSequence() deliberately reverted Koch Sequence to M32 -
                          // leaving the menu showing "Custom Chars" while the engine runs a
                          // different sequence would be the worse state, so this self-heals.
                          // Explained on screen instead of just landing there, or the jump
                          // reads as the display losing its place rather than a decision:
                          // "No custom set", then which sequence it fell back to. Cleared
                          // before the first message too - the value line for whichever
                          // option was selected before landing here (e.g. "LICW Carousel")
                          // can be longer than "No custom set" itself and extend past it.
                          // Voice the whole thing as ONE utterance up front rather than a
                          // clip per message: announce() replaces whatever is still pending,
                          // so announcing the second message separately could cut the first
                          // one off mid-word. The fallback sequence is spoken from the Koch
                          // Sequence option clips, so it stays right if the target changes.
                          MorseVoice::announce("No custom set");
                          MorseVoice::announceMore("Fallback");
                          MorseVoice::announceMore(
                              MorsePreferences::pliste[posKochSeq].mapping[MorsePreferences::pliste[posKochSeq].value]);
                          MorseOutput::clearLine(2);
                          MorseOutput::printOnScroll(2, BOLD, 0, "No custom set");
                          voicedPause(900);
                          MorseOutput::clearLine(2);
                          MorseOutput::printOnScroll(2, BOLD, 0, String("Fallback: ") +
                              MorsePreferences::pliste[posKochSeq].mapping[MorsePreferences::pliste[posKochSeq].value]);
                          voicedPause(900);
                          // The value line drawn for whatever option we land on next starts
                          // at xpos 1, so without an explicit clear here, this message's
                          // leading character would be left behind past that value's own
                          // narrower text.
                          MorseOutput::clearLine(2);
                      }
                  }
                  else if (pos == posCarouselStart && pliste[posKochSeq].value == 3)
                      MorsePreferences::handleCarouselChange();
#ifdef CONFIG_TLV320AIC3100
                  /// re-routing speaker/headphone is a TLV320 affair - the WM8960
                  /// builds share CONFIG_SOUND_I2S but have no soundEventHandler()
                  else if (pos == posLineOut) {
                      MorseOutput::soundEventHandler();
                  }
#endif
#ifdef CONFIG_SOUND_I2S
                  else if (pos == posSidetoneShape) {
                      MorseOutput::setSidetoneEnvelope(pliste[pos].value);
                  }
#endif
            
            } else {                                                        /// "strange" way of adjusting, outside preferences menu
                  switch (pos) {
                      case  posKochFilter:
                                  MorsePreferences::kochFilter = constrain(MorsePreferences::kochFilter +t, MorsePreferences::kochMinimum, MorsePreferences::kochMaximum);
                                  break;
                      case posLoraBand:
                                  MorsePreferences::loraBand += (t+1);                              // set the LoRa band
                                  MorsePreferences::loraBand = constrain(MorsePreferences::loraBand-1, 0, 2);
                                  switch (MorsePreferences::loraBand) {
                                    case 0:  MorsePreferences::loraQRG = QRG433;
                                        break;
                                    case 1:  MorsePreferences::loraQRG = QRG866;
                                        break;
                                    case 2:  MorsePreferences::loraQRG = QRG920;
                                        break;
                                  }
                                  break;
                      case posLoraQRG:
                                  MorsePreferences::loraQRG += (t*1E5);
                                  switch (MorsePreferences::loraBand) {
                                    case 0: MorsePreferences::loraQRG = constrain(MorsePreferences::loraQRG, 433.65E6, 434.55E6);
                                            break;
                                    case 1: MorsePreferences::loraQRG = constrain(MorsePreferences::loraQRG, 866.25E6, 869.45E6);
                                            break;
                                    case 2: MorsePreferences::loraQRG = constrain(MorsePreferences::loraQRG, 920.25E6, 923.15E6);
                                            break;
                                  }
                                  break;
                      case posSnapRecall:
                                  if (MorsePreferences::memCounter)
                                      MorsePreferences::memPtr = (MorsePreferences::memPtr +t + MorsePreferences::memCounter + 1) % (MorsePreferences::memCounter+1);
                                  break;
                      case posSnapStore:
                                  MorsePreferences::memPtr = (MorsePreferences::memPtr + t + 9) % 9;
                                  break;
                      case posVAdjust:
                                  MorsePreferences::vAdjust += t;
                                  MorsePreferences::vAdjust = constrain(MorsePreferences::vAdjust, 155, 254);
                                  break;
                      case posHwConf:
                      #ifdef CONFIG_CN3_PADDLE
                                  hwConf += (t + HWCONF_NUM_SLOTS);
                                  hwConf = hwConf % HWCONF_NUM_SLOTS;
                      #elif !defined(LORA_DISABLED)
                                  hwConf += (t+5);
                                  hwConf = hwConf % 5;
                      #else
                                  hwConf += (t+4);
                                  hwConf = hwConf % 4;
                      #endif
                      #ifdef CONFIG_MCP73871
                                  if (hwConf == 1)      // no voltage calibration with M32Pocket
                                      hwConf = 2;
                      #endif
                                  break;
                      case posLoraPower:
                                  MorsePreferences::loraPower += t;                              // set the LoRa band
                                  MorsePreferences::loraPower = constrain(MorsePreferences::loraPower, 10, 20);
                                  break;
                  }
            }
#ifdef CONFIG_SCROLL_FONT_SIZE
            if (pos == posScrollFont) {
                // on TFT, row spacing (LINE_HEIGHT) tracks the active font, so
                // changing this preference moves every row's Y position - the
                // item label (row 1) was drawn at the *old* spacing and stays
                // put otherwise, colliding with the value (row 2) redrawn below
                // at the *new* one. Sync the visible-line count/scrollback depth
                // first (clearScrollLines() loops over it), then repaint the
                // whole screen at the new spacing.
                MorseOutput::applyScrollFontGeometry();
                MorseOutput::clearScrollLines();
                MorseOutput::printOnScroll(1, BOLD, 0, itemLine);
            }
#endif
            displayValueLine(pos, itemLine, false, false);   /// now display the value (value only, no heading)
	          MorseOutput::refreshDisplay(); // update the display
         }      // end if     (checkEncoder)
         if (MorseOutput::takeRepaintRequest())     // theme changed: the Theme preview above, or the config tool
             repaintPreferencesScreen(pos, true);
        #ifdef CONFIG_MCP73871
         MorseOutput::checkPowerpathState();
         MorseOutput::updateBatteryDisplay();
        #endif
         checkShutDown(false);         // check for time out
    }    // end while(true)
}   // end of function adjustKeyerPreference


boolean MorsePreferences::handleKochSequence(boolean forceReload) {  // returns false if Custom Chars was requested but no character set is available (yet)
    MorsePreferences::useCustomChars = false;
    if (MorsePreferences::pliste[posKochSeq].value == 4) {      // Custom Chars
        // forceReload (set by an explicit on-device/serial re-selection of Custom
        // Chars) always re-reads the file player, so uploading a new player.txt and
        // re-selecting Custom Chars reloads it, per the documented workflow
        // (manual_en.md/manual_de.md §5.4.1). Boot/snapshot recall pass the default
        // (false) and keep the already-loaded set untouched.
        String chars = (forceReload) ? "" : MorsePreferences::customCharSet;
        if (chars.length() == 0)
            chars = getCustomChars();                            // try to (re-)read it from the file player right away
        if (chars.length() == 0) {
            // No custom set available - e.g. /player.txt was deleted (now possible
            // over the serial protocol) with no set currently active. Don't leave
            // Koch Sequence showing "Custom Chars" while the engine keeps running the
            // previously active sequence: fall back to the native M32 order so the
            // menu and the engine stay in agreement. The caller still reports "No
            // custom set". Also self-heals an inconsistent state at boot/snapshot recall.
            MorsePreferences::pliste[posKochSeq].value = 0;      // 0 = M32 (native sequence)
            koch.setup();
            return false;
        }
        MorsePreferences::useCustomChars = true;
        MorsePreferences::customCharSet = chars;
    }
    koch.setup();                                                 // setKochChars()/setCustomChars() derive the correct bounds
    return true;
}

void MorsePreferences::handleCarouselChange() {
      koch.setup();                                               // setKochChars() case 3 derives the LICW bounds from posCarouselStart
}


/////////////// READING and WRITING parameters from / into Non Volatile Storage, using ESP32 preferences

// --- Reset-reason log ---
// Why did the recent boots happen? A crash leaves a core dump, but a brown-out or a hardware watchdog reset leaves
// nothing at all, and a device that reboots now and then on its own can otherwise only be diagnosed with a serial
// cable attached at the right moment. One versioned blob (NVS cost: 3 entries): [version 1][count][8 x
// esp_reset_reason(), newest first]. A blob of another size or version is started afresh.
static const char *const RST_LOG_KEY = "rstLog";
static const uint8_t RST_LOG_LEN = 8;
static const uint8_t RST_LOG_VER = 1;

void MorsePreferences::recordResetReason() {
    uint8_t blob[2 + RST_LOG_LEN] = { RST_LOG_VER, 0 };
    pref.begin("morserino", false);
    if (pref.getBytesLength(RST_LOG_KEY) == sizeof(blob)) {
        pref.getBytes(RST_LOG_KEY, blob, sizeof(blob));
        if (blob[0] != RST_LOG_VER || blob[1] > RST_LOG_LEN) {
            memset(blob, 0, sizeof(blob));
            blob[0] = RST_LOG_VER;
        }
    }
    memmove(blob + 3, blob + 2, RST_LOG_LEN - 1);          // age the ring by one
    blob[2] = (uint8_t) esp_reset_reason();
    if (blob[1] < RST_LOG_LEN) blob[1]++;
    if (pref.putBytes(RST_LOG_KEY, blob, sizeof(blob)) != sizeof(blob))
        DEBUG("rstLog not stored - NVS full?");             // put*() fails silently when NVS is full
    pref.end();
}

uint8_t MorsePreferences::readResetLog(uint8_t* out, uint8_t max) {
    uint8_t blob[2 + RST_LOG_LEN] = { 0 };
    pref.begin("morserino", true);
    bool ok = pref.getBytesLength(RST_LOG_KEY) == sizeof(blob) && pref.getBytes(RST_LOG_KEY, blob, sizeof(blob)) == sizeof(blob);
    pref.end();
    if (!ok || blob[0] != RST_LOG_VER || blob[1] > RST_LOG_LEN) return 0;
    uint8_t n = blob[1] < max ? blob[1] : max;
    memcpy(out, blob + 2, n);
    return n;
}

void MorsePreferences::readPreferences(const char* repository) {
      if (strcmp(repository, "morserino") != 0) {          // snapshots have their own (blob-capable) reader
          applySnapshot(repository);
          return;
      }
      uint8_t temp;
      uint32_t tempInt;                                    // holds loraQRG — was uint8_t, which truncated the stored QRG on read
      pref.begin(repository, false);

    /// new code for reading preferences values - we check if we have a value, and if yes, we use it; if no, we use and write a default value

      MorsePreferences::wlanSSID = pref.getString("wlanSSID");
      MorsePreferences::wlanPassword = pref.getString("wlanPassword");
      MorsePreferences::wlanTRXPeer = pref.getString("wlanTRXPeer", "");
#ifdef CONFIG_M32KIP
    MorsePreferences::kipPsk = pref.getString("kipPsk", "");
    MorsePreferences::kipPort = pref.getUShort("kipPort", 7374);   // absent unless overridden (PUT kip/port)
#endif

      MorsePreferences::wlanSSID1 = pref.getString("wlanSSID1");
      MorsePreferences::wlanPassword1 = pref.getString("wlanPassword1");
      MorsePreferences::wlanTRXPeer1 = pref.getString("wlanTRXPeer1", "");
      MorsePreferences::wlanSSID2 = pref.getString("wlanSSID2");
      MorsePreferences::wlanPassword2 = pref.getString("wlanPassword2");
      MorsePreferences::wlanTRXPeer2 = pref.getString("wlanTRXPeer2", "");
      MorsePreferences::wlanSSID3 = pref.getString("wlanSSID3");
      MorsePreferences::wlanPassword3 = pref.getString("wlanPassword3");
      MorsePreferences::wlanTRXPeer3 = pref.getString("wlanTRXPeer3", "");
      MorsePreferences::useEspNow = pref.getBool("useEspNow");
      MorsePreferences::wlanChoice = pref.getUChar("wlanChoice", 0);
      MorsePreferences::getCwMem();

      if ((temp = pref.getUChar("brightness")))
         MorsePreferences::oledBrightness = temp;

      if ((temp = pref.getUChar("version_major")) != MorsePreferences::version_major)
         pref.putUChar("version_major", MorsePreferences::version_major);
      if ((temp = pref.getUChar("version_minor")) != MorsePreferences::version_minor)
         pref.putUChar("version_minor", MorsePreferences::version_minor);

      if ((temp = pref.getUChar("kochFilter")))
         MorsePreferences::kochFilter = temp;
      else
         pref.putUChar("kochFilter", MorsePreferences::kochFilter);

      if ((temp = pref.getUChar("wpm")))
        MorsePreferences::wpm = temp;
      else
        pref.putUChar("wpm", MorsePreferences::wpm);

      if ((temp = pref.getUChar("sidetoneVolume",255)) != 255)
        MorsePreferences::sidetoneVolume = temp;
      else
        pref.putUChar("sidetoneVolume", MorsePreferences::sidetoneVolume);

      if (pref.isKey("vAdjust"))
        MorsePreferences::vAdjust = pref.getUChar("vAdjust");

      if (pref.isKey("loraBand"))
        MorsePreferences::loraBand = pref.getUChar("loraBand");      
      else
        MorsePreferences::loraBand = 0;

      if (tempInt = pref.getUInt("loraQRG"))
        MorsePreferences::loraQRG = tempInt;
      else
        MorsePreferences::loraQRG = QRG433;

      if (pref.isKey("loraPower"))
          MorsePreferences::loraPower = pref.getUChar("loraPower");
      else
          MorsePreferences::loraPower = 14;

      if (!pref.isKey("leftHanded")) { // has this been set yet?
          pref.putBool("leftHanded", MorsePreferences::leftHanded);// if not, set it to default value
      } else { // it exists already, so read it and set it in memory
          MorsePreferences::leftHanded = pref.getBool("leftHanded");
      }
      MorsePreferences::snapShots = pref.getUChar("snapShots",0);
      updateMemory(MorsePreferences::snapShots);

      MorsePreferences::fileWordPointer = pref.getUInt("fileWordPtr",0); // do not read fileWordPointer from other snapshots! we never write anything there!

    MorsePreferences::useCustomChars = pref.getBool("useCustomChar");
    MorsePreferences::customCharSet = pref.getString("customCharSet", "");
    MorsePreferences::practiceCharSet = pref.getString("practiceChars", "");
    if ((temp = pref.getUChar("lastExecuted")) && temp < menuN) {
       // The bound matters because menu indices differ between builds of the same device
       // (games, QSO Bot, the Accessibility Edition's dropped WiFi entries all shift them):
       // a pointer stored by another edition would otherwise index past menuNav[].
       MorsePreferences::menuPtr = temp;
    // DEBUG("@942 read: temp = " + String(temp));
    }

    if ((temp = pref.getUChar("kochCharsLength")))
       MorsePreferences::kochCharsLength = temp;
    else
       pref.putUChar("kochCharsLength", MorsePreferences::kochCharsLength);

//// now we read all pliste preferences into memory (snapshot recall happens in applySnapshot instead)

    for (uint8_t i = 0; i <= posSerialOut; ++i) {
      if ((temp = pref.getUChar(prefName[i],255)) != 255) {         // we have something in the repository
         if (i == posTimeOut && temp > 3)
            temp = 0;
#ifdef CONFIG_BLUETOOTH_KEYBOARD
         if (i == posBluetoothOut && temp > pliste[i].maximum)
            temp = 0;      // out of range = stored by a build with more selector options (e.g. 5 =
                           // BLE Serial from a CONFIG_BLE_SERIAL build): fail safe to Off. The generic
                           // constrain below would clamp to the maximum — turning a BLE Serial user
                           // into "Generic Kbd", typing decoded CW at any bonded host.
#endif
         if (pliste[i].stepValue !=1)
            if (uint8_t d = temp % pliste[i].stepValue)             // we bring odd values in line with the step increment
              temp -= d;
         temp = constrain(temp, pliste[i].minimum, pliste[i].maximum);
         MorsePreferences::pliste[i].value = temp;
      }
      else
         pref.putUChar(prefName[i], MorsePreferences::pliste[i].value);
    }
   pref.end();
   handleKochSequence();
   updateTimings();
}

void MorsePreferences::readScreenPref() {
  bool temp;
  // we read only the leftHanded preference here
  pref.begin("morserino", true);                 // read only 
  if (pref.isKey("leftHanded")) { // has this been set yet?
    MorsePreferences::leftHanded = pref.getBool("leftHanded");
  }   else
    MorsePreferences::leftHanded = false;
#ifdef CONFIG_CN3_PADDLE
  // CN3 paddle mode is a hardware-config toggle read early (before initSensors / checkKey),
  // like leftHanded. Absent key = default (capacitive touch).
  MorsePreferences::cn3Mechanical = pref.getBool("cn3Mech", false);
#endif
  pref.end();
}

void MorsePreferences::readVoltagePref() {
  uint8_t temp;
  // we read only the vAdjust preference here
  pref.begin("morserino", true);                 // read only 
  if (temp = pref.getUChar("vAdjust"))
        MorsePreferences::vAdjust = temp;
  pref.end();
}

// Which preferences belong in a snapshot. Snapshots are training presets
// ("different settings for different types of training", see user manual §6.1),
// so settings that concern the device itself, its connections, or the games are
// neither stored in snapshots nor changed when one is recalled. Used by
// writePreferences() (which also removes such keys from old snapshots when they
// are re-stored), readPreferences() and MorseJSON::jsonGetSnapshot().
//
// Exception, by design rather than oversight: purely visual appearance
// settings - posTheme, and (on Pocket) posScrollFont - stay INCLUDED (i.e.
// absent from the exclusion list below) even though they're arguably "about
// the device" too. A snapshot's colour scheme (and, since it's the same kind
// of at-a-glance cue, its font density) lets the display itself signal which
// preset is currently active, which is a real feature, not an accident.
boolean MorsePreferences::storedInSnapshot(prefPos pos) {
    switch (pos) {
      case posTimeOut:                    // historic exclusions (see manual)
      case posSerialOut:
      // device & UI behaviour:
      case posClicks:
      case posQuickStart:
#ifndef CONFIG_AUDIO_A11Y
      case posDecoderChars:               // the operator's language, not a training choice: a recalled
                                          // (or imported) snapshot must not switch a Danish operator to Standard
#endif
      // hardware wiring:
      case posPolarity:
      case posExtPddlPolarity:
      case posExtAudioOnDecode:
      // transmit gates & connectivity:
      case posKeyExternalTx:
      case posLoraCwTransmit:
      case posLoraChannel:
#ifdef CONFIG_SOUND_I2S
      case posLineOut:
      case posSidetoneShape:
#endif
#ifdef CONFIG_BLUETOOTH_KEYBOARD
      case posBluetoothOut:
      case posBluetoothARkey:
#endif
#ifdef CONFIG_USB_HOSTIO
      case posUsbOut:
#endif
      // game / QSO Bot settings:
#ifdef CONFIG_CW_GAME
      case posInvaderOrient:
#endif
#ifdef CONFIG_QSO_BOT
      case posQsoBotContestType:
      case posQsoBotLevel:
#endif
#ifdef CONFIG_M32KIP
      // remote-keying station settings, not training settings:
      case posKipPlayout:
      case posKipMaxKeyer:
      case posKipMaxManual:
      case posKipFirstExt:
      case posKipHang:
      case posKipGlitch:
#endif
#ifdef WK_TARGET_PREF
      case posWkTarget:                   // where a logger's keying goes: station wiring, not training
#endif
          return false;
      default:
          return true;
    }
}

///////// snapshot blob format (v1) ///////////////////////////////////////////
//
// A snapshot is one NVS blob (key "s" in namespace snap0..snap7) instead of
// ~34 individual keys: ~7 NVS entries per snapshot instead of ~34, on a
// partition with only 504 usable entries (see CLAUDE.md §4).
//
// Layout: version, count, lastExecuted, kochCharsLength, useCustomChars,
// customCharSet (length + chars), then count x {hash-lo, hash-hi, value} for
// every in-scope pliste pref. Values are keyed by a 16-bit FNV-1a hash of the
// pref's NVS key name, so the format is independent of enum order and build
// variant. Unknown hashes are skipped on read; snapshots written by older
// firmware (per-key format, no "s" key) are still readable via the legacy
// branch in decodeSnapshot().

#define SNAP_BLOB_VERSION  1
#define SNAP_BLOB_MAX      (6 + 51 + 3 * posSerialOut)

static uint16_t prefKeyHash(const char* s) {          // FNV-1a, folded to 16 bit
    uint32_t h = 2166136261u;
    while (*s) { h ^= (uint8_t) *s++; h *= 16777619u; }
    return (uint16_t) (h ^ (h >> 16));
}

// Read a snapshot's contents — blob (v1) or legacy per-key format — into a
// value map indexed by prefPos (255 = not contained). Returns false when the
// namespace does not exist or the blob has an unknown (future) version.
boolean MorsePreferences::decodeSnapshot(const char* ns, uint8_t vals[], uint8_t &lastExec,
                                         uint8_t &kochLen, uint8_t &useCustom, String &customSet) {
    for (uint8_t i = 0; i < posSerialOut; ++i)
        vals[i] = 255;
    lastExec = kochLen = useCustom = 0;
    customSet = "";
    Preferences snap;
    if (!snap.begin(ns, true))
        return false;
    if (snap.isKey("s")) {
        uint8_t buf[SNAP_BLOB_MAX];
        size_t len = snap.getBytes("s", buf, sizeof(buf));
        snap.end();
        if (len < 6 || buf[0] != SNAP_BLOB_VERSION)          // foreign format: do not guess
            return false;
        uint8_t n = buf[1], l = buf[5];
        if (l > 51 || len < (size_t) (6 + l + 3 * n))
            return false;
        lastExec = buf[2]; kochLen = buf[3]; useCustom = buf[4];
        uint16_t r = 6;
        for (uint8_t i = 0; i < l; ++i)
            customSet += (char) buf[r++];
        for (uint8_t t = 0; t < n; ++t, r += 3) {
            uint16_t h = buf[r] | (buf[r + 1] << 8);
            for (uint8_t i = 0; i < posSerialOut; ++i)
                if (storedInSnapshot((prefPos) i) && prefKeyHash(prefName[i]) == h) {
                    vals[i] = buf[r + 2];
                    break;
                }
        }
        return true;
    }
    // legacy per-key snapshot, written by firmware before the blob format
    for (uint8_t i = 0; i < posSerialOut; ++i)
        if (storedInSnapshot((prefPos) i))
            vals[i] = snap.getUChar(prefName[i], 255);
    lastExec  = snap.getUChar("lastExecuted", 0);
    kochLen   = snap.getUChar("kochCharsLength", 0);
    useCustom = snap.getBool("useCustomChar", false) ? 1 : 0;
    customSet = snap.getString("customCharSet", "");
    snap.end();
    return true;
}

// Recall: apply a snapshot to the running configuration (replaces the former
// snapshot branch of readPreferences; the value normalisation is the same).
static void applySnapshot(const char* repository) {
    uint8_t vals[posSerialOut];
    uint8_t lastExec, kochLen, useCustom;
    String customSet; customSet.reserve(52);
    if (!MorsePreferences::decodeSnapshot(repository, vals, lastExec, kochLen, useCustom, customSet))
        return;
    MorsePreferences::useCustomChars = (useCustom != 0);
    MorsePreferences::customCharSet  = customSet;
    if (lastExec)
        MorsePreferences::menuPtr = lastExec;
    if (kochLen)
        MorsePreferences::kochCharsLength = kochLen;
    for (uint8_t i = 0; i < posSerialOut; ++i) {
        if (!storedInSnapshot((prefPos) i) || vals[i] == 255)
            continue;
        uint8_t temp = vals[i];
        if (pliste[i].stepValue != 1)
            if (uint8_t d = temp % pliste[i].stepValue)     // bring odd values in line with the step increment
                temp -= d;
        temp = constrain(temp, pliste[i].minimum, pliste[i].maximum);
        pliste[i].value = temp;
    }
    handleKochSequence();
    updateTimings();
}

///////// boot-time NVS space check ///////////////////////////////////////////
// The usual user runs without a serial monitor, so a full NVS must be
// announced on the display — with a remedy, not just a complaint: deleting
// snapshots or using "Reset Scores" in the preferences frees entries.
#define NVS_LOW_WATER 60

void MorsePreferences::checkNvsSpace() {
    nvs_stats_t s;
    if (nvs_get_stats(NULL, &s) != ESP_OK)
        return;
    const size_t reserved = 126;                  // one 4 KB page NVS always keeps for garbage collection
    // Compute from LIVE entries (used), not from free_entries: erased-but-not-
    // yet-compacted entries are missing from free_entries until garbage
    // collection runs, which would make us cry wolf right after cleanups.
    size_t capacity = (s.total_entries > reserved) ? s.total_entries - reserved : 0;
    size_t usable = (capacity > s.used_entries) ? capacity - s.used_entries : 0;
    if (usable >= NVS_LOW_WATER)
        return;
    Serial.println("NVS low: only " + String(usable) + " usable entries left");
    MorseOutput::clearStatusLine();
    MorseOutput::clearScrollLines();
    MorseOutput::printOnStatusLine(true, 0, "Settings mem.");
    MorseOutput::printOnScroll(0, BOLD,    0, "almost full!");
    MorseOutput::printOnScroll(1, REGULAR, 0, "Free: delete");
    MorseOutput::printOnScroll(2, REGULAR, 0, "Snaps/Scores");
    MorseOutput::refreshDisplay();
    delay(3500);
}

void MorsePreferences::writePreferences(const char* repository) {
  // Snapshots are written as one blob by doWriteSnapshot() since the blob
  // format — this function only ever persists the "morserino" namespace now.
  pref.begin(repository, false);

     pref.putUChar("brightness", MorsePreferences::oledBrightness);  // store current screen brightness
     if (MorsePreferences::pliste[posSerialOut].value != pref.getUChar("serialOut")) {
         pref.remove("serialOut");
         pref.putUChar("serialOut", MorsePreferences::pliste[posSerialOut].value);
     }

     if (MorsePreferences::kochFilter != pref.getUChar("kochFilter")) {
        pref.putUChar("kochFilter", MorsePreferences::kochFilter);
        koch.setup();
     }

     if (MorsePreferences::wlanSSID != pref.getString("wlanSSID")) {
          pref.remove("wlanSSID");
         pref.putString("wlanSSID", MorsePreferences::wlanSSID);
     }
     if (MorsePreferences::wlanPassword != pref.getString("wlanPassword"))
         pref.putString("wlanPassword", MorsePreferences::wlanPassword);
     if (MorsePreferences::wlanTRXPeer != pref.getString("wlanTRXPeer"))
         pref.putString("wlanTRXPeer", MorsePreferences::wlanTRXPeer);

     if (MorsePreferences::wlanSSID1 != pref.getString("wlanSSID1"))
         pref.putString("wlanSSID1", MorsePreferences::wlanSSID1);
     if (MorsePreferences::wlanPassword1 != pref.getString("wlanPassword1")){
         pref.remove("wlanPassword1");
         pref.putString("wlanPassword1", MorsePreferences::wlanPassword1);
     }
     if (MorsePreferences::wlanTRXPeer1 != pref.getString("wlanTRXPeer1"))
         pref.putString("wlanTRXPeer1", MorsePreferences::wlanTRXPeer1);

     if (MorsePreferences::wlanSSID2 != pref.getString("wlanSSID2"))
         pref.putString("wlanSSID2", MorsePreferences::wlanSSID2);
     if (MorsePreferences::wlanPassword2 != pref.getString("wlanPassword2")){
         pref.remove("wlanPassword2");
         pref.putString("wlanPassword2", MorsePreferences::wlanPassword2);
     }
     if (MorsePreferences::wlanTRXPeer2 != pref.getString("wlanTRXPeer2"))
         pref.putString("wlanTRXPeer2", MorsePreferences::wlanTRXPeer2);

     if (MorsePreferences::wlanSSID3 != pref.getString("wlanSSID3"))
         pref.putString("wlanSSID3", MorsePreferences::wlanSSID3);
     if (MorsePreferences::wlanPassword3 != pref.getString("wlanPassword3"))
         pref.putString("wlanPassword3", MorsePreferences::wlanPassword3);
     if (MorsePreferences::wlanTRXPeer3 != pref.getString("wlanTRXPeer3"))
         pref.putString("wlanTRXPeer3", MorsePreferences::wlanTRXPeer3);
     pref.putBool("useEspNow", MorsePreferences::useEspNow);
     if (MorsePreferences::wlanChoice != pref.getUChar("wlanChoice", 0)) {
         pref.remove("wlanChoice");
         pref.putUChar("wlanChoice", MorsePreferences::wlanChoice);
     }
#ifdef CONFIG_TFT
      if (MorsePreferences::pliste[posTheme].value != pref.getUChar("theme")) {
          pref.putUChar("theme", MorsePreferences::pliste[posTheme].value); // store the theme
          MorseOutput::setTheme(MorsePreferences::pliste[posTheme].value);  // set the theme
      }
#endif

  // now we write all other preferences into the repository

  // "Rig Hang Unit" was dropped when the break-in hang became milliseconds-only (D16): no transceiver manual
  // states it in dits. NVS never shrinks by itself, so the stale key has to be taken out (CLAUDE.md §4 c).
  if (pref.isKey("kipHangUnit")) pref.remove("kipHangUnit");

  if (MorsePreferences::useCustomChars != pref.getBool("useCustomChar")) {
      pref.remove("useCustomChar");
      pref.putBool("useCustomChar", MorsePreferences::useCustomChars);
  }
  if (MorsePreferences::customCharSet != pref.getString("customCharSet")) {
      pref.remove("customCharSet");
      pref.putString("customCharSet", MorsePreferences::customCharSet);
      koch.setup();
  }
  if (MorsePreferences::kochCharsLength != pref.getUChar("kochCharsLength")) {
      pref.remove("kochCharsLength");
      pref.putUChar("kochCharsLength", MorsePreferences::kochCharsLength);
      koch.setup();
  }

  for (uint8_t i = 0; i < posSerialOut; ++i) {                                       // for all these preferences
        if (MorsePreferences::pliste[i].value != pref.getUChar(prefName[i],255) ) {     // stored value is different,
//          DEBUG("@1347 " + String(prefName[i]) + " old: " + String(pref.getUChar(prefName[i],255)) + " new: " + String(MorsePreferences::pliste[i].value));
            pref.putUChar(prefName[i], MorsePreferences::pliste[i].value);            // so we need to store new value
            switch (i) {
               case posLoraChannel:
#ifdef LORA_RADIOLIB
                    radio.setSyncWord(MorsePreferences::pliste[posLoraChannel].value == 0 ? 0x27 : 0x66);
#endif
                    break;
              case posGoertzelBandwidth:
                    Goertzel::setup();
                    break;
#ifdef CONFIG_BLE_SERIAL
              case posBluetoothOut:                               // selected away from BLE Serial: stop BLE serial now;
                    if (pliste[posBluetoothOut].value != BLT_USE_SERIAL_PROT)
                      MorseBleSerial::stopWithNotice("BLE serial off", 300);
                    break;                                        // selected TO it: the top-menu backstop starts it
#endif
              case posKochSeq:                                  // handleKochSequence() has already run setup() on every
              case posAbbrevLength:                             // path that can get us here, so this is belt and braces
              case posWordLength:
              case posCarouselStart:
                    koch.setup();
                   break;
#ifdef CONFIG_SCROLL_FONT_SIZE
              case posScrollFont:
                    // Reached from every path that can change this value without
                    // going through the menu's live-preview adjust handler too -
                    // snapshot recall (applySnapshot()) and the serial protocol's
                    // setParameter() both land here. Without this, NoOfVisibleLines/
                    // maxPos would keep whatever geometry was active before the
                    // change, e.g. 5 lines at Normal's wider pitch after recalling
                    // a Small snapshot while running Normal.
                    MorseOutput::applyScrollFontGeometry();
                    // refreshScrollLine() draws textBuffer[] content at whatever
                    // font is *currently* active, not the one it was wrapped
                    // under when written - already-buffered lines would have
                    // their tail clipped (no re-wrap on redraw) the next time
                    // anything repaints them: scrolling back through history in
                    // any mode, or QSO Bot's own post-menu refreshScrollArea().
                    // Re-wrapping in place isn't worth it for a settings change;
                    // start the scroll area clean instead.
                    MorseOutput::clearScroll();
                    // ... which blanks whatever the screen's owner had drawn there (the
                    // menu entries, a preference), at the old geometry - so it redraws.
                    MorseOutput::requestRepaint();
                    break;
#endif
            }     // end of "special cases"
      }           // end of "stored value is different"
  }               // end of "for all these preferences"
  updateTimings();

  pref.end();
}


uint8_t MorsePreferences::defaultValue[posSerialOut + 1];

// Copy the compile-time defaults out of pliste[] before anything overwrites
// them. Must be called from setup() *after* the factory-reset check and
// *before* readPreferences(): at that one moment pliste[].value still holds
// its initialiser (or the value resetDefaults() just put back), and a few
// lines later it holds the user's stored setting instead. resetDefaults()
// below depends on exactly the same property.
//
// Costs posSerialOut+1 bytes of BSS and leaves the pliste[] table untouched,
// which is the point: a parallel const array or an extra struct field would be
// one more positional list to keep in step with the prefPos enum (CLAUDE.md
// rule 10), and that list has drawn blood before.
void MorsePreferences::captureDefaults() {
  for (uint8_t i = 0; i <= posSerialOut; ++i)
      defaultValue[i] = pliste[i].value;
}

void MorsePreferences::resetDefaults() {
  pref.begin("morserino", false);                // open namespace in read/write mode

  for (uint8_t i = 0; i <= posSerialOut; ++i) {
        if (MorsePreferences::pliste[i].value != pref.getUChar(prefName[i], 255)) {
            pref.putUChar(prefName[i], MorsePreferences::pliste[i].value);
        }
  }

  pref.end();
}

boolean  MorsePreferences::recallSnapshot() {         // return true if we selected a real recall, false when it was cancelled
    //String snapname;
    String text;

    MorsePreferences::memPtr = 0;
    displayKeyerPreferencesMenu(posSnapRecall);
    if (!adjustKeyerPreference(posSnapRecall)) {
        text = "Snap " + String(MorsePreferences::memories[MorsePreferences::memPtr]+1) + " RECALLD";
        if(MorsePreferences::memCounter) {
          if (MorsePreferences::memPtr != MorsePreferences::memCounter)  {
            doReadSnapshot(MorsePreferences::memPtr);
            MorseOutput::printOnScroll(2, BOLD, 0, text);
            if (protocolActive())
              MorseJSON::jsonCreate("message", text, "");
            delay(1500);
            return true;
          }
          return false;
        }
    } return false;

}


void MorsePreferences::doReadSnapshot(uint8_t storePos) {
    String snapname; snapname.reserve(8);
    snapname = "snap" + String(MorsePreferences::memories[storePos]);
    readPreferences(snapname.c_str());
}



boolean MorsePreferences::storeSnapshot(uint8_t menu) {        // return true if we selected a real store, false when it was cancelled
    String text; text.reserve(20);

    MorsePreferences::memPtr = 0;
    displayKeyerPreferencesMenu(posSnapStore);
    adjustKeyerPreference(posSnapStore);
    Buttons:: volButton.Update();
    if (MorsePreferences::memPtr != 8)  {
        boolean ok = doWriteSnapshot(memPtr, menu);
        text = "Snap " + String(MorsePreferences::memPtr+1) + (ok ? " STORED " : " FAILED!");
        if (protocolActive())
          MorseJSON::jsonCreate("message", text, "");
        MorseOutput::printOnScroll(2, BOLD, 0, text);
        delay(ok ? 1000 : 2500);
        return ok;
      }
      return false;
}

// Serialise one snapshot into the blob format and write it (format: see
// decodeSnapshot). vals[] is a prefPos-indexed value map (255 = not contained).
// On success any legacy per-key entries are removed (frees ~30 entries per
// old-format snapshot); on failure the old content stays intact.
static boolean storeSnapshotBlob(const char* ns, const uint8_t vals[], uint8_t lastExec,
                                 uint8_t kochLen, uint8_t useCustom, const String &customSet) {
      uint8_t buf[SNAP_BLOB_MAX];
      uint16_t w = 0;
      buf[w++] = SNAP_BLOB_VERSION;
      uint16_t countAt = w++;                                  // patched below
      buf[w++] = lastExec;
      buf[w++] = kochLen;
      buf[w++] = useCustom;
      uint8_t l = customSet.length() > 51 ? 51 : customSet.length();
      buf[w++] = l;
      for (uint8_t i = 0; i < l; ++i)
          buf[w++] = customSet[i];
      uint8_t n = 0;
      for (uint8_t i = 0; i < posSerialOut; ++i) {
          if (!storedInSnapshot((prefPos) i) || vals[i] == 255)
              continue;
          uint16_t h = prefKeyHash(prefName[i]);
          buf[w++] = h & 0xFF;
          buf[w++] = h >> 8;
          buf[w++] = vals[i];
          ++n;
      }
      buf[countAt] = n;

      Preferences snap;
      boolean ok = false;
      if (snap.begin(ns, false)) {
          ok = (snap.putBytes("s", buf, w) == w);              // fails (0) when NVS is full — old content stays intact
          if (ok) {                                            // only then drop any legacy per-key entries
              for (uint8_t i = 0; i <= posSerialOut; ++i)
                  snap.remove(prefName[i]);
              snap.remove("lastExecuted");
              snap.remove("kochCharsLength");
              snap.remove("useCustomChar");
              snap.remove("customCharSet");
          }
          snap.end();
      }
      return ok;
}

boolean MorsePreferences::doWriteSnapshot(uint8_t storePos, uint8_t menuPos) {
      String snapname; snapname.reserve(8);

      MorsePreferences::menuPtr = menuPos;     // also store last menu selection
      snapname = "snap" + String(storePos);

      uint8_t vals[posSerialOut];              // current settings as a value map
      for (uint8_t i = 0; i < posSerialOut; ++i)
          vals[i] = storedInSnapshot((prefPos) i) ? pliste[i].value : 255;

      boolean ok = storeSnapshotBlob(snapname.c_str(), vals, menuPos,
                                     MorsePreferences::kochCharsLength,
                                     MorsePreferences::useCustomChars ? 1 : 0,
                                     MorsePreferences::customCharSet);

      if (ok) {                                                // mark the slot as used only on success:
          MorsePreferences::snapShots |= (1 << storePos);      // a failed store must not create a phantom snapshot
          updateMemory(MorsePreferences::snapShots);
          pref.begin("morserino", false);
          pref.remove("snapShots");
          pref.putUChar("snapShots", MorsePreferences::snapShots);
          pref.end();
      }
      return ok;
}

// Boot-time migration: convert legacy per-key snapshots (written by older
// firmware) to the blob format. Converted snapshots are skipped, so this is a
// cheap no-op on every boot after the first. Each conversion transiently needs
// ~7 free entries and then frees ~30, so it also works on a nearly full
// partition; a failed conversion is simply retried on the next boot.
void MorsePreferences::convertLegacySnapshots() {
    for (uint8_t s = 0; s < 8; ++s) {
        if (!(MorsePreferences::snapShots & (1 << s)))
            continue;
        String ns = "snap" + String(s);
        Preferences p;
        if (!p.begin(ns.c_str(), true))
            continue;                                        // bitmap set but namespace missing — nothing to convert
        boolean hasBlob = p.isKey("s");
        p.end();
        if (hasBlob)
            continue;
        uint8_t vals[posSerialOut];
        uint8_t lastExec, kochLen, useCustom;
        String customSet; customSet.reserve(52);
        if (!decodeSnapshot(ns.c_str(), vals, lastExec, kochLen, useCustom, customSet))
            continue;
        boolean ok = storeSnapshotBlob(ns.c_str(), vals, lastExec, kochLen, useCustom, customSet);
        if (!m32protocol)
            Serial.println("NVS snapshot " + String(s + 1)
                            + (ok ? ": converted to blob format" : ": conversion FAILED (NVS full?) - retry next boot"));
    }
}


void MorsePreferences::updateMemory(uint8_t temp) {         // temp is a bitmap, 1 byte long, with a bit set for each existing snapshot
  uint8_t t = temp;
  MorsePreferences::memCounter = 0;                                           // create / update an array  indicating the snapshot numbers  (memories) that are in use
        for (uint8_t i = 0; i<8; ++i) {
          if (t & 1) {     // mask rightmost bit
            MorsePreferences::memories[MorsePreferences::memCounter] = i;
            ++MorsePreferences::memCounter;
          }
          t = t >> 1;   // shift one position to the right
        }
}

void MorsePreferences::clearMemory(uint8_t ptr) {
  String text; text.reserve(24);

  text = doClearMemory(ptr);

  if (protocolActive())                                                            // output to m32protocol and screen
      MorseJSON::jsonCreate("message", text, "");
  MorseOutput::printOnScroll(2, BOLD, 0, text);
  delay(900);
}

String MorsePreferences::doClearMemory(uint8_t ptr) {
  String snapName; snapName.reserve(12);
  String text ; text.reserve(24);
  uint8_t snapNumber;
  const unsigned int l = 12;
  char repName[l];

  snapNumber = MorsePreferences::memories[ptr];
  snapName = "snap" + String(snapNumber);
  text = "Snap " + String(snapNumber+1) + " CLEARED";
  snapName.toCharArray(repName, l);

  pref.begin(repName, false);           //// open namespace that will be cleared
  pref.clear();
  pref.end();

  MorsePreferences::snapShots &= ~(1 << MorsePreferences::memories[ptr]);     // clear the bit in MorsePreferences::snapShots
  updateMemory(MorsePreferences::snapShots);                                  // and update the array of snapshot numbers

  pref.begin("morserino", false);                                             // open the namespace as read/write
  pref.remove("snapShots");
  pref.putUChar("snapShots", MorsePreferences::snapShots);                    // wite the new value of the bitmap snapshots into permanent storage
  pref.end();

  return text;
}

///////// read & write board version into NVS memory
#ifdef ORIGINAL_M32
void MorsePreferences::determineBoardVersion() {
    pref.begin("morserino", false);             // open the namespace as read/write
    MorsePreferences::boardVersion = pref.getUChar("boardVersion");
    MorsePreferences::boardVersion = 0;
    delay(100);
    if (MorsePreferences::boardVersion == 0) {                    // no board version had been set previously, so we determine and set it here
        const uint8_t oldbatt = 13; 
        // we measure voltage at pin 13; if V close to zero we have a 2.1 Heltec, so board 4
        //analogSetAttenuation(ADC_0db);
        //adcAttachPin(oldbatt);
        //analogSetClockDiv(128);           //  this value was found by experimenting - no clue what it really does :-(
        //analogSetPinAttenuation(oldbatt,ADC_11db);
        //DEBUG("Measuring: " + String(analogRead(oldbatt)));
        if(analogRead(oldbatt) > 1023) {
          MorsePreferences::boardVersion = 3;
          // DEBUG("boardV: 3");
        }
        else {MorsePreferences::boardVersion = 4; //DEBUG("boardV: 4");
        }
        pref.putUChar("boardVersion", MorsePreferences::boardVersion);
    }
    pref.end();
}
#endif

///////// write brightness preference into NVS memory
void MorsePreferences::writeBrightnessPreference(uint8_t val) {

    pref.begin("morserino", false);             // open the namespace as read/write
    pref.putUChar("brightness", val);          // store the new value
    pref.end();
}

//////// System Setup / LoRa Setup ///// Called when BALCK knob is pressed @ startup

void MorsePreferences::loraSystemSetup() {
    MorsePreferences::displayKeyerPreferencesMenu(posLoraBand);
    MorsePreferences::adjustKeyerPreference(posLoraBand);
    MorsePreferences::displayKeyerPreferencesMenu(posLoraQRG);
    MorsePreferences::adjustKeyerPreference(posLoraQRG);
    MorsePreferences::displayKeyerPreferencesMenu(posLoraPower);
    MorsePreferences::adjustKeyerPreference(posLoraPower);
    /// now store chosen values in Preferences
    pref.begin("morserino", false);             // open the namespace as read/write
    pref.putUChar("loraBand", MorsePreferences::loraBand);
    pref.putUInt("loraQRG", MorsePreferences::loraQRG);
    pref.putUChar("loraPower", MorsePreferences::loraPower);
    pref.end();
}

/////// System Setup / Battery Measurement Calibration  /////// called from system config (black knob at start-up)
void MorsePreferences::calibrateVoltageMeasurement() {
  //voltage_raw = volt / 19.2 * MorsePreferences::vAdjust;
  //DEBUG("v_raw: " + String(voltage_raw));
  MorsePreferences::displayKeyerPreferencesMenu(posVAdjust);
  MorsePreferences::adjustKeyerPreference(posVAdjust);
  pref.begin("morserino", false);             // open the namespace as read/write
  //DEBUG("Store " + String(MorsePreferences::vAdjust));
  pref.putUChar("vAdjust", MorsePreferences::vAdjust);
  pref.end();
}

void MorsePreferences::setVoltageAdjust(uint8_t newVAdjust) {
  MorsePreferences::vAdjust = newVAdjust;
  pref.begin("morserino", false);             // open the namespace as read/write
  pref.putUChar("vAdjust", newVAdjust);
  pref.end();
}

void MorsePreferences::flipScreen() {
  MorsePreferences::leftHanded = ! MorsePreferences::leftHanded;
  pref.begin("morserino", false);
  pref.putBool("leftHanded", MorsePreferences::leftHanded);
  pref.end();
}

#ifdef CONFIG_CN3_PADDLE
// Hardware Config menu action: let the user choose whether the CN3 connector carries a
// capacitive touch paddle (default) or a mechanical paddle/key. Modeled on confirmDelete()
// for the encoder chooser and on flipScreen() for the persist step. When the setting
// changes we reboot, so IO4/IO5 are re-initialised for the chosen mode from a clean state
// (touch peripheral vs. INPUT_PULLUP) in setup().
void MorsePreferences::cn3PaddleConfig() {
  const String emptyLine = "                    ";
  const int maxLength = 18;
  String valueLine;
  int8_t t;
  uint8_t choice = MorsePreferences::cn3Mechanical ? 1 : 0;   // 0 = Touch, 1 = Mechanical
  const char* options[] = {"Touch", "Mechanical"};

  MorseOutput::clearStatusLine();
  MorseOutput::clearScrollLines();
  MorseOutput::printOnStatusLine(true, 0, "CN3 Paddle Type:");
  String itemLine = "CN3 Connector";
  itemLine += emptyLine.substring(0, maxLength - itemLine.length());
  MorseOutput::printOnScroll(1, BOLD, 0, itemLine);

  valueLine = String(options[choice]);
  valueLine += emptyLine.substring(0, maxLength - valueLine.length());
  MorseOutput::printOnScroll(2, REGULAR, 1, valueLine);
  MorseOutput::printOnScroll(2, INVERSE_BOLD, 0, ">");
  MorseOutput::refreshDisplay();

  while (true) {
    Buttons::modeButton.Update();
    switch (Buttons::modeButton.clicks) {
      case -1 :   // long press = cancel, leave setting unchanged
                  return;
      case  1 : { // short press = confirm current selection
                  boolean newVal = (choice == 1);
                  if (newVal != MorsePreferences::cn3Mechanical) {
                      MorsePreferences::cn3Mechanical = newVal;
                      pref.begin("morserino", false);
                      pref.putBool("cn3Mech", newVal);
                      pref.end();
                      ESP.restart();          // reboot so IO4/IO5 come up in the chosen mode
                  }
                  return;
                }
    }
    if ((t = checkEncoder())) {
      MorseOutput::pwmClick(MorsePreferences::sidetoneVolume);
      choice = (choice + 1) % 2;              // toggle between Touch and Mechanical
      valueLine = String(options[choice]);
      valueLine += emptyLine.substring(0, maxLength - valueLine.length());
      MorseOutput::printOnScroll(2, REGULAR, 1, valueLine);
      MorseOutput::printOnScroll(2, INVERSE_BOLD, 0, ">");
      MorseOutput::refreshDisplay();
    }
  }
}
#endif // CONFIG_CN3_PADDLE

void MorsePreferences::fireCharSeen(boolean wpmOnly)
{
    pref.begin("morserino", false);             // open the namespace as read/write
    pref.putUChar("wpm", MorsePreferences::wpm);
    if (!wpmOnly)
    {
        pref.putUChar("tLeft", MorsePreferences::tLeft);
        pref.putUChar("tRight", MorsePreferences::tRight);
    }
    pref.end();
}


void MorsePreferences::writeWordPointer() {
    pref.begin("morserino", false);
    
    if ((MorsePreferences::fileWordPointer != pref.getUInt("fileWordPtr")))
        pref.putUInt("fileWordPtr", MorsePreferences::fileWordPointer); // update word pointer if necessary (if we ran player before)
    
    // Also persist the current part's word pointer
    if (filePartCount >= 2) {
        fileParts[filePartSelected].wordPointer = fileWordPointer;
        char key[12];
        snprintf(key, sizeof(key), "fPartWP%d", filePartSelected);
        if (fileWordPointer != pref.getUInt(key, 0))
            pref.putUInt(key, fileWordPointer);
    }
    
    pref.end();
}
 
void MorsePreferences::writeVolume()
{
    pref.begin("morserino", false);                     // open the namespace as read/write
    if (pref.getUChar("sidetoneVolume") != MorsePreferences::sidetoneVolume)
        pref.putUChar("sidetoneVolume", MorsePreferences::sidetoneVolume);  // store the last volume, if it has changed
    pref.end();
}

void MorsePreferences::writeLastExecuted(uint8_t menuPtr)
{
    pref.begin("morserino", false);             // open the namespace as read/write
    pref.putUChar("lastExecuted", menuPtr);   // store last executed command
    pref.end();                                 // close namespace
}

void MorsePreferences::writeWifiInfoMultiple(
  const String& ssid1, const String& passwd1, const String& trxpeer1,
  const String& ssid2, const String& passwd2, const String& trxpeer2,
  const String& ssid3, const String& passwd3, const String& trxpeer3
  )
{
    pref.begin("morserino", false);             // open the namespace as read/write

    if (ssid1 != "")
      MorsePreferences::wlanSSID1 = ssid1;
    if (passwd1 != "")
      MorsePreferences::wlanPassword1 = passwd1;
    //if (trxpeer != "")
      MorsePreferences::wlanTRXPeer1 = trxpeer1;

    if (MorsePreferences::wlanSSID1 != pref.getString("wlanSSID1"))
        pref.putString("wlanSSID1", MorsePreferences::wlanSSID1);
    if (MorsePreferences::wlanPassword1 != pref.getString("wlanPassword1"))
        pref.putString("wlanPassword1", MorsePreferences::wlanPassword1);
    if (MorsePreferences::wlanTRXPeer1 != pref.getString("wlanTRXPeer1"))
        pref.putString("wlanTRXPeer1", MorsePreferences::wlanTRXPeer1);

    if (ssid2 != "")
      MorsePreferences::wlanSSID2 = ssid2;
    if (passwd2 != "")
      MorsePreferences::wlanPassword2 = passwd2;
    //if (trxpeer != "")
      MorsePreferences::wlanTRXPeer2 = trxpeer2;

    if (MorsePreferences::wlanSSID2 != pref.getString("wlanSSID2"))
        pref.putString("wlanSSID2", MorsePreferences::wlanSSID2);
    if (MorsePreferences::wlanPassword2 != pref.getString("wlanPassword2"))
        pref.putString("wlanPassword2", MorsePreferences::wlanPassword2);
    if (MorsePreferences::wlanTRXPeer2 != pref.getString("wlanTRXPeer2"))
        pref.putString("wlanTRXPeer2", MorsePreferences::wlanTRXPeer2);

    if (ssid3 != "")
      MorsePreferences::wlanSSID3 = ssid3;
    if (passwd3 != "")
      MorsePreferences::wlanPassword3 = passwd3;
    //if (trxpeer != "")
      MorsePreferences::wlanTRXPeer3 = trxpeer3;

    if (MorsePreferences::wlanSSID3 != pref.getString("wlanSSID3"))
        pref.putString("wlanSSID3", MorsePreferences::wlanSSID3);
    if (MorsePreferences::wlanPassword3 != pref.getString("wlanPassword3"))
        pref.putString("wlanPassword3", MorsePreferences::wlanPassword3);
    if (MorsePreferences::wlanTRXPeer3 != pref.getString("wlanTRXPeer3"))
        pref.putString("wlanTRXPeer3", MorsePreferences::wlanTRXPeer3);

    pref.end();

    writeWifiInfo(ssid1, passwd1, trxpeer1);
}

#ifdef CONFIG_M32KIP
String MorsePreferences::kipPsk;

// One string in the existing namespace: 1 + ceil((len+1)/32) NVS entries, so two for any sane passphrase.
// Costed against the budget in CLAUDE.md §4 before adding it; the key name is 6 characters, well inside the
// 15-character limit that fails silently.
void MorsePreferences::writeKipPsk(const String& psk) {
    MorsePreferences::kipPsk = psk;
    pref.begin("morserino", false);
    if (!pref.putString("kipPsk", MorsePreferences::kipPsk))
        DEBUG("kipPsk not stored - NVS full?");     // put*() fails silently when NVS is full
    pref.end();
}

// The one rule for a pass phrase typed by a person, wherever they type it: the characters the on-device entry
// offers (so a phrase set elsewhere can always be typed on the device too), 12 to 32 of them.
bool MorsePreferences::kipPskValid(const String& psk) {
    if (psk.length() < KIP_PSK_MIN || psk.length() > KIP_PSK_MAX)
        return false;
    for (unsigned i = 0; i < psk.length(); i++)
        if (!strchr(MorseTextEntry::CHARSET_PASSPHRASE, psk[i]))
            return false;
    return true;
}

uint16_t MorsePreferences::kipPort = 7374;          // M32Kip::DEFAULT_PORT; this file stays free of the protocol header

// One uint16 key (1 NVS entry), and only while an override is in force: 0 removes it again, because NVS never
// shrinks by itself (CLAUDE.md §4 c).
void MorsePreferences::writeKipPort(uint16_t port) {
    pref.begin("morserino", false);
    if (port == 0) {
        MorsePreferences::kipPort = 7374;
        if (pref.isKey("kipPort")) pref.remove("kipPort");
    } else {
        MorsePreferences::kipPort = port;
        if (!pref.putUShort("kipPort", port))
            DEBUG("kipPort not stored - NVS full?");
    }
    pref.end();
}

// The Rig Delay choices. Index 0 is Adaptive. A mapped list rather than a raw number of 10 ms units, so the display
// and the Accessibility Edition both give the value in milliseconds instead of a bare "15".
// The five Remote Rig settings, and nothing else (D17). Deliberately NOT writePreferences(): that one walks the whole
// namespace - WiFi strings, Koch filter, brightness, every pliste entry - and calls koch.setup() on the way. This
// runs on a Rig that is keying a transmitter, where a multi-millisecond stall puts an edge out late; today's 25 WPM
// outliers came from exactly that class of fault. Each value is compared before it is written, so a set that changes
// one parameter costs one flash write, and a set that changes nothing costs none.
void MorsePreferences::writeRigCfg() {
    static const prefPos items[] = { posKipPlayout, posKipMaxKeyer, posKipMaxManual,
                                     posKipFirstExt, posKipHang };
    pref.begin("morserino", false);
    for (uint8_t i = 0; i < sizeof(items) / sizeof(items[0]); i++) {
        prefPos p = items[i];
        if (pref.getUChar(prefName[p], 0xFF) != pliste[p].value)
            if (!pref.putUChar(prefName[p], pliste[p].value))
                DEBUG("rig cfg not stored - NVS full?");     // put*() fails silently when NVS is full
    }
    pref.end();
}

uint16_t MorsePreferences::kipPlayoutMs(uint8_t value) {
    static const uint16_t ms[] = {0, 50, 100, 150, 200, 250, 300, 400, 500, 600};
    return value < sizeof(ms) / sizeof(ms[0]) ? ms[value] : 0;
}
#endif

void MorsePreferences::writeWifiInfo(const String& ssid, const String& passwd, const String& trxpeer)
{
    if (ssid != "")
      MorsePreferences::wlanSSID = ssid;
    if (passwd != "")
      MorsePreferences::wlanPassword = passwd;
    //if (trxpeer != "")
      MorsePreferences::wlanTRXPeer = trxpeer;
    
      pref.begin("morserino", false);             // open the namespace as read/write
    if (MorsePreferences::wlanSSID != pref.getString("wlanSSID"))
        pref.putString("wlanSSID", MorsePreferences::wlanSSID);
    if (MorsePreferences::wlanPassword != pref.getString("wlanPassword"))
        pref.putString("wlanPassword", MorsePreferences::wlanPassword);
    if (MorsePreferences::wlanTRXPeer != pref.getString("wlanTRXPeer"))
        pref.putString("wlanTRXPeer", MorsePreferences::wlanTRXPeer);

    pref.end();

}

void MorsePreferences::setCurrentOptions(prefPos *current, int size) {
  MorsePreferences::currentOptions = current;
  currentOptionSize = size;
}

void MorsePreferences::setCwMem(uint8_t number, String value) {           // store CW memories in preferences
  String memName = "cwmem" + String(number);
  char buf[8];
  memName.toCharArray(buf,7);
  pref.begin("morserino", false);     // open read/write
  if (value != "")
    pref.putString(buf, value);
  else
    pref.remove(buf);
  pref.end();
}

void MorsePreferences::getCwMem() {
  char buf[8];
  String value; value.reserve(48);
  MorsePreferences::cwMemMask = 0;
  for (uint8_t i = 1; i<9; ++i) {
    String memName =  "cwmem" + String(i);
    memName.toCharArray(buf,7);
    value = pref.getString(buf, "");
    value.toCharArray(MorsePreferences::cwMem[i-1],48);
    if (value != "")
        MorsePreferences::cwMemMask |= 1 << (i-1);
  }
}

// File Part Handling for player.txt multipart files
// Scan player.txt for multipart separators.
// Called after file upload and on startup (readFilePartData).
//
// A separator line starts with <c> or \c, followed by optional spaces,
// then $, then optional spaces, then the chapter name until EOL.
// The first line of the file must be a separator for multipart to activate.
 
void MorsePreferences::scanFileParts() {
    File f = SPIFFS.open("/player.txt", "r");
    if (!f) {
        filePartCount = 0;
        return;
    }
 
    uint8_t partCount = 0;
    uint32_t fileSize = f.size();
    bool firstLine = true;
    bool isMultipart = false;
 
    // Read file line by line, looking for separator lines
    while (f.available() && partCount < MAX_FILE_PARTS) {
        uint32_t lineStart = f.position();
        
        // Read one line into a buffer
        char lineBuf[80];
        int lineLen = 0;
        while (f.available() && lineLen < (int)sizeof(lineBuf) - 1) {
            char c = f.read();
            if (c == '\n') break;
            if (c == '\r') continue;
            lineBuf[lineLen++] = c;
        }
        lineBuf[lineLen] = '\0';
        
        // Skip to end of line if it was longer than our buffer
        if (lineLen == sizeof(lineBuf) - 1) {
            while (f.available()) {
                if (f.read() == '\n') break;
            }
        }
 
        // Check if this line is a separator: starts with <c> or \c
        int pos = 0;
        // Skip leading whitespace
        while (pos < lineLen && lineBuf[pos] == ' ') pos++;
        
        bool isSeparator = false;
        if (pos + 3 <= lineLen && lineBuf[pos] == '<' && 
            lineBuf[pos+1] == 'c' && lineBuf[pos+2] == '>') {
            pos += 3;
            isSeparator = true;
        }
        else if (pos + 2 <= lineLen && lineBuf[pos] == '\\' && lineBuf[pos+1] == 'c') {
            pos += 2;
            isSeparator = true;
        }
 
        if (!isSeparator) {
            if (firstLine) {
                // First line is not a separator → not a multipart file
                break;
            }
            firstLine = false;
            continue;
        }
        firstLine = false;
 
        // Found a separator line. Look for $ sign
        while (pos < lineLen && lineBuf[pos] == ' ') pos++;  // skip spaces
        
        if (pos < lineLen && lineBuf[pos] == '$') {
            pos++;  // skip $
            while (pos < lineLen && lineBuf[pos] == ' ') pos++;  // skip spaces after $
            
            if (!isMultipart && partCount == 0) {
                isMultipart = true;   // first separator found on first line
            }
            
            if (isMultipart) {
                // Close the previous part's endOffset
                if (partCount > 0) {
                    fileParts[partCount - 1].endOffset = lineStart;
                }
                
                // Record this part. Preserve wordPointer — that is playback
                // state (loaded from NVS at boot, updated during play), not
                // file structure. The upload path resets it explicitly.
                FilePart& part = fileParts[partCount];
                // startOffset = position AFTER the separator line
                part.startOffset = f.position();   // current position is right after this line
                part.endOffset = fileSize;          // will be updated when next separator is found
                
                // Copy chapter name
                int nameLen = lineLen - pos;
                if (nameLen > 23) nameLen = 23;
                memcpy(part.name, &lineBuf[pos], nameLen);
                part.name[nameLen] = '\0';
                // Trim trailing spaces
                while (nameLen > 0 && part.name[nameLen - 1] == ' ') {
                    part.name[--nameLen] = '\0';
                }
                
                partCount++;
            }
        }
    }
 
    f.close();
    
    if (partCount < 2) {
        // Need at least 2 parts for multipart mode
        // (1 separator on the first line alone doesn't make sense)
        filePartCount = 0;
    } else {
        filePartCount = partCount;
    }
    
    // Reset selection if out of range
    if (filePartSelected >= filePartCount)
        filePartSelected = 0;
}
 
 
// Persist part data to NVS preferences
void MorsePreferences::writeFilePartData() {
    pref.begin("morserino", false);
    pref.putUChar("fPartCount", filePartCount);
    pref.putUChar("fPartSel", filePartSelected);
    
    // Store word pointers for each part
    for (int i = 0; i < filePartCount && i < MAX_FILE_PARTS; i++) {
        char key[12];
        snprintf(key, sizeof(key), "fPartWP%d", i);
        pref.putUInt(key, fileParts[i].wordPointer);
    }
    
    // Store part offsets and names (needed to avoid re-scanning)
    for (int i = 0; i < filePartCount && i < MAX_FILE_PARTS; i++) {
        char key[12];
        snprintf(key, sizeof(key), "fPartS%d", i);
        pref.putUInt(key, fileParts[i].startOffset);
        snprintf(key, sizeof(key), "fPartE%d", i);
        pref.putUInt(key, fileParts[i].endOffset);
        snprintf(key, sizeof(key), "fPartN%d", i);
        pref.putString(key, fileParts[i].name);
    }

    // Remove keys of parts that no longer exist. They used to be left behind
    // forever: a 16-part file followed by a 2-part file leaked 14 x 5 NVS
    // entries — a sixth of the whole partition (removing absent keys is a no-op).
    for (int i = filePartCount; i < MAX_FILE_PARTS; i++) {
        char key[12];
        snprintf(key, sizeof(key), "fPartWP%d", i); pref.remove(key);
        snprintf(key, sizeof(key), "fPartS%d", i);  pref.remove(key);
        snprintf(key, sizeof(key), "fPartE%d", i);  pref.remove(key);
        snprintf(key, sizeof(key), "fPartN%d", i);  pref.remove(key);
    }

    pref.end();
}
 
// Load part data from NVS
void MorsePreferences::readFilePartData() {
    pref.begin("morserino", true);   // read-only
    filePartCount = pref.getUChar("fPartCount", 0);
    filePartSelected = pref.getUChar("fPartSel", 0);
    
    if (filePartCount > MAX_FILE_PARTS) filePartCount = MAX_FILE_PARTS;
    if (filePartSelected >= filePartCount && filePartCount > 0) filePartSelected = 0;
    
    for (int i = 0; i < filePartCount; i++) {
        char key[12];
        snprintf(key, sizeof(key), "fPartWP%d", i);
        fileParts[i].wordPointer = pref.getUInt(key, 0);
        snprintf(key, sizeof(key), "fPartS%d", i);
        fileParts[i].startOffset = pref.getUInt(key, 0);
        snprintf(key, sizeof(key), "fPartE%d", i);
        fileParts[i].endOffset = pref.getUInt(key, 0);
        snprintf(key, sizeof(key), "fPartN%d", i);
        String name = pref.getString(key, "");
        strncpy(fileParts[i].name, name.c_str(), 23);
        fileParts[i].name[23] = '\0';
    }
    
    pref.end();
}
 

//////// methods for class Koch ///////////////////////////////////////////////////////

Koch::Koch() {
}

void MorsePreferences::wordLengthLimits(uint8_t value, uint8_t &minLen, uint8_t &maxLen) {
  minLen = 1;
  maxLen = 99;
  if (value == WORD_LENGTH_MIN4)
    minLen = 4;
  else if (value >= 1 && value <= 5)
    maxLen = value + 1;
}

static inline int kochWordWeight(int i) {
#ifdef CONFIG_ENGLISH_OXFORD
  return englishWordWeight(i);
#else
  return 1;
#endif
}

static inline const char* kochWord(int i) {
#ifdef CONFIG_ENGLISH_OXFORD
  return englishWord(i);
#else
  return EnglishWords::words[i];
#endif
}

void Koch::createWords(uint8_t lengthPref, uint8_t koch) {           // mark the words that pass the Koch (or custom char) filter and the Word Length
  uint8_t rank[128];                                                  // char -> Koch position (1-based), as wordIsKoch() counts it
  memset(rank, kochCharsLength + 1, sizeof(rank));
  const String& charSet = MorsePreferences::useCustomChars ? MorsePreferences::customCharSet : kochCharSet;
  for (int i = charSet.length() - 1; i >= 0; --i)                      // backwards, so the first occurrence wins (indexOf)
    if ((uint8_t) charSet[i] < 128)
      rank[(uint8_t) charSet[i]] = i + 1;

  uint8_t minLen, maxLen;
  MorsePreferences::wordLengthLimits(lengthPref, minLen, maxLen);
  for (int pass = 0; pass < 2; ++pass) {
    memset(wordBits, 0, sizeof(wordBits));
    numberOfWords = 0;
    wordWeightSum = 0;
    for (int i = 0; i < KOCH_WORDS; ++i) {
      const char* w = kochWord(i);
      uint8_t l = 0, highest = 0;
      for (; w[l]; ++l)
        highest = _max(highest, (uint8_t) w[l] < 128 ? rank[(uint8_t) w[l]] : (uint8_t) (kochCharsLength + 1));
      if (l < minLen || l > maxLen || highest > koch)
        continue;
      wordBits[i >> 3] |= 1 << (i & 7);
      ++numberOfWords;
      wordWeightSum += kochWordWeight(i);
    }
    if (numberOfWords || minLen == 1)
      break;
    minLen = 1;                                                       // "4 or more" left nothing (early lesson): any length that fits
  }
}

void Koch::createAbbr(uint8_t maxl, uint8_t koch) {                  // this function creates an array of abbrevs that are compliant to Koch filter and max word length
  numberOfAbbr = 0;
  maxl = (maxl == 0 ? 0 : maxl+1);

  //DEBUG("ptr: " + String(maxl));
  for (int i = Abbrev::ABBREV_POINTER[maxl]; i< Abbrev::ABBREV_NUMBER_OF_ELEMENTS; ++i) {     // do this for all words with max length maxl
    // DEBUG(Abbrev::abbreviations[i]);
      if (wordIsKoch(Abbrev::abbreviations[i]) <= koch)
          abbrIndices[numberOfAbbr++] = i;
  }
}

uint8_t Koch::wordIsKoch(String thisWord) {   /// returns the highest Koch sequence number of a word; if it is not in the charset, return a high number
  uint8_t thisKoch = 0;
  int index;
  uint8_t l = thisWord.length();
  String charSet;
  charSet.reserve(53);

  charSet = MorsePreferences::useCustomChars ? MorsePreferences::customCharSet : kochCharSet;
  //DEBUG("set: " + charSet + " word: " + thisWord);
  for ( int i = 0; i< l; ++i) {
    index = charSet.indexOf(thisWord.charAt(i))+1;
    if (index == 0)
      index = kochCharsLength + 1;
    thisKoch = _max(thisKoch, index);
    //DEBUG("thisKoch: " + String(thisKoch));
  }
  return thisKoch;
}


void Koch::setup() {                                                // create the Koch tables according to custom char or Koch filter, and length
  if (MorsePreferences::useCustomChars)
    setCustomChars(MorsePreferences::customCharSet);
  else
    setKochChars(MorsePreferences::pliste[posKochSeq].value);
  //// populate the array for abbreviations and words according to length and Koch filter
  createWords(MorsePreferences::pliste[posWordLength].value, MorsePreferences::kochFilter) ;  //
  createAbbr(MorsePreferences::pliste[posAbbrevLength].value, MorsePreferences::kochFilter);

  String charSet = getCharSet();
  uint8_t probability = 0;
  for (int i = 0; i < kochCharsLength; i++)
  {
    if (i >= charSet.length())
      probability = 0;
    else if (i > charSet.length() - 6)
      probability = 7 + i - charSet.length();
    else
      probability = 1;

    adaptiveProbabilities[i] = probability;
  }

  initSequence = getRandomCharSet();
  initSequenceIndex = 0;
}

void Koch::setKochChars(uint8_t sequence) { // define the demanded Koch character set: Koch sequenze: 0 = native/JLMC, 1 = LCWO, 2 = CW Academy, 3 = LICW, 4 = Custom
    // Bounds bookkeeping lives here (mirroring setCustomChars()) so every caller of
    // koch.setup() gets correct kochCharsLength/kochMinimum/kochMaximum for the
    // selected sequence, not just the ones that also call handleKochSequence()/
    // handleCarouselChange().
    switch (sequence) {
        case 1: kochCharSet = lcwoKochChars;
                break;
        case 2: kochCharSet = cwacKochChars;
                break;
        case 3: {
                uint8_t l = setupLICWkochChars(MorsePreferences::pliste[posCarouselStart].value);
                kochCharSet = licwKochChars;
                MorsePreferences::kochCharsLength = MorsePreferences::kochMaximum = l;
                MorsePreferences::kochMinimum = l > 18 ? 19 : 1;
                MorsePreferences::kochFilter = constrain(MorsePreferences::kochFilter, MorsePreferences::kochMinimum, MorsePreferences::kochMaximum);
                return;
                }
        default:kochCharSet = morserinoKochChars;
                break;
    }
    MorsePreferences::kochCharsLength = MorsePreferences::kochMaximum = sizeof(adaptiveProbabilities) / sizeof(adaptiveProbabilities[0]);
    MorsePreferences::kochMinimum = 1;
    MorsePreferences::kochFilter = constrain(MorsePreferences::kochFilter, MorsePreferences::kochMinimum, MorsePreferences::kochMaximum);
}


uint8_t Koch::setupLICWkochChars(uint8_t start) {  // set up the string of characters used for LICW carousel Koch training, return length
    // depends on: carouselStart
    uint8_t l;
    char temp[48];
    int pos = 0;
 
    if (start < 6) {    // BC 1
        int segLen = 18 - 3 * start;
        memcpy(&temp[pos], &licwAllKochChars[3 * start], segLen);
        pos += segLen;
        if (start > 0) {
            memcpy(&temp[pos], licwAllKochChars, 3 * start);
            pos += 3 * start;
        }
        l = 18;
    } else {          // BC 2
        memcpy(&temp[pos], licwAllKochChars, 18);               // first 18 chars
        pos += 18;
        int segLen = 44 - 3 * start;
        memcpy(&temp[pos], &licwAllKochChars[3 * start], segLen);
        pos += segLen;
        if (start > 6) {
            int seg2 = 3 * start - 18;
            memcpy(&temp[pos], &licwAllKochChars[18], seg2);
            pos += seg2;
        }
        l = 44;
    }
    temp[pos] = '\0';
 
    licwKochChars = temp;   // licwKochChars is a String member — this works
    return l;
}
 
void Koch::setCustomChars(const String& chars) {          // define the custom character set
   MorsePreferences::customCharSet = chars;
   uint8_t capacity = sizeof(adaptiveProbabilities) / sizeof(adaptiveProbabilities[0]);
   if (chars.length() == 0) {
       // Nothing to index into. Fall back to the full built-in range instead of
       // clamping (and persisting) the user's saved lesson down to 1 - this branch
       // is reachable even with useCustomChars still true (e.g. an empty NVS copy
       // before the first file upload), so it must not discard that lesson value.
       MorsePreferences::kochCharsLength = MorsePreferences::kochMaximum = capacity;
       MorsePreferences::kochMinimum = 1;
       return;
   }
   // Koch Lesson indexes into this set for Custom Chars, so its range must track
   // the set's actual length (capped to the adaptiveProbabilities[] capacity).
   uint8_t len = _min((size_t) chars.length(), (size_t) capacity);
   MorsePreferences::kochCharsLength = MorsePreferences::kochMaximum = len;
   MorsePreferences::kochMinimum = 1;
   MorsePreferences::kochFilter = constrain(MorsePreferences::kochFilter, MorsePreferences::kochMinimum, MorsePreferences::kochMaximum);
}

String Koch::getNewChar() {                     // for Koch Learn New Character
  if (MorsePreferences::useCustomChars)
    return String(MorsePreferences::customCharSet.charAt(MorsePreferences::kochFilter - 1));
  return String(kochCharSet.charAt(MorsePreferences::kochFilter - 1));
}

String Koch::getKochChar(uint8_t i) {           // get a String consisting of a single character at pos i in kochCharSet (i starting with 0)
  if (MorsePreferences::useCustomChars)
    return String(MorsePreferences::customCharSet.charAt(i));
  return String(kochCharSet.charAt(i));
}

// Practice Chars Boost (posRandomBoost) for Koch: how many times a character
// Koch's own scheme just drew may be re-rolled if it isn't a Practice Set
// character. This deliberately leaves Koch's own weighting (its "drill the
// newer/adaptive characters more" logic below and in getAdaptiveChar())
// completely untouched - a redraw asks that same scheme again, so a Practice
// Set character only comes up more often in proportion to how often Koch's
// own logic would already have offered it. 1 attempt = no boost (Off, or no
// Practice Set defined).
//
// NOTE: this is bounded rejection sampling (redraw N times), a different
// mechanism from the exact weighted draw the non-Koch Random Characters path
// uses in getRandomChars() (m32_v6.ino). The two are NOT calibrated against
// each other - "Moderate"/"Strong" land in roughly the same statistical
// ballpark on both paths, by design (touching Koch's own weighting was ruled
// out), but they are not the same number twice. Do not "fix" one to match
// the other's numbers.
static uint8_t practiceBoostAttempts() {
    uint8_t level = MorsePreferences::pliste[posRandomBoost].value;
    if (!level || MorsePreferences::practiceCharSet.length() == 0)
        return 1;
    static const uint8_t attempts[] = {3, 8};      // Moderate, Strong
    return attempts[level - 1];
}

String Koch::getRandomChar(int maxl) {                  // get a random character word for Koch, with max length maxl
    String result = "";
    result.reserve(7);
    uint8_t tries = practiceBoostAttempts();

    if (MorsePreferences::useCustomChars) {
        String activeSet = getCharSet();                       // Koch Lesson limits the pool to its first N custom characters
        for (int i = 0; i < maxl; ++i ) {
            char c;
            uint8_t t = 0;
            do {
                c = activeSet.charAt(random(activeSet.length()));
            } while (++t < tries && MorsePreferences::practiceCharSet.indexOf(c) < 0);
            result += c;
        }
    }
    else {
        int endk =  MorsePreferences::kochFilter;               // kochChars = "mkrsuaptlowi.njef0yv,g5/q9zh38b?427c1d6x-=KA+SNE@:"
        for (int i = 0; i < maxl; ++i) {                        //              1   5    1    5    2    5    3    5    4    5    5
            char c;
            uint8_t t = 0;
            do {
                if (random(3))                                  // in Koch mode, we generate the last third of the chars learned  a bit more often
                    c = kochCharSet.charAt(random(endk));
                else
                    c = kochCharSet.charAt(random(2*endk/3, endk));
            } while (++t < tries && MorsePreferences::practiceCharSet.indexOf(c) < 0);
            result += c;
        }
    }
    return result;
}

String Koch::getRandomWord() {                       // get a random english word for Koch (preselected with max length and Koch filter (or custom character filter)
  if (numberOfWords == 0)
    return getRandomChar(1);

  int32_t r = random((long) wordWeightSum);                           // weighted by frequency, as the CW Generator picks
  for (int i = 0; i < KOCH_WORDS; ++i)
    if (wordBits[i >> 3] & (1 << (i & 7)))
      if ((r -= kochWordWeight(i)) < 0)
        return kochWord(i);
  return getRandomChar(1);                                            // not reached
}

String Koch::getRandomAbbrev() {
    if (numberOfAbbr == 0)
    return getRandomChar(1);

    uint16_t index = abbrIndices[random(numberOfAbbr)];
    return Abbrev::abbreviations[index];
}

String Koch::getAdaptiveChar(int maxl) {
  String result = getInitChar(maxl);
  String charSet = getCharSet();
  result.reserve(7);
  int16_t probabilitySum = getProbabilitySum();
  uint8_t tries = practiceBoostAttempts();

  while (result.length() < maxl)
  {
    // charSet.charAt(0) is only a placeholder in case the invariant below is
    // ever violated (adaptiveProbabilities[]/charSet falling out of sync, so
    // the inner loop's randomOffset never goes negative) - normally the inner
    // loop always assigns a real character on every attempt, so this default
    // is never actually used, but it must not be '\0': appending that would
    // silently corrupt the generated group with a NUL byte instead.
    char c = charSet.charAt(0);
    for (uint8_t t = 0; t < tries; ++t) {
      int16_t randomOffset = random(probabilitySum);

      for (int j = 0; j < charSet.length(); j++)
      {
        randomOffset -= adaptiveProbabilities[j];
        if (randomOffset < 0)
        {
          c = charSet.charAt(j);
          break;
        }
      }
      if (MorsePreferences::practiceCharSet.indexOf(c) >= 0)
        break;                      // hit a Practice Set character, stop rerolling
    }
    result += c;
  }

  return result;
}

int16_t Koch::getProbabilitySum()
{
  int16_t sum = 0;
  for (int i = 0; i < kochCharsLength; i++)
  {
    sum += adaptiveProbabilities[i];
  }
  return sum;
}

String Koch::getInitChar(int maxl)
{
  String result;

  if (initSequenceIndex >= initSequence.length())
    return result;

  result.reserve(maxl);

  while (result.length() < maxl && initSequenceIndex < initSequence.length())
  {
    result += initSequence.charAt(initSequenceIndex);
    initSequenceIndex++;
        }

  return result;
}

String Koch::getCharSet()
{
  if (MorsePreferences::useCustomChars)
    return MorsePreferences::customCharSet.substring(0, _min((size_t) MorsePreferences::kochFilter, MorsePreferences::customCharSet.length()));
  else
    return kochCharSet.substring(0, MorsePreferences::kochFilter);
}

String Koch::getRandomCharSet()
{
  String charSet = getCharSet();
  String randomCharSet;
  randomCharSet.reserve(charSet.length());

  for (int i = 0; i < charSet.length(); i++)
  {
    int charIndex = random(charSet.length() - i);
    randomCharSet += charSet.charAt(charIndex);
    charSet.setCharAt(charIndex, charSet.charAt(charSet.length() - i - 1));
  }

  return randomCharSet;
}

void Koch::increaseWordProbability(String& expected, String& received)
{
  int failedIndex = getFailedCharIndex(expected, received);
  if (failedIndex == -1)
    return;

  increaseCharProbability(expected.charAt(failedIndex), 4);

  if (failedIndex > 0 && expected.charAt(failedIndex - 1) != expected.charAt(failedIndex))
    increaseCharProbability(expected.charAt(failedIndex - 1), 2);
  if ((failedIndex + 1) < expected.length() && expected.charAt(failedIndex + 1) != expected.charAt(failedIndex))
    increaseCharProbability(expected.charAt(failedIndex + 1), 2);
}

int Koch::getFailedCharIndex(String& expected, String& received)
{
  for (int i = 0; i < expected.length(); i++)
  {
    if (i >= received.length())
      return i;

    if (expected.charAt(i) != received.charAt(i))
      return i;
  }

  return -1;
}

void Koch::increaseCharProbability(char c, uint8_t count)
{
  String charSet = getCharSet();
  int increaseIndex = charSet.indexOf(c);

  adaptiveProbabilities[increaseIndex] += count;

  if (adaptiveProbabilities[increaseIndex] > charSet.length())
    adaptiveProbabilities[increaseIndex] = charSet.length();
}

void Koch::decreaseWordProbability(String& word)
{
  for (int i = 0; i < word.length(); i++)
  {
    decreaseCharProbability(word.charAt(i));
  }
}

void Koch::decreaseCharProbability(char c)
{
  String charSet = getCharSet();
  int decreaseIndex = charSet.indexOf(c);

  if (adaptiveProbabilities[decreaseIndex] > 1)
    adaptiveProbabilities[decreaseIndex]--;
}
