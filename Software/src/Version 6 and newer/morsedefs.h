#ifndef MORSEDEFS_H_
#define MORSEDEFS_H_

/******************************************************************************************************************************
 *  Software for the Morserino-32 (M32) multi-functional Morse code machine, based on the Heltec WiFi LORA (ESP32) module   ***
 *  Copyright (C) 2018-2025  Willi Kraml, OE1WKL                                                                            ***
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

#include "Arduino.h"
#include <ESP32Encoder.h>   // https://github.com/madhephaestus/ESP32Encoder.git
#include <ArduinoJson.h>
#include "ClickButton.h"   // button control library
#include "WiFi.h"
#include <WiFiUdp.h>       // UDP lib for WiFi TRX
#include <AsyncUDP.h>      // UDP lib for WiFi TRX
#include <esp_now.h>       // EspNow will use the next few libs
#include <QuickEspNow.h>
#include <Comms_hal.h>
#include <QuickEspNow_esp32.h>
#include <RingBuffer.h>
#include <Preferences.h>   // ESP 32 library for storing things in non-volatile storage
#include <WebServer.h>     // simple web sever
#include <ESPmDNS.h>       // DNS functionality
#include <Update.h>        // update "over the air" (OTA) functionality
#include "FS.h"
#include "SPIFFS.h"


/////// Program Name & Version

const char* const PROJECTNAME = "Morserino-32";
const char* const COPYRIGHT = "\xc2\xa9 2018-2026";  // © in UTF-8

#define VERSION_MAJOR 10
#define VERSION_MINOR 1
#define VERSION_PATCH 0

#define BETA false
#define COMPILEDATE __DATE__


#define IGNORE_SERIALOUT false

// if IGNORE_SERIALOUT is true, alle DEBUG messages are on serial out, even when Serial Out is active outputting characters from Keyer, Decoder etc


// using the M32 serial protocol
//define M32Protocol version 1.1 updateTimings(), 1.2 add bulk file upload file list and delete
// 1.3 add snapshot/player/customchars/hardware/battery reads + reset/defaults
//     (within 1.3: reset/defaults reboots to apply; "firmware" field now populated;
//      "device" gained the additive "edition" property)
// 1.4 add configs/details (paginated bulk parameter read), capabilities
//     (feature discovery, so a client need not probe), and game/scores
//     (read + clear the game high-score tables; CONFIG_CW_GAME builds only)
// 1.5 add kip (M32KIP remote keying: GET kip, PUT kip/psk, PUT kip/port; advertised in
//     capabilities, CONFIG_M32KIP builds only) and the Remote Rig / Remote Keyer parameters
// 1.6 add the trainer events (capability "trainer-events", every build): {"cw":{"event":"done"}} when a client's
//     cw/play ends or is stopped, {"trainer":{"event":"result"}} per evaluated Echo Trainer word; and PUT cw/practice
//     PUT cw/spacing and PUT cw/display (capability "cw/practice"): a session-only practice mode in the CW Keyer
#define M32P_VERSION "1.6"

/////// protocol version for IP (and LoRa) - for the time being this is B01
/////// the first version of the CW over LoRA protocol; future versions will be B02, B03, B00 (reserved for future use)
#define CW_TRX_PROTO_VERSION B01

//// WiFi Channel used for ESPNOW (might make this configurable later ?), and alternative channel
#define ESPNOW_CH 6
#define ESPNOW_CH_ALT 1

namespace Buttons
{

    // define the buttons for the clickbutton library
    extern ClickButton modeButton;
    extern ClickButton volButton;

    //void setup();
    //void click();
    //void audioLevelAdjust();

}

///// its is crucial to have the right board version - Boards 2 and 2a (prototypes only) set it to 2, Boards 3 set it to 3
///// the Board Version 2 is for HEltec Modules V1 only, Board Version 3 for Heltec V2 only
///// Board version 1 not supported anymore!


///#define BOARDVERSION  4


///////////////////////////////      H A R D W A R E      ///////////////////////////////////////////
//// Here are the definitions for the various hardware-related I/O pins of the ESP32
/////////////////////////////////////////////////////////////////////////////////////////////////////
///// Board versions:
///// 2(a): for Heltec ESP32 LORA Version 1 (Morserino-32 prototypes)
///// 3: for heltec ESP32 LORA Version 2
///// Warning: Board version 1 not supported anymore!!!! (was an early prototype)
/////
///// the following Pins are dependent on the board version
///// 21:  V2: an encoder port, using interrupts      V3: Vext - used internally to switch Vext on and off
///// 39:  V2: ADC input to measure battery voltage   V3: encoder port (interrupt driven) instead of 21
///// 13:  V2: leftPin (external paddle, ext. pullup) V3: used internally to read battery voltage
///// 38:  V2: not in use                             V3: encoder port (interrupt driven) instead of 35
///// 32:  V2: used for LoRa internally               V3: leftPin
///// 33:  V2: used for LoRa internally               V3: rightPin
///// 34: rightPin                                    V3: cannot be used any longer, used for LoRa internally
///// 35: PinDT                                       V3: cannot be used any longer, used for LoRa internally


/////// here are the board dependent pins definitions

//// BOARD 3 & 4 differences
//// batteryPin 13 in 3, 37 in 4
//// these are NOT compile options in this version but will be determined at startup (in setup()), to achieve backwards compatibility


/// where is the encoder?
#ifdef PIN_ROT_CLK
const int PinCLK=PIN_ROT_CLK;          // Used for generating interrupts using CLK signal - needs external pullup resisitor!
#else
const int PinCLK=38;
#endif

#ifdef PIN_ROT_DT
const int PinDT=PIN_ROT_DT;            // Used for reading DT signal  - needs external pullup resisitor!
#else
const int PinDT=39;
#endif

/// encoder switch (BLACK knob)
#ifdef PIN_ROT_BTN
const int modeButtonPin = PIN_ROT_BTN;
#else
const int modeButtonPin = 37;
#endif

/// 2nd switch button - toggles between Speed control and Volume control (RED / FN button)
#ifdef PIN_VOL_BTN
const int volButtonPin = PIN_VOL_BTN;
#else
const int volButtonPin = 0;
#endif


//// with the following we define which pins are used as output for the two pwm channels
//// HF output (with varying duticycle and fixed frequency) and LF output (with varying frequency and fixed dutycycle of 50%)
/// are being added with a 2-transistor AND gate to create a tone frequency with variable frequency and volume

#ifdef PIN_LF
const int LF_Pin = PIN_LF;    // for the lower (= NF) frequency generation
#else
const int LF_Pin = 23;
#endif

#ifdef PIN_HF
const int HF_Pin = PIN_HF;    // for the HF PWM generation
#else
const int HF_Pin = 22;
#endif

/// voltage calibration factor — named flag (L8): override per board with
/// -D VOLT_CALIBRATE in platformio.ini build_flags. Default 12.9; set to 4.33
/// in the heltec_wifi_kit_32_V3 and minipcb_lora envs.
#ifndef VOLT_CALIBRATE
#define VOLT_CALIBRATE 12.9
#endif

/// where are the touch paddles?
#ifdef PIN_TOUCH_LEFT
const int LEFT = PIN_TOUCH_LEFT;
#else
const int LEFT = T2;        // = Pin 2
#endif
#ifdef PIN_TOUCH_RIGHT
const int RIGHT = PIN_TOUCH_RIGHT;
#else
const int RIGHT = T5;       // = Pin 12
#endif

// Tx keyer
#ifdef PIN_KEYER
const int keyerPin = PIN_KEYER; // this keys the transmitter / through a MOSFET Optocoupler - at the same time lights up the LED
#else
const int keyerPin = 25;
#endif


// audio in
#ifdef PIN_AUDIO_IN
const int audioInPin = PIN_AUDIO_IN;      // audio in for Morse decoder //
#else
const int audioInPin = 36;
#endif


// NF Line-out (for iCW etc.)
#ifdef PIN_AUDIO_OUT
const int lineOutPin = PIN_AUDIO_OUT; // for NF line out
#else
const int lineOutPin = 17; // for NF line out
#endif

#ifndef SKIP_LEGACY_PINDEFS // workaround to allow arduino compilation with default values for legacy heltec v2
#ifndef OLED_SDA
#define OLED_SDA 4
#endif

#ifndef OLED_SCL
#define OLED_SCL 15
#endif

#ifndef OLED_RST
#define OLED_RST 16
#endif

#ifndef PIN_VEXT
#define PIN_VEXT 21
#endif
#endif

// SENS_FACTOR is used for auto-calibrating sensitivity of touch paddles (somewhere between 2.0 and 2.5)
#define SENS_FACTOR 2.22

#ifndef BAND
#define BAND    433E6  //you can set band here directly,e.g. 868E6,915E6
#endif

#ifndef LORA_DISABLED // this is used to default to lora for Arduino IDE legacy builds
#define LORA_RADIOLIB
#endif

#ifdef RADIO_SX1262
#define RADIO SX1262
#else
#define RADIO SX1278
#define RADIO_SX1278 1
#endif

// heltec lora v2 pins as defaults

#ifndef LoRa_nss
#define LoRa_nss 18
#endif

#ifndef LoRa_dio0
#define LoRa_dio0 26
#endif

#ifndef LoRa_dio1
#define LoRa_dio1 35
#endif

#ifdef LoRa_dio2
#define LoRa_dio2 34
#endif

#ifndef LoRa_MISO
#define LoRa_MISO 19
#endif

#ifndef LoRa_MOSI
#define LoRa_MOSI 27
#endif

#ifndef LoRa_nrst
#define LoRa_nrst 14
#endif

#ifndef LoRa_SCK
#define LoRa_SCK SCK
#endif

#ifndef LoRa_busy
#define LoRa_busy 13
#endif

/*
  heltec v2:
  lora cs: 18
  lora sck: 5
*/

///////////////////////////////////////// END OF HARDWARE DEFS ////////////////////////////////////////////////////////////////////


// defines for keyer modi
//

#define    IAMBICA      1          // Curtis Mode A
#define    IAMBICB      2          // Curtis Mode B (with enhanced Curtis timing, set as parameter
#define    ULTIMATIC    3          // Ultimatic mode
#define    NONSQUEEZE   4          // Non-squeeze mode of dual-lever paddles - simulate a single-lever paddle
#define    STRAIGHTKEY  5          // use of a straight key (for echo training etc) - not really a "keyer" mode


enum DISPLAY_TYPE               // how we display in trainer mode
  {
      NO_DISPLAY, DISPLAY_BY_CHAR, DISPLAY_BY_WORD
  };

enum random_OPTIONS             // what we generate
  {
      OPT_ALL, OPT_ALPHA, OPT_NUM, OPT_PUNCT, OPT_PRO, OPT_ALNUM, OPT_NUMPUNCT, OPT_PUNCTPRO, OPT_ALNUMPUNCT, OPT_NUMPUNCTPRO, OPT_KOCH, OPT_KOCH_ADAPTIVE
  };
enum PROMPT_TYPE                // how we prompt in echo trainer mode
  {
      NO_PROMPT, CODE_ONLY, DISP_ONLY, CODE_AND_DISP
  };

enum GEN_TYPE                   // the things we can generate in generator mode
  {
      RANDOMS, ABBREVS, WORDS, CALLS, MIXED, PLAYER, KOCH_MIXED, KOCH_LEARN, KOCH_ADAPTIVE, KOCH_PREVIEW,
      PREFIXES,       // call sign prefixes (oe3, kd9) - appended, the menu cases compute the others from menuPtr
      RANDOM_QSO      // Random QSO: listening in on a band (MorseQsoGen) - appended, see PREFIXES
  };


enum DECODER_STATES             // state machine for decoding CW
  {
      LOW_, HIGH_, INTERELEMENT_, INTERCHAR_
  };

enum encoderMode                // define modes for state machine of the various modi the encoder can be in
  {
      speedSettingMode, volumeSettingMode, scrollMode, memSelMode, previewCharMode
  };

enum morserinoMode              // the states the morserino can be in - selected in top level menu
  {
      morseKeyer, loraTrx, wifiTrx, morseTrx, morseGenerator, echoTrainer, morseDecoder,
      morseGame,                  // a Pocket TFT game owns the keyer: local sidetone only,
                                  // never transmits (LoRa/WiFi/ESP-NOW) and never keys the
                                  // external TX. Set on game entry; reset by the next menu mode.
      morseQsoBot,                // QSO-Bot simulator: same safety property as morseGame
                                  // (local sidetone only, never RF, never external TX). Kept
                                  // semantically distinct so future bot-specific gating
                                  // doesn't have to ride on morseGame.
      kipRig,                     // M32KIP Rig unit: reproduces a remote operator's keying on the TX
                                  // output. Local paddles and keyOut() must never key the line in this
                                  // state - the hardware timer ISR owns it. See MorseKipRig.h.
      kipKeyer,                   // M32KIP Keyer unit: the operator's end. Keys nothing locally except
                                  // the sidetone - like the games and the bot it is absent from every
                                  // Key-Ext-Tx case in keyOut(), so the local TX stays silent while the
                                  // edge timings go to the remote Rig. See MorseKipKeyer.h.
      shutDown, measureNF, invalid,
      morseWinKeyer,              // WinKeyer emulation (CONFIG_WINKEYER): KEYS THE TRANSMITTER for a
                                  // logging program, so it is TX-capable on purpose - unlike morseGame /
                                  // morseQsoBot it is included in keyOut()'s external-TX gate. It never
                                  // transmits over LoRa/WiFi. Appended so no existing value moves.
      morseRemoteWinKeyer         // Remote WinKeyer (CONFIG_WINKEYER + CONFIG_M32KIP): the WinKeyer host's CW
                                  // and the paddles go to a remote Rig over M32KIP, like Remote Keyer. Keys
                                  // NOTHING locally but the sidetone: it is in no Key-Ext-Tx case in keyOut()
                                  // (D12d). See devdocs/winkeyer/DESIGN.md §9.1.
  };

// Both WinKeyer modes share the host side (MorseWinKeyer.cpp); only where the keying goes differs.
inline bool isWinKeyerMode(morserinoMode m) { return m == morseWinKeyer || m == morseRemoteWinKeyer; }

// Derived from the feature flags in platformio.ini, not config flags of their own:
// REMOTE_WINKEYER - the Remote WinKeyer mode needs both WinKeyer and M32KIP.
// WK_TARGET_PREF  - the "WinKeyer Tx" preference: which of the two modes a host opening a session at the
//                   top menu starts. Only where that auto-detect exists - native USB, i.e. the M32 Pocket
//                   (DESIGN.md D1a, R1).
#if defined(CONFIG_WINKEYER) && defined(CONFIG_M32KIP)
  #define REMOTE_WINKEYER 1
  #if ARDUINO_USB_CDC_ON_BOOT     // native USB serial (HWCDC)
    #define WK_TARGET_PREF 1
  #endif
#endif

// Base menu count: 46 entries (indices 0..45, classic M32 with LoRa, no Games, no QSO Bot)
// includes the two "Practice Set" leaves (CW Generator + Echo Trainer) and the Koch
// Trainer "Preview Char" leaf, unconditional on both variants
const uint8_t menuN = 46
#ifdef LORA_DISABLED
    - 1    // no LoRa Trx entry
#endif
#ifdef CONFIG_CW_GAME
    + 5    // Games, Morse Invaders, Fight the Pileup, Radio Cave, Morsel
    + 1    // Trailblazer — see MorseTrailblazer.h
    + 1    // Fox Hunt — see MorseFoxHunt.h
    + 1    // Memory Chain — see MorseMemoryChain.h
#endif
#ifdef CONFIG_QSO_BOT
    + 4    // QSO Bot, SOTA/POTA, Standard, Contest
#endif
#ifdef CONFIG_PRACTICE_STATS
    + 1    // Practice Stats — see MorsePracticeStats.h
#endif
#ifdef CONFIG_AUDIO_A11Y
    - 2    // no Upload File / Update Firmw — both are browser-driven WiFi-AP flows
#endif
#ifdef CONFIG_M32KIP
    + 2    // Remote Rig + Remote Keyer — M32KIP, see MorseKipRig.h and MorseKipKeyer.h
#endif
#ifdef CONFIG_WINKEYER
    + 1    // WinKeyer — Transceiver submenu, see MorseWinKeyer.h
#endif
#ifdef REMOTE_WINKEYER
    + 1    // Remote WinKeyer — WinKeyer keying a remote Rig (DESIGN.md §9.1)
#endif
    + 2    // Prefixes in CW Generator and Echo Trainer
    + 4    // Random QSO in CW Generator, and its SOTA/POTA, Standard and Contest
    ;

enum menuNo
  {   _dummy, _keyer, _gen, _genRand, _genAbb, _genWords, _genCalls, _genMixed, _genPlayer,
        _echo, _echoRand, _echoAbb, _echoWords, _echoCalls, _echoMixed, _echoPlayer,
        _koch, _kochSel, _kochLearn, _kochGen, _kochGenRand, _kochGenAbb, _kochGenWords,
        _kochGenMixed, _kochEcho, _kochEchoRand, _kochEchoAbb, _kochEchoWords, _kochEchoMixed, _kochEchoAdaptive,
        _trx,
#ifndef LORA_DISABLED
        _trxLora,
#endif
        _trxWifi, _trxIcw,
#ifdef CONFIG_QSO_BOT
        _qsoBot, _qsoSotaPota, _qsoStandard, _qsoContest,
#endif
        _decode,
#ifdef CONFIG_CW_GAME
        _games, _morseInvaders, _fightPileup, _radioCave, _morsel,
#endif
        _wifi, _wifi_mac, _wifi_config, _wifi_check,
#ifndef CONFIG_AUDIO_A11Y
        // Both entries only start a WiFi access point and then hand the job to a browser
        // on another device: there is nothing on the M32 itself to hear or operate, so the
        // Accessibility Edition leaves them out (firmware updates go over USB instead).
        _wifi_upload, _wifi_update,
#endif
        _wifi_select,
#ifdef CONFIG_PRACTICE_STATS
        _wifi_stats,
#endif
        _goToSleep
#ifdef CONFIG_CW_GAME
        , _trailblazer  // see MorseTrailblazer.h
        , _foxHunt      // see MorseFoxHunt.h
        , _memoryChain  // see MorseMemoryChain.h
#endif
        , _genPractice  // "Practice Set" - CW Generator, session/persistent character picker (appended: see menuNav wiring in MorseMenu.cpp)
        , _echoPractice // "Practice Set" - Echo Trainer, same character source
        , _kochPreview  // "Preview Char" - Koch Trainer, appended for the same reason: menuPtr is
                         // persisted raw (lastExecuted, snapshots, protocol GET menus), so inserting
                         // a new entry mid-enum would shift every later index. See menuNav wiring in
                         // MorseMenu.cpp for where it actually sits in the Koch Trainer submenu.
#ifdef CONFIG_M32KIP
        , _kipRig        // "Remote Rig" - M32KIP Rig unit; appended at the end for the same reason,
                         // and spliced into the Transceiver ring in MorseMenu.cpp.
        , _kipKeyer      // "Remote Keyer" - the operator's end. Enum order is not ring order: the ring
                         // puts the Keyer first, which menuNav expresses, not this list.
#endif
#ifdef CONFIG_WINKEYER
        , _winKeyer     // "WinKeyer" - Transceiver submenu (after iCW/Ext Trx); appended after the
                        // M32KIP entries, which the V10 line had first
#endif
#ifdef REMOTE_WINKEYER
        , _remoteWinKeyer   // "Remote WinKeyer" ("Remote WinK" on the OLED) - between WinKeyer and Remote Keyer
#endif
        , _genPrefixes  // "Prefixes" - CW Generator, after Call Signs; appended last like the entries above
        , _echoPrefixes // "Prefixes" - Echo Trainer, the same
        , _genQso           // "Random QSO" - CW Generator, after Mixed; a submenu like the QSO Bot's:
        , _genQsoSotaPota   //   "SOTA/POTA"
        , _genQsoStandard   //   "Standard"
        , _genQsoContest    //   "Contest"
   };
// menuText[] and menuNav[] are sized by menuN, and a missing initializer there compiles silently
static_assert(_genQsoContest + 1 == menuN, "menuN must count every menuNo entry - update the sum above");

enum loops
  { active_loop, menu_loop, preferences_loop
  };


enum echoStates
  {
      START_ECHO, SEND_WORD, REPEAT_WORD, GET_ANSWER, COMPLETE_ANSWER, EVAL_ANSWER,
      // The two pauses either side of the OK/ERR feedback. They used to be plain delay()s
      // inside echoTrainerEval(); they are deadlines on echoEvalTimer now, so loop() keeps
      // turning and the buttons stay alive between repetitions. Runtime state only, never
      // persisted, and cleanStartSettings() resets it to START_ECHO on every mode start.
      EVAL_FEEDBACK, EVAL_SETTLE
  };

enum KEYERSTATES
  {
      IDLE_STATE, DIT, DAH, KEY_START, KEYED, INTER_ELEMENT
  };


enum prefPos : uint8_t {
  #ifdef CONFIG_SOUND_I2S
        posLineOut,
        posSidetoneShape,
  #endif
                posClicks, posPitch, posExtPddlPolarity, posPolarity,                                         // 0
                posCurtisMode, posCurtisBDahTiming, posCurtisBDotTiming, posACS,                              // 4
                posEchoToneShift, posInterWordSpace, posInterCharSpace, posRandomOption,                      // 8
                posRandomLength, posRandomBoost, posCallLength, posCallContinent, posCallCommon, posAbbrevLength, posWordLength,               // 12
                posGeneratorDisplay, posWordDoubler, posEchoDisplay, posEchoRepeats,  posEchoConf,            // 16
                posKeyExternalTx, posLoraCwTransmit, posGoertzelBandwidth, posSpeedAdapt, posEchoSpeedMax, posEchoThinkTime,  // 21
                posKochSeq, posCarouselStart, posLatency, posRandomFile, posExtAudioOnDecode, posTimeOut,     // 25
                posQuickStart, posOutputCase, posAutoStop, posMaxSequence, posLoraChannel,                    // 31
#ifdef CONFIG_BLUETOOTH_KEYBOARD
				posBluetoothOut, posBluetoothARkey,
#endif
#ifdef CONFIG_USB_HOSTIO
        posUsbOut,                    // what the USB cable sends in CW Keyer (USB_OUT_*)
#endif
#ifdef CONFIG_TFT
        posTheme,
#endif
// Scroll-area "Font Size" preference (Normal/Small): M32 Pocket only, and not
// on the Accessibility Edition - a purely visual density toggle with no
// benefit there, and Willi flagged the OLED small-font asset as unsuited to
// being the *default* reading size (not just narrow special cases).
#ifdef CONFIG_SCROLL_FONT_SIZE
        posScrollFont,
#endif
#ifdef CONFIG_CW_GAME
        posInvaderOrient,
#endif
#ifdef CONFIG_QSO_BOT
        posQsoBotContestType,
        posQsoBotLevel,
#endif
#ifdef CONFIG_M32KIP
        posKipPlayout, posKipMaxKeyer, posKipMaxManual,     // Remote Rig (M32KIP D4)
        posKipFirstExt, posKipHang,                         // Remote Rig break-in compensation (D16)
        posKipGlitch,                                       // Remote Keyer, straight key only
#endif
#ifdef WK_TARGET_PREF
        posWkTarget,                                        // WinKeyer Tx: what a host's Host Open at the top menu starts
#endif
// Decoder Chars (national letters / ITU brackets in decoded text): not in the Accessibility
// Edition - decoded text is read on screen, and every preference costs voice clips there.
#ifndef CONFIG_AUDIO_A11Y
        posDecoderChars,
#endif
  posSerialOut,
                // to be treated differently:
                posKochFilter,                                                                                // 36
                posLoraBand, posLoraQRG, posLoraPower, posSnapRecall, posSnapStore,  posVAdjust, posHwConf,    // 37
                posPlayerCall, posPlayerName, posResetScores,                                                  // Phase E: identity + score reset
                posPracticeChars,                                                                              // session character picker for CW Gen/Echo "Practice Set"
#ifdef CONFIG_M32KIP
                // The remote Rig's own settings, adjusted from the operating position (D17). Special cases, after
                // posSerialOut: their values live on the OTHER device, so they must stay out of the pliste[] /
                // prefName[] loop - they have no NVS key here, and no local value to store.
                posRigDelay, posRigLimitKyr, posRigLimitSK, posRigFirstExt, posRigHang,
                posKipPassPhrase,       // write-only pass phrase entry (a string: no pliste[] entry, no NVS key here)
#endif
#ifdef CONFIG_PRACTICE_STATS
                posPracticeStatsOn,
#endif
};

// Decoder Chars (posDecoderChars) values - stored in NVS, so the order must never change.
enum decoderCharSets : uint8_t {
  DEC_CHARS_STANDARD,           // the tree as it always was: <kn>, ä ö ü ch
  DEC_CHARS_ITU,                // ITU-R M.1677-1: ( ) é, keeps ä ö ü ch
  DEC_CHARS_FR_ES_PT,           // à é è ç ñ
  DEC_CHARS_SV_FI,              // å ä ö
  DEC_CHARS_DA_NO               // å æ ø
};

enum actMessage : int {
  ACT_EXIT, ACT_ON, ACT_SET, ACT_CANCELLED, ACT_RECALLED, ACT_CLEARED
};

#ifdef CONFIG_BLE_SERIAL
// "Bluetooth Use" selector (posBluetoothOut): values 0-4 are the historic
// keyboard modes (order must never change - stored settings depend on it);
// 5 selects the M32 serial protocol over BLE instead of the keyboard.
#define BLT_USE_SERIAL_PROT 5
#endif
#ifdef CONFIG_USB_HOSTIO
// "USB Keying" selector (posUsbOut): one thing at a time over the cable, CW Keyer only.
#define USB_OUT_OFF   0               // nothing (serial port + charging only)
#define USB_OUT_VBAND 1               // USB keyboard: Left Ctrl follows the keyer (the Bluetooth keyboard stays off)
#define USB_OUT_MIDI  2               // "MIDI Paddles", ch 1: note 20 dit paddle, 21 dah paddle (CTR2-MIDI Normal mode) - the computer is the keyer
#define USB_OUT_MIDI_KEYER 3          // "MIDI Keyer", ch 1: notes 0 and 30 follow the M32's keyer - the computer only follows key-down/up
#endif

extern void DEBUG (const String& s);

// we need this for some strange reason: the min definition breaks with WiFi
#define _min(a,b) ((a)<(b)?(a):(b))
#define _max(a,b) ((a)>(b)?(a):(b))

#endif /* #ifndef MORSEDEFS_H_ */