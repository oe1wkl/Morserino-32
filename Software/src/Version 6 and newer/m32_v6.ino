/******************************************************************************************************************************
 *  m32_v5 Software for the Morserino-32 multi-functional Morse code machine, based on the Heltec WiFi LORA (ESP32) module ***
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

 /*****************************************************************************************************************************
 *  code by others used in this sketch, apart from the ESP32 libraries distributed by Heltec
 *  (see: https://heltec-automation-docs.readthedocs.io/en/latest/esp32+arduino/quick_start.html)
 *
 *  ClickButton library -> https://code.google.com/p/clickbutton/ by Ragnar Aronsen
 *
 *
 *  For volume control of NF output: I used a similar principle as  Connor Nishijima, see
 *                                   https://hackaday.io/project/11957-10-bit-component-less-volume-control-for-arduino
 *                                   but actually using two PWM outputs, connected with an AND gate
 *                                   (only for 1st & 2nd generation M32).
 ****************************************************************************************************************************/


#include "morsedefs.h"

#include "wklfonts.h"         // monospaced fonts in size 12 (regular and bold) for smaller text and 15 for larger text (regular and bold), called :
                              // DialogInput_plain_12, DialogInput_bold_12 & DialogInput_plain_15, DialogInput_bold_15
                              // these fonts were created with this tool: http://oledHeltec.display -> squix.ch/#/home
#include "abbrev.h"           // common CW abbreviations
#include "english_words.h"    // common English words
#include "callsign_prefixes.h" // list of callsign prefixes and their continent
#include "MorseQsoGen.h"      // Random QSO: the CW Generator listening in on a band
#include "MorseOutput.h"      // display and sound functions
#include "MorsePreferences.h" // preferences and persistent storage, snapshots
#include "MorseMenu.h"        // main menu
#include "MorseWiFi.h"        // WiFi functions
#ifdef KIP_SPIKE
#include "M32KipSpike.h"     // Phase 0 timing spike, command-line flag only (devdocs/m32kip)
#endif
#ifdef CONFIG_M32KIP
#include "MorseKipKeyer.h"   // Remote Keyer: keyOut() timestamps its edges
#endif
#include "goertzel.h"         // Goertzel filter
#include "MorseDecoder.h"     // Decoder Engine
#include "MorseJSON.h"        // JSON handling for file upload and serial communication
#include "M32ProtocolOut.h"   // m32out tee + protocolActive(): protocol output/gating across transports
#include "MorseVoice.h"       // spoken UI (Accessibility Edition; no-ops elsewhere)
#include "MorseWinKeyer.h"    // WinKeyer emulation (CONFIG_WINKEYER): owns the serial port while active
#ifdef CONFIG_BLE_SERIAL
#include "MorseBleSerial.h"   // M32 protocol over BLE (Nordic UART Service)
#endif
#include <mbedtls/base64.h>     // for base64 decoding (built into ESP32)

// MorseGame.h is needed even on QSO-Bot-only builds: it carries the
// gameMode / gameCharBuffer externs that displayDecodedMorse uses to
// route keyer input into our buffer. The header gates its game-only
// declarations on CONFIG_CW_GAME internally.
#if defined(CONFIG_CW_GAME) || defined(CONFIG_QSO_BOT)
#include "MorseGame.h"
#endif
#ifdef CONFIG_CW_GAME
#include "MorsePileup.h"
#include "MorseRadioCave.h"
#include "MorseMorsel.h"
#include "MorseGridNet.h"
#endif

#ifdef CONFIG_TFT
#include "MorseGameMode.h"
#endif

#ifdef CONFIG_PRACTICE_STATS
#include "MorsePracticeStats.h"
#endif

#ifdef CONFIG_MCP73871
#include "analog.h"
#include "esp_timer.h" 
#endif

#ifdef LORA_RADIOLIB
#include <RadioLib.h>
#ifdef RADIO_SX1262
#pragma message ("Compiling with Radiolib SX1262")
RADIO radio = new Module(LoRa_nss, LoRa_dio1, LoRa_nrst, LoRa_busy); // SX1262
#else
#pragma message ("Compiling with Radiolib SX1278")
RADIO radio = new Module(LoRa_nss, LoRa_dio0, LoRa_nrst, LoRa_dio1); // SX1278
#endif
#endif

volatile bool loraReceived = false;
#if defined(ESP8266) || defined(ESP32)
ICACHE_RAM_ATTR
#endif
void packetReceived() {
  loraReceived = true;
}

#ifdef CONFIG_BLUETOOTH_KEYBOARD
#include "MorseBluetooth.h"
#endif
#ifdef CONFIG_USB_HOSTIO
#include "MorseUsbIO.h"          // USB keyboard (vBand) + USB MIDI over the cable
#endif
using namespace Buttons;



// define the buttons for the clickbutton library, & other classes that we need

/// variables, value defined at setup()
uint8_t batteryPin;
int leftPin, rightPin; /// where are the external paddles?


/// variables for battery measurement
uint16_t volt;              // store measured battery voltage here
double voltage_raw;         // raw measurement

ClickButton Buttons::modeButton(modeButtonPin);              // activeHigh must be set in board version 4
ClickButton Buttons::volButton(volButtonPin);               // external pullup for this one

Decoder keyDecoder(USE_KEY);
Decoder audioDecoder(USE_AUDIO);
M32MorseTable keyerTable;
Koch koch;

// things for reading the encoder

ESP32Encoder rotaryEncoder;


// ==> right, count up
// <== left,  count down



///// the states the morserino can be in - selected in top level menu
morserinoMode morseState = morseKeyer;

//// things neede for m32protocol
loops m32state;
boolean goToMenu = false;                               // flag used by m32protocol to stop active state or preferences menu
boolean executeMenu = false;
boolean executeNow = false;
boolean playCW = false;
boolean repeatPlayCW = false;
String playCWBuffer;
uint8_t playCWIndex = 0;
uint8_t playCWMaxIndex = 0;
boolean playCWDoneOwed = false;     // protocol 1.6: a client's cw/play, /repeat or /recall is running and is owed
                                    // exactly one {"cw":{"event":"done"}} - see cwPlayDone()
volatile int8_t remoteFilePartSelect = -1;   // -1 = no remote selection pending



boolean quickStart;                                     // should we execute menu item immediately?

#ifdef CONFIG_TFT
// Reboot-magic flag — written by MorseGameMode (or any code that needs a
// fresh heap and can't recover from fragmentation in software) before
// ESP.restart(). Tells setup() this is a memory-clearing reboot, which
// should skip the splash and resume directly into whichever menu item
// the user was trying to execute when allocation failed.
//
// `rebootMenuPtr` carries that target through the reset. We use this
// instead of the user's normal `quickStart` preference so the resume is
// silent (no "QUICK START" splash) and we never accidentally land back
// in WiFi Trx after a memory reboot.
//
// Only used on TFT/sprite-using boards (CONFIG_TFT): the OLED
// boards don't allocate large sprites and never hit the OOM that motivates
// this whole machinery.
//
// RTC_NOINIT_ATTR (NOT RTC_DATA_ATTR): the latter is treated like .data
// and gets zero-initialised by the C runtime on every boot, defeating
// the whole point. RTC_NOINIT_ATTR retains its value across software
// reset, which is exactly what we want. On cold-boot the RAM contents
// are random; the magic-value comparison filters that out.
#define REBOOT_MAGIC_MEMORY  0xC0FFEE42u
RTC_NOINIT_ATTR uint32_t rebootMagic;
RTC_NOINIT_ATTR uint8_t  rebootMenuPtr;
bool memoryReboot = false;                              // set in setup() if we just rebooted to clear memory
uint8_t memoryClearedFor = 0;                           // the menu item that reboot was for (see MorseGameMode.cpp)
#endif



// define modes for state machine of the various modi the encoder can be in
encoderMode encoderState = speedSettingMode;    // we start with adjusting the speed


///////////////////////////////////
//// Other Global VARIABLES ////////////
/////////////////////////////////

// a few things for the serial m32protocol
boolean m32protocol = false;
uint8_t practiceWordGap = 0;        // protocol 1.6, PUT cw/practice/<dits>: a practice program is running in the CW Keyer -
                                    // keyed characters only in the echo, a word space after this many dits, the key line stays
                                    // off. Session only, never stored; 0 = off. See practiceMode()
uint8_t practiceCharSpace = 0, practiceWordSpace = 0;   // PUT cw/spacing/<char>/<word>: the spaces of what is sounded during practice,
                                    // in dits, instead of Interchar Spc and InterWord Spc. Never stored; 0 = as the preferences say
boolean practiceHidePlayed = false; // PUT cw/display/off: what is sounded during practice does not appear on the screen. Never stored
boolean practiceMode();
boolean keyerPlayback();
void endPractice();
#ifdef CONFIG_BLE_SERIAL
volatile bool bleProtocol = false;                      // per-transport handshake state for BLE Serial (see M32ProtocolOut.h);
                                                        // cleared by onDisconnect (BT task) and synchronously by MorseBleSerial::stop()
String bleInputString;                                  // BLE line assembly, mirrors inputString (reserve(400) in setup())
bool bleDiscardLine = false;                            // discard the tail of an overlong line up to the next \n
#endif
String inputString = "";      // a String to hold incoming data         // for serial input
boolean stringComplete = false;  // whether the string is complete
String vsn, brd;              // strings to hold firmware version and board version

// things for memory keyer
int8_t ptr = 0;               // used for selecting a CW memory
uint8_t memList[9];       // list of non-empty memory numbers
int8_t maxMemCount = 0;


unsigned int interCharacterSpace, interWordSpace;   // need to be properly initialised!
unsigned int halfICS;                               // used for word doubling: half of extra ICS
unsigned int effWpm;                                // calculated effective speed in WpM
touch_value_t lUntouched = 0;                        // sensor values (in untouched state) will be stored here
touch_value_t rUntouched = 0;

boolean alternatePitch = false;                     // to change pitch in CW generator / file player
int8_t qsoPitchStep = 0;                            // Random QSO: the station keying the current word, in Pitch steps (fetchQsoWord())

enum AutoStopModes
  {
      nextword, halt, repeatword
  };

AutoStopModes autoStop = halt;

GEN_TYPE generatorMode = RANDOMS;          // trainer: what symbol (groups) are we going to send?            0 -  5

////////////////// Variable for file handling
File file;

/// variable for selecting a hardware configuration menu option
#ifndef CONFIG_MCP73871
int8_t hwConf = 1;                            // 0 = cancel hw config, 1 = battery measurement calibration, 2 = flip screen, 3 = lora config
#else
int8_t hwConf = 2;                            // 0 = cancel hw config,
#endif
boolean kochActive = false;                   // set to true when in Koch trainer mode

//  keyerControl bit definitions

#define     DIT_L      0x01     // Dit latch
#define     DAH_L      0x02     // Dah latch
#define     DIT_LAST   0x04     // Dit was last processed element

//  Global Keyer Variables
//
unsigned char keyerControl = 0; // this holds the latches for the paddles and the DIT_LAST latch, see above

//enum KEYERSTATES {IDLE_STATE, DIT, DAH, KEY_START, KEYED, INTER_ELEMENT };

boolean DIT_FIRST = false; // first latched was dit?          (used by Non-Squeeze mode)
boolean DIT_LAST_CLOSED = false; // was the most recent paddle *closure* the dit paddle?
                                 // Ultimatic tracks this live, on every rising edge - not to be
                                 // confused with the DIT_LAST latch bit, which says which
                                 // *element* was sent last. See doPaddleIambic().
boolean ultDitMemory = false, ultDahMemory = false;
                                 // Ultimatic memories. Armed by a paddle *closure* and consumed
                                 // when an element starts, so a closure guarantees its element
                                 // even if the paddle is long released by the time the next
                                 // element is chosen (QST 5/1955 points 1 and 7). The DIT_L/DAH_L
                                 // latches cannot do this job: they are sampled, and only inside
                                 // the Curtis-B / Latency windows.
unsigned int ditLength ;        // dit length in milliseconds - 100ms = 60bpm = 12 wpm
unsigned int dahLength ;        // dahs are 3 dits long
KEYERSTATES keyerState;
unsigned long charCounter = 25; // we use this to count characters after changing speed - after n characters we decide to write the config into NVS
uint8_t sensor;                 // what we read from checking the touch sensors
boolean leftKey, rightKey;


unsigned long interWordTimer = 0;      // timer to detect interword spaces
unsigned long acsTimer = 0;            // timer to use for automatic character spacing (ACS)

// Variables used for file upload via webserial
File uploadFile;                        // file handle for chunked upload
bool uploadActive = false;              // true while a chunked upload is in progress
uint32_t uploadBytesWritten = 0;        // total bytes written in current upload

// One byte per character - pool[] below is indexed by the byte position. National letters travel
// as their Latin-1 value (\xE4 = ä ...), like the prosigns travel as one uppercase letter: the
// whole generator pipeline (Koch/custom/practice sets, echo comparison, generateCWword) is byte-
// based. utf8ToCodes()/encodeProSigns() turn UTF-8 into these codes, codesToUtf8()/
// cleanUpProSigns() turn them back for anything shown or sent on. (Until 2026-10 ä ö ü sat here as
// UTF-8, two bytes each, so their positions no longer matched pool[] - harmless only because
// nothing ever generated them.)
const char CWchars[] = "abcdefghijklmnopqrstuvwxyz0123456789.,:-/=?@+SANKEB" "\xE4\xF6\xFC" "H" "()"
                       "\xE9\xE8\xE0\xE7\xF1\xE5\xE6\xF8";
//                      0....5....1....5....2....5....3....5....4....5....5   ä51 ö52 ü53 H54 (55 )56
//                                                                             é57 è58 à59 ç60 ñ61 å62 æ63 ø64
// we use substrings as char pool for trainer mode
// SANKEB will be replaced by <as>, <ka>, <kn>, <sk>, <ve> and <bk>, H = ch
// a = CWchars.substring(0,26); 9 = CWchars.substring(26,36); ? = CWchars.substring(36,45); <> = CWchars.substring(44,51);
// a9 = CWchars.substring(0,36); 9? = CWchars.substring(26,45); ?<> = CWchars.substring(36,51);
// a9? = CWchars.substring(0,45); 9?<> = CWchars.substring(26,51);
// a9?<> = CWchars;


///// variables for generating CW
int CWwordPos = 0;    // read position within CWword (replaces remove(0,1))
String CWword = "";
String clearText = "";

 
int repeats = 0;

int rxDitLength = 0;                    // set new value for length of dits and dahs and other timings
int rxDahLength = 0;
int rxInterCharacterSpace = 0;
int rxInterWordSpace = 0;


boolean genIsActive= false;                       // flag for trainer mode
boolean startFirst = true;                        // to indicate that we are starting a new sequence in the trainer modi
boolean firstTime = true;                         /// for word doubler mode

/// set by fetchNewWord() while clearText holds the fixed "vvv<ka>" pass-opener or
/// the "+" pass-closer, read by dispGeneratedChar()/generateCW() for as long as
/// clearText still holds characters from that word (unlike newWordForDisplay below,
/// this is not a one-shot flag: it must stay true across all of that word's
/// characters, not just the first)
boolean frameWordForDisplay = false;

uint8_t wordCounter = 0;                          // for maxSequence
uint16_t errCounter = 0;                          // counting errors in echo trainer mode
boolean stopFlag = false;                         // for maxSequence
boolean echoStop = false;                         // for maxSequence

// Deadline for the end-of-pass summary ("N errs (M wds)") that maxSequence puts on the
// status line, or STOP_SUMMARY_IDLE when it is not showing. It used to be held there by a
// plain delay(5000) - see checkStopFlag().
#define STOP_SUMMARY_MS   5000
#define STOP_SUMMARY_IDLE 0
unsigned long stopSummaryUntil = STOP_SUMMARY_IDLE;
String lastWord = "";                             // for maxSequence

unsigned long genTimer;                           // timer used for generating morse code in trainer mode
// keyOut() blocks this long on BOTH edges (tone on + wait, then the key line; wait + tone off, then the key line), so
// the key line moves this much after the call. For generated CW the delays cancel over a mark (start the timer, then
// key down; on expiry key up), and a space must leave them out: the next key-down asserts the line that much later.
// The generator used to subtract it from the MARK instead - every mark 6 ms short and every space 6 ms long on the
// key line (a 48 ms dit sent as 42 ms, dah/dit 3.21; cw-timing-audit FINDINGS, TODO B5). The paddle keyer always
// did this right (corrTime in doPaddleIambic()). Only the sidetone path blocks; LoRa/WiFi Trx use rx... timings.
extern const int KEYOUT_EDGE_MS;           // external linkage: the WinKeyer sender (MorseWinKeyer.cpp) uses it too
const int KEYOUT_EDGE_MS = 6;

enum MORSE_TYPE {KEY_DOWN, KEY_UP };              //   State Machine Defines
unsigned char generatorState;

const char* const continueMsg4Json = "Continue with paddle";
#ifndef CONFIG_TFT
const char* const continueMsg4Disp = "Continue w/ Paddle";
#else
const char* const continueMsg4Disp = "Continue with paddle ";
#endif
// NOTE for the #else case: the original was continueMsg4Json + " " which
// is a runtime String concatenation. Since these are constants, we just hardcode it

#define PAUSE_PROMPT_QUIET_MS 10000        // how long the operator has to be quiet before the reminder
#define PAUSE_PROMPT_IDLE     4294967000UL  // "not counting down" (matches interWordTimer's sentinel style)

// millis() deadline for re-showing the pause prompt after the operator has stopped touching
// the encoder/buttons for a while. Once paused (!genIsActive), the status line only ever shows
// continueMsg4Disp right at the moment of pausing - the first speed/volume change afterwards
// intentionally clears it (see statusLineHasFullLineMessage()), and nothing else says the mode
// is still paused. PAUSE_PROMPT_IDLE means "not currently counting down": showPausePrompt()
// arms it when we have just paused and disarms it when the reminder itself fired, so there is
// one reminder per quiet spell rather than a repeat every ten seconds. The same activity sites
// that call MorseOutput::resetTOT() push it back out again while still paused.
unsigned long pausePromptDeadline = PAUSE_PROMPT_IDLE;

// for each character:
// byte length// byte morse encoding as binary value, beginning with most significant bit

byte poolPair[2];           // storage in RAM for one morse code character

extern const byte pool[][2];  // external linkage: MorseWinKeyer.cpp sends from this table too
const byte pool[][2]  = {
// letters
               {B01000000, 2},  // a    0
               {B10000000, 4},  // b
               {B10100000, 4},  // c
               {B10000000, 3},  // d
               {B00000000, 1},  // e
               {B00100000, 4},  // f
               {B11000000, 3},  // g
               {B00000000, 4},  // h
               {B00000000, 2},  // i
               {B01110000, 4},  // j
               {B10100000, 3},  // k
               {B01000000, 4},  // l
               {B11000000, 2},  // m
               {B10000000, 2},  // n
               {B11100000, 3},  // o
               {B01100000, 4},  // p
               {B11010000, 4},  // q
               {B01000000, 3},  // r
               {B00000000, 3},  // s
               {B10000000, 1},  // t
               {B00100000, 3},  // u
               {B00010000, 4},  // v
               {B01100000, 3},  // w
               {B10010000, 4},  // x
               {B10110000, 4},  // y
               {B11000000, 4},  // z  25
// numbers
               {B11111000, 5},  // 0  26
               {B01111000, 5},  // 1
               {B00111000, 5},  // 2
               {B00011000, 5},  // 3
               {B00001000, 5},  // 4
               {B00000000, 5},  // 5
               {B10000000, 5},  // 6
               {B11000000, 5},  // 7
               {B11100000, 5},  // 8
               {B11110000, 5},  // 9  35
// interpunct   . , : - / = ? @ +    010101 110011 111000 100001 10010 10001 001100 011010 01010
               {B01010100, 6},  // .  36
               {B11001100, 6},  // ,  37
               {B11100000, 6},  // :  38
               {B10000100, 6},  // -  39
               {B10010000, 5},  // /  40
               {B10001000, 5},  // =  41
               {B00110000, 6},  // ?  42
               {B01101000, 6},  // @  43
               {B01010000, 5},  // +  44    (at the same time <ar> !)
// Pro signs  <>  <as> <ka> <kn> <sk>
               {B01000000, 5},  // <as> 45    S
               {B10101000, 5},  // <ka> 46    A
               {B10110000, 5},  // <kn> 47    N
               {B00010100, 6},  // <sk> 48    K
               {B00010000, 5},  // <ve> 49    E
               {B10001010, 7},  // <bk> 50    B
// German characters
               {B01010000, 4},  // ä    51
               {B11100000, 4},  // ö    52
               {B00110000, 4},  // ü    53
               {B11110000, 4},  // ch   54    H
// Decoder Chars letters and the ITU brackets (user-defined training: file player, Custom Chars, Practice Set)
               {B10110000, 5},  // (    55    same code as <kn>
               {B10110100, 6},  // )    56
               {B00100000, 5},  // é    57
               {B01001000, 5},  // è    58
               {B01101000, 5},  // à    59
               {B10100000, 5},  // ç    60
               {B11011000, 5},  // ñ    61
               {B01101000, 5},  // å    62    same code as à
               {B01010000, 4},  // æ    63    same code as ä
               {B11100000, 4}   // ø    64    same code as ö
            };
static_assert(sizeof(pool) / sizeof(pool[0]) == sizeof(CWchars) - 1, "CWchars[] and pool[] out of step");

////////////////////////////////////////////////////////////////////
///// Variables for Echo Trainer Mode
/////

String echoResponse = "";
//enum echoStates { START_ECHO, SEND_WORD, REPEAT_WORD, GET_ANSWER, COMPLETE_ANSWER, EVAL_ANSWER };
echoStates echoTrainerState = START_ECHO;
unsigned long echoEvalTimer = 0;      // deadline for the EVAL_FEEDBACK / EVAL_SETTLE pauses
boolean echoEvalCorrect = false;      // verdict, taken once on entry and held across them
String echoTrainerPrompt, echoTrainerWord;
uint8_t echoPromptSpeed = 0;     // stores the prompt WPM while response is speed-limited
// protocol 1.6 trainer/result timing, device millis(): end of the prompt's last element, first paddle closure of
// the answer, end of the answer's last character (as the keyer registers it - one element space after its last
// element). Plain stores; the two in doPaddleIambic() add nothing to the keying path but a millis() read.
unsigned long echoPromptEndAt = 0, echoFirstKeyAt = 0, echoLastCharAt = 0;


////// variables for CW decoder

boolean lastWasKey = true;        // we want to know which decoder was last active, to get the decoded wpm from there; true if it was from the straight key
boolean speedChanged = false;

/////////////////// Variables for LoRa: Buffer management etc

char cwTxBuffer[80];

uint8_t cwRxBuffer[1024];
uint16_t byteBuFree = sizeof(cwRxBuffer);
uint8_t nextBuWrite = 0;
uint8_t nextBuRead = 0;

uint8_t cwTxSerial;                                     /// a 6 bit serial number, start with some random value, will be incremented witch each sent LoRa/WiFi packet
                                                        /// the first two bits in the byte will be the protocol id (CW_TRX_PROTO_VERSION)


///////////// Variable for WiFiTrx

IPAddress peerIP;

#ifdef CONFIG_TLV320AIC3100_INT
volatile bool codec_event = false;
void IRAM_ATTR codec_isr() {
  // The interrupt is attached RISING, so the fact that we are here IS the event -- there is
  // nothing to confirm by re-reading the pin. This used to assign digitalRead(), which could
  // CLEAR a pending event that loop() had not consumed yet: INT1 is a single ~2 ms pulse
  // (page 0 / reg 48 D0 resets to 0), so a second pulse from a bouncing plug would re-enter
  // the ISR and, reading the pin after that pulse had ended, overwrite the first event with
  // false. The plug then sat in the jack undetected until it was pulled and reinserted.
  // That matched the field reports exactly: detection at boot always worked (soundSetup()
  // polls soundEventHandler() directly, no interrupt involved), insertion while running was
  // unreliable, and whether it worked depended on the headphones -- i.e. on how the plug
  // bounced. Only the consumer in loop() may clear this flag.
  codec_event = true;
}
#endif

/*
#ifdef CONFIG_MCP73871
#define LOCKOUT_TIME_US 500 // time in microseconds to ignore changes of powerpath status after an interrupt
static int64_t last_interrupt_time = 0;
volatile bool powerpath_event = true; // read powerpath state once during startup


void IRAM_ATTR powerpath_isr() {
  int64_t now = esp_timer_get_time();
  if (now - last_interrupt_time > LOCKOUT_TIME_US) {
    last_interrupt_time = now;
    powerpath_event = true;
  }
}
#endif
*/
uint8_t scrollTop;



int checkEncoder()
{
    static long int oldPosition = 0;
    long newPosition = rotaryEncoder.getCount() / 2 ;
    long diff;


    if (newPosition == oldPosition)
        return 0;
    else {
        //  Serial.println ("newPos: " + String(newPosition));
        diff = newPosition - oldPosition;
        oldPosition = newPosition;
        delay (10); // debounce delay, seems to be necessary for the encoder to work properly
        if (diff > 0)
            return 1;
        else
            return -1;
    }
}

//////////////////////// Function for generating DEBUG and ERROR messages on USB, ONLY IF USB is not used for outputting characters
//////////////////////// Argument to DEBUG has to be a String object

void DEBUG (const String& s) {
#ifdef CONFIG_WINKEYER
  if (MorseWinKeyer::ownsSerial())          // a WinKeyer host would read every stray byte as status/echo
    return;
#endif
  if (!MorsePreferences::pliste[posSerialOut].value || IGNORE_SERIALOUT)
    Serial.println(s);
}

////////////////////////   S E T U P /////////////////////////////

void setup()
{
#ifdef CONFIG_TFT
   // Detect a memory-clearing reboot (set by MorseGameMode when sprite
   // allocation fails due to heap fragmentation). One-shot — clear
   // immediately so any subsequent crash-and-restart behaves as a fresh
   // boot. The saved menu pointer, if valid, will be used later in setup
   // to auto-resume into the game the user was trying to start.
   memoryReboot = (rebootMagic == REBOOT_MAGIC_MEMORY);
   uint8_t resumeMenuPtr = memoryReboot ? rebootMenuPtr : 0;
   memoryClearedFor = resumeMenuPtr;
#ifdef CONFIG_USB_HOSTIO
   // Leaving CW Keyer with USB Keying active restarts to get the serial port back (MorseUsbIO::menuEntered()).
   // The same silent boot, but it ends at the menu: Quick Start would go straight back into CW Keyer.
   const bool usbBackReboot = (rebootMagic == USB_BACK_REBOOT_MAGIC);
   memoryReboot = memoryReboot || usbBackReboot;
#endif
   rebootMagic   = 0;
   rebootMenuPtr = 0;
#endif

   //// the order of the following steps is important:
   //// 1. determine board version
   //// 2. configure batteryPin and modeButtonPin (clickbutton), depending on board version
   //// 3. read preferences from NVS
   //// 4. enable Vext (a must for board v3)
   //// 5. measure battery voltage (cannot do this later...)
   //// 6. initialoze display, configure interrupts for encoder
   //// 7. check for press of key/paddle at start, to initiate hw config
   //// 8. do the remaining initialisations

#if ARDUINO_USB_CDC_ON_BOOT
#if ARDUINO_USB_MODE
  // The Pocket's native USB (HWCDC, core 2.0.17) stopped about one protocol reply in 50-150 halfway - the
  // first part sent, the rest only when the host sent its next command (seen with 263-313-byte replies;
  // 9.0.1 too). Its default 256-byte TX ring is smaller than such a reply; with 1 KB the rate fell to about
  // 1 in 900 (2026-10-05; 4 KB was no better). The remaining cases were the missing zero-length packet after
  // a full 64-byte packet, now sent by M32Tee::flushReply() (2026-10-30, devdocs/TODO.md D8).
  Serial.setTxBufferSize(1024);
#endif
  // And its 256-byte RX queue drops bytes when full (the ISR gives up on the rest of a 64-byte packet) - a
  // command longer than ~256 bytes, sent in one go, lost pieces before loop() got to read it, newline
  // included, so lines merged. 2 KB holds any line up to twice USB_LINE_MAX: executed or refused whole.
  Serial.setRxBufferSize(2048);
#endif
#ifdef CONFIG_USB_HOSTIO
  MorseUsbIO::begin();           // takes the USB port back from the OTG controller, registers keyboard + MIDI
#endif
  Serial.begin(115200);
  armForeignUsbRxDetect();       // a 1200-baud logger knocking at the classic's main menu (FN = GPIO0)
  delay(30); // give me time to bring up serial monitor
  // reserve 400 bytes for the serial inputString variable defined above:
  inputString.reserve(400);

#ifdef ORIGINAL_M32
  MorsePreferences::determineBoardVersion();
  // now set pins according to board version
  if (MorsePreferences::boardVersion == 3) {
    batteryPin = 13;
    leftPin = 33;
    rightPin = 32;
  } else {        // must be board version 4
    batteryPin = 37;
#ifndef INTERNAL_PULLUP
    Buttons::modeButton.activeHigh = HIGH;      // in contrast to board v.3, in v4. the active state is HIGH not LOW
#endif
    leftPin = 32;
    rightPin = 33;
  }
#endif

#ifdef PIN_PADDLE_LEFT
  leftPin = PIN_PADDLE_LEFT;
#endif
#ifdef PIN_PADDLE_RIGHT
  rightPin = PIN_PADDLE_RIGHT;
#endif

#ifdef PIN_BATTERY
  batteryPin = PIN_BATTERY;
#endif

#ifndef VEXT_ON_VALUE
#define VEXT_ON_VALUE LOW
#endif

#ifndef VEXT_SETTLE_MS
#define VEXT_SETTLE_MS 100     // ms; let the Vext (TFT panel supply) rail settle before the ST7789 reset/init (defensive; Phase G/M4)
#endif

// Phase G/M4 boot-flicker fix: keep the TFT backlight OFF from panel init until
// the first themed clear, so the boot-time MorseGameMode::warmup() sprite push —
// which can briefly show its uninitialised buffer (internal RAM; this board has no
// PSRAM) as "garbage" on the left, different on every cold boot — is never lit. The
// clear overwrites that push while the panel is still dark. Set to 0 to revert.
#ifndef BL_GATE_AT_BOOT
#define BL_GATE_AT_BOOT 1
#endif

// Backlight PWM as DisplayWrapper configures it (identical in its ST7789.h and
// ILI9341.h) and as LovyanGFX's Light_PWM fixes the resolution (PWM_BITS). Only
// used to claim the channel before the brightness pre-seed below - Light_PWM::init()
// configures it again for itself a moment later.
#define BL_LEDC_CHANNEL 7
#define BL_LEDC_FREQ    44100
#define BL_LEDC_BITS    9

#ifdef PIN_VEXT
pinMode(PIN_VEXT, OUTPUT);
#endif
  // measure battery voltage, then set pinMode (important for board 4, as the same pin is used for battery measurement
  MorsePreferences::readVoltagePref() ;
  volt = batteryVoltage();

  // set up the encoder - we need external pull-ups as the pins used do not have built-in pull-ups!
  pinMode(PinCLK,INPUT_PULLUP);
  pinMode(PinDT,INPUT_PULLUP);
  pinMode(keyerPin, OUTPUT);        // we can use the built-in LED to show when the transmitter is being keyed
#ifdef INTERNAL_PULLUP
  pinMode(leftPin, INPUT_PULLUP);          // external keyer left paddle
  pinMode(rightPin, INPUT_PULLUP);         // external keyer right paddle
#else
  pinMode(leftPin, INPUT);
  pinMode(rightPin, INPUT);
#endif

  analogSetAttenuation(ADC_0db);


#ifdef INTERNAL_PULLUP
pinMode(modeButtonPin, INPUT_PULLUP);
#else
pinMode(modeButtonPin, INPUT);
#endif


#ifdef PIN_VEXT
// pinMode(PIN_VEXT, OUTPUT); // done earlier
digitalWrite(PIN_VEXT, VEXT_ON_VALUE);
delay(VEXT_SETTLE_MS);   // let the panel supply rail settle before the ST7789 reset/init (defensive; Phase G/M4)
#endif
//DEBUG("Init display");
  // init display
  MorsePreferences::readScreenPref();       // also reads cn3Mechanical (CONFIG_CN3_PADDLE)
  // Note (CONFIG_CN3_PADDLE): the CN3 pins IO4/IO5 are claimed as INPUT_PULLUP digital
  // inputs for mechanical mode in initSensors() below, NOT here — because checkKey()
  // (called just after, for Hardware-Config entry) always probes them via touchRead()
  // regardless of mode, which reconfigures them as touch pads. initSensors() runs after
  // that probe, so it is the authoritative place to set the pin mode for the session.
  // (A grounded mechanical contact reads as a very strong touch, so the touch probe keeps
  // the Hardware Config menu reachable whatever paddle type is physically plugged in.)
#if defined(CONFIG_TFT) && BL_GATE_AT_BOOT
  // Pre-seed brightness to 0 BEFORE display.init(): LovyanGFX's init_impl() ends
  // with setBrightness(_brightness) (default 127), which would otherwise light
  // the panel during init. We need it to stay dark not just through init but
  // through the warmup() push below, until the first themed clear — so pre-seed
  // 0 here and light the panel only after that clear. (Phase G/M4)
  //
  // Claim the backlight LEDC channel first. setBrightness() sets _brightness (the
  // part we are after) and then writes the duty through to the hardware, because
  // the panel is already attached from the LGFX constructor. That write used to
  // land before Light_PWM::init() had run ledcSetup(), so it failed and printed
  // "LEDC is not initialized" twice on every boot. Setting the channel up here
  // makes it succeed and drive the backlight to duty 0 - the state we want anyway.
  ledcSetup(BL_LEDC_CHANNEL, BL_LEDC_FREQ, BL_LEDC_BITS);
  ledcAttachPin(TFT_BL, BL_LEDC_CHANNEL);
  MorseOutput::setBrightness(0);
#endif
  MorseOutput::initDisplay();
#ifdef CONFIG_TFT
  MorseOutput::setTheme(MorsePreferences::pliste[posTheme].value);  // set the theme
#endif

#ifdef CONFIG_TFT
  // Force LovyanGFX's first-time SPI/DMA allocation to happen at boot
  // rather than inside the first game session (where it would land
  // adjacent to the game sprite and prevent the sprite-region from
  // merging back when the sprite is freed).
  //
  // NOTE (Phase G/M4): MorseGameMode::warmup() pushes a full-screen sprite whose
  // freshly-allocated buffer (internal RAM — there is no PSRAM) can momentarily
  // contain uninitialised data — the "different garbage every cold boot" on the
  // left of the screen. With the boot backlight gate it runs here while the panel
  // is still DARK, and the themed clear below overwrites that push before lit.
  MorseGameMode::warmup();

#ifdef CONFIG_CW_GAME
  // Pre-grow each game module's static Arduino String buffers so their
  // first use during gameplay doesn't allocate small persistent buffers
  // next to the game sprite.
  MorseRadioCave::warmup();
  MorseMorsel::warmup();
#endif
#endif

#if defined(CONFIG_TFT) && BL_GATE_AT_BOOT
  // Backlight has been held off since Vext. Paint the themed background FIRST
  // (overwriting the warmup push above), THEN light the panel — so the first lit
  // frame shows the clean background, never the warmup's garbage. (Phase G/M4)
  MorseOutput::clearDisplay();
  MorseOutput::setBrightness(MorsePreferences::oledBrightness);
#else
  MorseOutput::setBrightness(MorsePreferences::oledBrightness);
  MorseOutput::clearDisplay();
#endif
  scrollTop = MorseOutput::getScrollTop();

  // Cycle WiFi+ESP-NOW once at boot so ESP-IDF's lazy persistent
  // allocations (~16 KB of netif / event loop / task structures) happen
  // here, before any user-initiated WiFi Trx session. Without this the
  // 16 KB lands at runtime in fragments of free heap that later block
  // game-sprite allocation when the user goes WiFi Trx → game.
  MorseMenu::wifiWarmup();
#ifdef CONFIG_TLV320AIC3100_RST
  pinMode(CONFIG_TLV320AIC3100_RST, OUTPUT);
  digitalWrite(CONFIG_TLV320AIC3100_RST, LOW);
  delay(50);
  digitalWrite(CONFIG_TLV320AIC3100_RST, HIGH);
  delay(50);
#endif
//DEBUG("Init sound");
  MorseOutput::soundSetup();

#ifdef CONFIG_TLV320AIC3100_INT
  pinMode(CONFIG_TLV320AIC3100_INT, INPUT);
  attachInterrupt(CONFIG_TLV320AIC3100_INT, codec_isr, RISING);
#endif

#ifdef CONFIG_MCP73871
  pinMode(CONFIG_MCP_PG_PIN, INPUT_PULLUP);
  pinMode(CONFIG_MCP_STAT1_PIN, INPUT_PULLUP);
  pinMode(CONFIG_MCP_STAT2_PIN, INPUT_PULLUP);
  //attachInterrupt(CONFIG_MCP_PG_PIN, powerpath_isr, CHANGE);
  //attachInterrupt(CONFIG_MCP_STAT1_PIN, powerpath_isr, CHANGE);
  //attachInterrupt(CONFIG_MCP_STAT2_PIN, powerpath_isr, CHANGE);
#endif

  rotaryEncoder.attachHalfQuad ( PinDT, PinCLK );
  rotaryEncoder.setCount ( 0 );


/// set up for encoder button
//  pinMode(modeButtonPin, INPUT);
  pinMode(volButtonPin, INPUT_PULLUP);               // external pullup for all GPIOS > 32 with ESP32-LORA
#ifdef INTERNAL_PULLUP
  pinMode(modeButtonPin, INPUT_PULLUP);
#else
  pinMode(modeButtonPin, INPUT);
#endif
                                                     // wake up also works without external pullup! Interesting!

  // Setup button timers (all in milliseconds / ms)
  // (These are default if not set, but changeable for convenience)

  Buttons::modeButton.debounceTime   = 11;   // Debounce timer in ms
  Buttons::modeButton.multiclickTime = 220;  // Time limit for multi clicks
  Buttons::modeButton.longClickTime  = 350; // time until "held-down clicks" register

  Buttons::volButton.debounceTime   = 11;   // Debounce timer in ms
  Buttons::volButton.multiclickTime = 220;  // Time limit for multi clicks
  Buttons::volButton.longClickTime  = 350; // time until "held-down clicks" register
#ifndef CONFIG_TFT
  MorseOutput::printOnStatusLine( true, 0, "Init...pse wait...");   /// gives us something to watch while SPIFFS is created at very first start
#endif
  
  /// check if a key has been pressed on startup - if yes, we have to perform Hardware Configuration

  if (SPIFFS.begin(false))  {                     // while the SPIFFS has not been initialized (i.e. 1st programming), we are not going to check the key press
#ifdef CONFIG_USB_HOSTIO
      if (!usbBackReboot && key_was_pressed_at_start()) {
#else
      if (key_was_pressed_at_start()) {
#endif
         MorsePreferences::displayKeyerPreferencesMenu(posHwConf);
         MorsePreferences::adjustKeyerPreference(posHwConf);

         switch (hwConf) {
            case 1:
                    MorsePreferences::calibrateVoltageMeasurement();
                    break;
            case 2: MorsePreferences::flipScreen();
                    ESP.restart();
                    break;
            case 3: MorsePreferences::resetDefaults();
                    ESP.restart();
                    break;
#ifndef LORA_DISABLED
            case 4: MorsePreferences::loraSystemSetup();
                    break;
#endif
#ifdef CONFIG_CN3_PADDLE
            case HWCONF_CN3_SLOT:
                    MorsePreferences::cn3PaddleConfig();   // may reboot if the mode changed
                    break;
#endif
            default: break;
         }
      }
  } 

#ifndef CONFIG_I2S_DATA_IN_PIN
  analogSetAttenuation(ADC_0db);
  adcAttachPin(audioInPin);
#endif

  // Factory reset: the serial command "PUT device/reset/defaults" sets this flag
  // and reboots, because the actual reset has to happen *here* — before
  // readPreferences() overwrites pliste[] with the stored values. resetDefaults()
  // restores the compile-time defaults only while pliste[] still holds them, which
  // is the case at this point. (The hardware-config menu's reset works for the same
  // reason: it too runs before readPreferences().)
  {
    Preferences resetPref;
    resetPref.begin("morserino", false);
    if (resetPref.getUChar("factoryReset", 0)) {
        resetPref.remove("factoryReset");
        resetPref.end();
        MorsePreferences::resetDefaults();
    } else {
        resetPref.end();
    }
  }

  // Last chance to see the compile-time defaults: readPreferences() below
  // replaces pliste[].value with the stored settings. Taking a copy here is
  // what lets GET config/<name> and GET configs/details report a "default"
  // alongside the current value. Correct on both paths above -- either
  // resetDefaults() has just restored the defaults, or nothing has touched
  // pliste[] since it was initialised.
  MorsePreferences::captureDefaults();

  // read preferences from non-volatile storage
  // if version cannot be read, we have a new ESP32 and need to write the preferences first

  MorsePreferences::readPreferences("morserino");
  MorsePreferences::recordResetReason();       // GET resets: tells a brown-out from a crash after the fact
  MorsePreferences::readFilePartData();
  koch.setup();

  MorsePreferences::convertLegacySnapshots();  // migrate per-key snapshots to the blob format (no-op once done)

  #ifdef CONFIG_TFT
  MorseOutput::setTheme(MorsePreferences::pliste[posTheme].value);  // set the theme
  #endif
  #ifdef CONFIG_SCROLL_FONT_SIZE
  // NoOfVisibleLines is statically initialised to the normal (4-line) default;
  // sync it to whatever Font Size readPreferences() just loaded from NVS (a
  // device that last saved Small would otherwise render small text but still
  // only show 4 lines until the preference was visited again in the menu).
  // relPos/maxPos are both still at their static-init values at this point
  // (equal, by construction), so applyScrollFontGeometry() sees a "glued to
  // the bottom" view and lands relPos on the freshly computed maxPos - the
  // right outcome for an empty buffer, with no extra line needed here.
  MorseOutput::applyScrollFontGeometry();
  #endif

  #ifdef CONFIG_SOUND_I2S
  MorseOutput::setSidetoneEnvelope(MorsePreferences::pliste[posSidetoneShape].value);  // set the CW tone envelope softness
  #endif

  MorseOutput::setBrightness(MorsePreferences::oledBrightness);

  // to calibrate sensors, we record the values in untouched state; need to do this after checking for system config
  initSensors();

  /// set up quickstart - this should only be done once at startup - after successful quickstart we disable it to allow normal menu operation
#ifdef CONFIG_TFT
  // On a memory-clearing reboot: hijack quickStart to auto-resume the
  // saved menu pointer, regardless of the user's normal quickStart
  // preference. This makes the reboot silent from the user's perspective —
  // they clicked a game, the device disappeared for ~1 second, and the
  // game starts. The user's preferred quickStart item is preserved in NVS
  // and will be honoured on the next cold boot.
  if (memoryReboot && resumeMenuPtr != 0) {
    MorsePreferences::menuPtr    = resumeMenuPtr;
    MorsePreferences::newMenuPtr = resumeMenuPtr;
    quickStart = true;
  } else {
    quickStart = MorsePreferences::pliste[posQuickStart].value;
  }
#ifdef CONFIG_USB_HOSTIO
  if (usbBackReboot)
    quickStart = false;
#endif
#else
  quickStart = MorsePreferences::pliste[posQuickStart].value;
#endif

////////////  Setup for LoRa
//DEBUG("LoRa setup");
#ifdef LORA_RADIOLIB
  SPI.begin(LoRa_SCK, LoRa_MISO, LoRa_MOSI, LoRa_nss);
  Serial.print(F("[SX12xx] Initializing ... "));
  int state = radio.begin();
  if (state != RADIOLIB_ERR_NONE) Serial.println("ERROR: radiolib begin()");
  radio.setFrequency(MorsePreferences::loraQRG/1000000.0);
  radio.setBandwidth(250.0);
  radio.setSpreadingFactor(7);
  radio.setSyncWord(MorsePreferences::pliste[posLoraChannel].value == 0 ? 0x27 : 0x66);
  radio.setOutputPower(MorsePreferences::loraPower);
  radio.setCRC(false);
  radio.setPacketReceivedAction(packetReceived);
#endif


  /// initialise the serial number
  cwTxSerial = random(64);


  ///////////////////////// mount (or create) SPIFFS file system
    #define FORMAT_SPIFFS_IF_FAILED true

    if(!SPIFFS.begin(FORMAT_SPIFFS_IF_FAILED)){     ///// if SPIFFS cannot be mounted, it does not exist. So create  (format) it, and mount it
        DEBUG("SPIFFS Mount Failed");
        return;
    }
  //////////////////////// create file player.txt if it does not exist|
  const char * defaultFile = "This is just an initial dummy file for the player. Dies ist nur die anfänglich enthaltene Standarddatei für den Player.\n"
                             "Did you not upload your own file? Hast du keine eigene Datei hochgeladen?";

    if (!SPIFFS.exists("/player.txt")) {                                    // file does not exist, therefor we create it from the text above
        file = SPIFFS.open("/player.txt", FILE_WRITE);
        if(!file){
            DEBUG("- failed to open file for writing");
            return;
        }
        if(file.print(defaultFile)){
            ;
        } else {
            DEBUG("- write failed");
        }
        file.close();
    }

#ifdef CONFIG_PRACTICE_STATS
    MorsePracticeStats::begin();
#endif

    // Prepare board version, just in case we want to switch to M32protocol later on. Not part of the
    // splash below: a silent restart skips that, and GET device would answer with empty names.
#define ST(A) #A
#define STR(A) ST(A)

#ifdef HW_NAME
    brd = STR(HW_NAME);
#else
    brd = "Unknown Device";
#endif
#ifdef ORIGINAL_M32
    if (MorsePreferences::boardVersion == 3)
        brd = "M32 1st edition";
    else if (MorsePreferences::boardVersion == 4)
        brd = "M32 2nd edition";
    else
        brd = "unknown M32 board";
#endif

    // firmware version string for the M32 protocol "GET device" response
    // (major.minor, plus .patch when non-zero — mirrors the splash-screen format)
    vsn = String(VERSION_MAJOR) + "." + String(VERSION_MINOR);
    if (VERSION_PATCH != 0)
        vsn += "." + String(VERSION_PATCH);

#ifdef CONFIG_TFT
    // Skip the boot splash on a memory-clearing reboot — the user just
    // exited WiFi Trx a heartbeat ago, they don't want to see the logo
    // and version screen again. (memoryReboot is only set on sprite-using
    // boards.)
    if (!memoryReboot) {
      displayStartUp(volt);
      MorsePreferences::checkNvsSpace();     // warn on the display when settings storage runs low
    }
#else
    displayStartUp(volt);
    MorsePreferences::checkNvsSpace();       // warn on the display when settings storage runs low
#endif
   // DEBUG("Startup display done");
    while (Serial.available())        // remove spurious input from Serial port
      Serial.read();
    //DEBUG("Clear serial input buffer");
    inputString = "";

#ifdef CONFIG_BLE_SERIAL
    bleInputString.reserve(400);      // mirrors inputString; avoids String churn on the command path
    if (MorsePreferences::pliste[posBluetoothOut].value == BLT_USE_SERIAL_PROT)
      MorseBleSerial::init();         // defensive: refuses visibly instead of blocking if the stack is unusable
#endif

    //WiFi.useStaticBuffers(true);

    MorseMenu::menu_();
  } /////////// END setup()


boolean key_was_pressed_at_start() {

      if (checkKey()) {
          MorseOutput::clearDisplay();
          return true;
      }
      else return false;
}

boolean checkKey () {
      uint8_t sensor;
      uint8_t ext;
      sensor = readSensors(LEFT, RIGHT, true);
      if (MorsePreferences::pliste[posCurtisMode].value == STRAIGHTKEY)
        ext = (uint8_t) !digitalRead(leftPin);
      else
        ext = (uint8_t) !(digitalRead(leftPin) && digitalRead(rightPin));
      //DEBUG("Paddle: " + String(sensor) + " Ext.Key: " + String(ext));
      if (sensor || ext)
        return true;
      else
        return false;
}


// shorter date format "Mmm dd yyyy" "Oct 21 2027" -> "YYMMDD"
String  shortDate(char const *date) {
    static const char month_names[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    int day, year, month = 0;
    char buff[7]; // buffer for YYMMDD + \0
    if (sscanf(date, "%3s %d %d", buff, &day, &year) != 3) return "000000";
    char *p = strstr(month_names, buff);
    if (p) month = (p - month_names) / 3 + 1;
    snprintf(buff, sizeof(buff), "%02d%02d%02d", year % 100, month, day);
    return String (buff);
}
// Hold a boot screen for ms, keeping the a11y voice engine turning: the splash is built out of
// plain delay()s, and tick() is what actually starts and advances the announcement clips.
// Ordinary delay() everywhere else.
static void splashPause(uint32_t ms) {
#ifdef CONFIG_AUDIO_A11Y
  uint32_t start = millis();
  do {
    MorseVoice::tick();
    delay(5);
  } while (millis() - start < ms);
#else
  delay(ms);
#endif
}

#ifdef CONFIG_AUDIO_A11Y
// The boot splash is the one screen a blind operator cannot go back to, so the Accessibility
// Edition speaks it: which firmware is running, and how the battery is doing. Version number
// and voltage are COMPOSED from number atoms (see MorseVoice), so a version bump or a changed
// reading needs no new clip. The announcement plays on while the splash is displayed and, if
// it outlasts the splash, while the first menu entry is already on screen - the menu's own
// announcement simply queues behind it.
static void announceSplash(uint16_t v) {
#ifdef CONFIG_TLV320AIC3100
  // Apply the stored volume first. soundSetup() ran before readPreferences(), so the codec is
  // still at the *default* level, and menu_() only corrects that after the splash - without
  // this the very first thing a blind user hears could arrive far louder than they set it.
  MorseOutput::soundSetVolume(MorsePreferences::sidetoneVolume);
#endif
  // Something wrong with the voice store - no clips at all, or a pack belonging to another
  // firmware - is announced on the sidetone, which is generated by the firmware itself and
  // owes nothing to SPIFFS: the one channel that cannot go missing along with the clips.
  // A no-op when the store is fine. Non-blocking: the same tick() that drives clips runs
  // the tones, and splashPause() below is already calling it, so the alarm fits inside the
  // splash and boot gets no longer.
  MorseVoice::warnClipStore();
  if (!MorseVoice::clipStoreUsable())
      // Nothing there to speak with, so every announcement below would be a silent no-op -
      // and what the operator would meet is a device that says nothing whatsoever,
      // indistinguishable to them from one that failed to boot. The alarm is all we have.
      return;
  // A mismatched pack still holds most of its clips, so we DO go on and speak: the operator
  // gets the alarm and then the usual splash, and only the entries this firmware added
  // since that pack stay silent.
  MorseVoice::announce("Morserino 32 accessibility edition");
  MorseVoice::announceMore("version");
  MorseVoice::announceMore(String(VERSION_MAJOR));
  MorseVoice::announceMore("point");
  MorseVoice::announceMore(String(VERSION_MINOR));
  if (VERSION_PATCH != 0) {
      MorseVoice::announceMore("point");
      MorseVoice::announceMore(String(VERSION_PATCH));
  }
  if (BETA)
      MorseVoice::announceMore("beta");
  if (v > 1000) {                        // "no reading" test and 50 mV quantisation exactly as in
      int c = (v / 50) * 50;             // displayBatteryStatus(), so the spoken value always
      int whole = c / 1000;              // agrees with the "U: 4.1 V" line a sighted helper reads
      MorseVoice::announceMore("battery");
      MorseVoice::announceMore(String(whole));
      MorseVoice::announceMore("point");
      MorseVoice::announceMore(String((c - 1000 * whole) / 100));
      MorseVoice::announceMore("volts");
  }
}
// The EMPTY screen is a dead end - the device shows it and goes to sleep. Say so, and give the
// clip time to play before the caller starts that 4 s countdown to shutdown.
static void announceEmptyBattery() {
  MorseVoice::announce("battery empty");
  splashPause(2000);
}
#else
static void announceSplash(uint16_t v) { (void)v; }
static void announceEmptyBattery() {}
#endif

// display startup screen and check battery status, also send device information if M32 serial protocol is being used

void displayStartUp(uint16_t volt) {
  String s;
  s.reserve(18);
  s = PROJECTNAME;
  s += " ";
  announceSplash(volt);          // a11y: speak the splash (no-op on every other build)
  #ifdef CONFIG_TFT
  MorseOutput::dispM32Logo();    // theme-independent white-on-black splash (clears to black itself)
  splashPause(1800);
  MorseOutput::clearDisplay();   // restore the theme background for the version screen
  #else
  MorseOutput::clearDisplay();
  #endif

#ifndef LORA_DISABLED
  s += String(MorsePreferences::loraQRG / 10000);
#endif
  MorseOutput::printOnStatusLine( true, 0, s);
  s = "V" ;
  s += VERSION_MAJOR;
  s += ".";
  s += VERSION_MINOR;

  if (VERSION_PATCH != 0) {
    s += ".";
    s += VERSION_PATCH;
  }

  if (BETA) {
    s += "b ";
    s += shortDate(COMPILEDATE);
  }

  // forceNormal: keep this one splash screen at the normal size regardless of
  // the Font Size preference. Originally this was required - the small font was
  // declared ASCII-only and could not render COPYRIGHT's "(c)" at all - and it
  // is now a plain size choice, since IntelOneMono12ptScroll.h covers it.
  MorseOutput::printOnScroll(0, REGULAR, 0, s, false, true);
  MorseOutput::printOnScroll(1, REGULAR, 0, COPYRIGHT, false, true);

#ifdef CONFIG_AUDIO_A11Y
  // Sighted-helper half of the missing-clip warning - the operator already has the alarm
  // tones from announceSplash(). Line 2 is the only free scroll line on this screen
  // (0 = version, 1 = copyright, NoOfVisibleLines-1 = battery), so the fix itself goes to
  // the serial log and the manual rather than on the display. Not voiced, on purpose:
  // see MorseVoice::clipStoreDisplayText().
  if (const char *clipWarning = MorseVoice::clipStoreDisplayText())
      MorseOutput::printOnScroll(2, BOLD, 0, clipWarning, false, true);
#endif

  // uint16_t volt = batteryVoltage(); // has been measured early in setup()

#ifndef SKIP_BATTERY_PROTECT
#ifdef CONFIG_MCP73871
  uint8_t powerpath_state = (digitalRead(CONFIG_MCP_STAT1_PIN)<<2) + ( digitalRead(CONFIG_MCP_STAT2_PIN) << 1) + digitalRead(CONFIG_MCP_PG_PIN);
  if (powerpath_state == 3) { // low battery
    announceEmptyBattery();
    MorseOutput::displayEmptyBattery(shutMeDown);
  }
  //else
#else
  if (volt > 1000 && volt < 3320) {
    announceEmptyBattery();
    MorseOutput::displayEmptyBattery(shutMeDown);
  }
  else
#endif
#endif
    MorseOutput::displayBatteryStatus(volt);


//DEBUG("Display done, delay");
splashPause(1800);
//DEBUG("Display startup complete");
#ifdef KIP_SPIKE
  M32KipSpike::run();     // Phase 0 timing spike (devdocs/m32kip): takes over the device; returns only without WiFi
#endif
}

///////////////////////// THE MAIN LOOP - do this OFTEN! /////////////////////////////////

void loop() {
   int t;

   m32state = active_loop;

#ifdef CONFIG_AUDIO_A11Y
   // Drive async voice playback while a mode is running. The menu, preferences and text
   // entry loops each tick MorseVoice themselves, but this is the only path when a mode
   // owns the encoder - and changeSpeed() (called from the encoder handler below) now
   // announces the new WpM, so tick has to advance it here. Cheap when nothing is playing:
   // a couple of flag checks and a millis() compare.
   MorseVoice::tick();
#endif

   if (playCW) {
                  if (checkPaddles()) {
                    stopPlayCw(false);
                    while (checkPaddles())
                      ;
                    return;
                  }
   }


   switch (keyerState) {
      case DIT:
      case DAH:
      case KEY_START:
               break;
      default: checkPaddles();
               break;
   }

#ifdef CONFIG_AUDIO_A11Y
   // Keying cuts speech. While a clip plays the mixer is routed to the voice decoder, so the
   // sidetone is silent - but keyOut() still drives the key line, the BLE keyboard and the
   // decoder display. Keying through an announcement would put CW on the air (Key Ext Tx)
   // that the operator cannot hear. So the first paddle or key contact, or a keyer element
   // still running from its memory, stops the announcement and the sidetone comes back at
   // once. Willi's decision 2026-10-14, after the bench test of the speed announcement.
   if ((leftKey || rightKey || keyerState != IDLE_STATE) && MorseVoice::isSpeaking())
       MorseVoice::stop();
#endif

   switch (morseState) {
      case morseKeyer:    if (doPaddleIambic(leftKey, rightKey)) {
                              return;                                                        // we are busy keying and so need a very tight loop !
                          }
                          if (playCW)
                              generateCW();
                          break;

#ifdef CONFIG_M32KIP
      case kipKeyer:      // Remote Keyer: the CW Keyer's body exactly, so it behaves like the CW Keyer
                          if (doPaddleIambic(leftKey, rightKey)) {
#ifdef CONFIG_AUDIO_A11Y
                              // A spoken link status must never play over keying: voice and sidetone share the
                              // one mixer input, so the clip would mute the operator's sidetone. One cheap test;
                              // stop() posts a single mailbox command and only runs once per announcement.
                              if (MorseVoice::busy()) MorseVoice::stop();
#endif
                              return;                                                        // busy keying: tight loop, nothing else
                          }
                          if (playCW) {
#ifdef CONFIG_AUDIO_A11Y
                              if (MorseVoice::busy()) MorseVoice::stop();                    // same reason as above
#endif
                              generateCW();                                                  // a recalled memory: keyOut() sends it on
                          }
                          else
                              MorseKipKeyer::tick();                                         // link state, and only in a gap
                          break;
#endif
      case loraTrx:
      case wifiTrx:       if (doPaddleIambic(leftKey, rightKey)) {
                              return;                                                        // we are busy keying and so need a very tight loop !
                          }
                          generateCW();
                          break;

#ifdef CONFIG_WINKEYER
      case morseWinKeyer: // WinKeyer: the host's buffered sender, with the paddle breaking in (MorseWinKeyer.cpp)
      case morseRemoteWinKeyer:   // Remote WinKeyer: the same, keying a remote rig over M32KIP (DESIGN.md §9.1)
                          if (MorseWinKeyer::wantsMenu()) {               // the host closed a session it opened at the top menu
                              if (protocolActive())
                                  MorseJSON::jsonActivate(ACT_EXIT);      // as the long-press exit does
                              MorseMenu::menu_();
                              return;
                          }
                          MorseWinKeyer::paddleActivity(leftKey || rightKey, keyerState);   // before the keyer keys
                          MorseWinKeyer::tick();                          // serial input, sender, status/echo output
                          if (doPaddleIambic(leftKey, rightKey)) {
#if defined(REMOTE_WINKEYER) && defined(CONFIG_AUDIO_A11Y)
                              // as in Remote Keyer: a spoken link status must never mute the operator's sidetone
                              if (morseState == morseRemoteWinKeyer && MorseVoice::busy()) MorseVoice::stop();
#endif
                              return;                                     // we are busy keying and so need a very tight loop !
                          }
#ifdef REMOTE_WINKEYER
                          // Remote Keyer's link state - it repaints the top line on a change, so only in a gap of the
                          // host's sending too (a redraw is longer than a dit)
                          if (morseState == morseRemoteWinKeyer && !MorseWinKeyer::hostSending())
                              MorseKipKeyer::tick();
#endif
                          break;
#endif
      case morseTrx:      if (doPaddleIambic(leftKey, rightKey)) {
                              return;                                                        // we are busy keying and so need a very tight loop !
                          }
                          if (playCW)
                            generateCW();
                          audioDecoder.decode();
                          if (speedChanged) {
                            speedChanged = false;
                            displayCWspeed();
                          }
                          break;
      case morseGenerator:
                          if (MorsePreferences::pliste[posAutoStop].value) {
                              if ((autoStop == halt))   {                     // we check input
                                  if (leftKey) {
                                    autoStop = repeatword;
                                    delay(15);
                                  }
                                  else if (rightKey) {
                                    autoStop = nextword;
                                    delay(15);
                                  }
                                  else
                                    break;
                              // for debouncing:
                              while (checkPaddles() )
                                  ;                                                           // wait until paddles are released
                              genIsActive= true;
                              break;
                              } // end of squeeze
                          }                             /// end autostop
                          if (leftKey  || rightKey || executeNow)   {
                              // for debouncing:
                              while (checkPaddles() )
                                ;
                              delay(15);
                              executeNow = false;
                              genIsActive = !genIsActive;
                              if (genIsActive)
                                  cleanStartSettings();
                              else {
                                  keyOut(false, true, 0, 0);
                                  showPausePrompt(true);
                              }
                          } else {                  /// no paddle pressed - check stop flag
                              checkStopFlag();
                          }
                          if (genIsActive)
                            generateCW();
                          else if (millis() >= pausePromptDeadline)
                            showPausePrompt(false);  // operator has been quiet for a while, still paused
                          break;
      case echoTrainer:                             ///// check stopFlag triggered by maxSequence
                          checkStopFlag();
                                                                       // ... but not while the end-of-pass summary is still up: the
                                                                       // delay() that used to hold it there also swallowed the paddle,
                                                                       // and the operator is meant to get their five seconds to read it
                          if (!genIsActive && stopSummaryUntil == STOP_SUMMARY_IDLE && (leftKey  || rightKey))   {   // touching a paddle starts  the generation of code
                              // for debouncing:
                              while (checkPaddles() )
                                  ;                                                           // wait until paddles are released
                              genIsActive = !genIsActive;

                              cleanStartSettings();
                          } /// end touch to start
                          if (!genIsActive && millis() >= pausePromptDeadline)
                            showPausePrompt(false);  // operator has been quiet for a while, still paused
                          if (genIsActive)
                          switch (echoTrainerState) {
                            case  START_ECHO:
                            case  SEND_WORD:
                            case  REPEAT_WORD:  echoResponse = ""; generateCW();
                                                break;
                            case  EVAL_ANSWER:
                            case  EVAL_FEEDBACK:
                            case  EVAL_SETTLE:  echoTrainerEval();
                                                break;
                            case  COMPLETE_ANSWER:
                            case  GET_ANSWER:   if (doPaddleIambic(leftKey, rightKey))
                                                return;                             // we are busy keying and so need a very tight loop !
                                                break;
                            }
                            break;
      case morseDecoder: //DEBUG("case morseDecoder");
                         keyDecoder.decode();
                         audioDecoder.decode();
                         if (speedChanged) {
                            speedChanged = false;
                            displayCWspeed();
                          }
      default:            break;


  } // end switch and code depending on state of metaMorserino
#ifdef CONFIG_BLUETOOTH_KEYBOARD
// we check here if bluetooth should be started
if (morseState == morseKeyer &&
      MorseBluetooth::keyboardMode() != 0 &&      // 0 also when the selector gives BLE to the serial
      !MorseBluetooth::isBLErunning) {            // protocol (additionally enforced inside init)
    // Initialize Bluetooth System
    MorseBluetooth::initializeBluetooth();
}
MorseBluetooth::tick();                           // no-op unless the keyboard runs
#endif
#ifdef CONFIG_USB_HOSTIO
MorseUsbIO::tick(morseState == morseKeyer);       // CW Keyer with USB Keying on starts USB; releases USB Ctrl / MIDI notes outside it
#endif
/// if we have time check for serial input and for button presses

  // check serial input
    serialEvent();
    if (goToMenu) {
        MorseJSON::jsonActivate(ACT_EXIT);
        goToMenu = false;
        MorseMenu::menu_();                                       // long click exits current mode and goes to top menu
        return;
    }
    if (MorseOutput::takeRepaintRequest())                        // theme changed underneath us, e.g. from the config tool
        repaintModeScreen();
  // check buttons
    Buttons::modeButton.Update();
    Buttons::volButton.Update();
#ifdef CONFIG_WINKEYER
    if (isWinKeyerMode(morseState) && Buttons::volButton.pin == 0)    // FN on GPIO0 (classic): DTR may hold it
        Buttons::volButton.clicks = MorseWinKeyer::filterFn(Buttons::volButton.clicks, Buttons::volButton.depressed);
#endif
    if (Buttons::modeButton.clicks || Buttons::volButton.clicks) {
        MorseOutput::resetTOT();        // explicit TOT reset on any button activity
        if (!genIsActive && (morseState == morseGenerator || morseState == echoTrainer))
            pausePromptDeadline = millis() + PAUSE_PROMPT_QUIET_MS;   // still paused - push the reminder back out
    }

    boolean previewCharModeAvailable = (morseState == echoTrainer && generatorMode == KOCH_PREVIEW);
                // Koch Preview Char gets a third encoder role (character), cycled in via this same
                // click alongside speed/volume - see UX_CONVENTIONS.md: the encoder's role is a
                // documented, red-button-selected mechanism, so this extends it rather than adding
                // a gesture beside it. Gated on morseState as well as generatorMode: generatorMode
                // is sticky across mode switches (MorseMenu.cpp's transceiver cases reset it
                // defensively for the same reason), so checking morseState too keeps this role from
                // reappearing in an unrelated mode after leaving Preview Char.
    switch (Buttons::volButton.clicks) {
      case 1:   if (encoderState == scrollMode) {
                    if (morseState != morseDecoder)
                        encoderState = speedSettingMode;
                    else
                        encoderState = volumeSettingMode;
                    MorseOutput::relPos = MorseOutput::maxPos;
                    //MorseOutput::refreshScrollArea((bottomLine + 1 + relPos) % NoOfLines);
                    MorseOutput::refreshScrollArea(MorseOutput::relPos);
                    MorseOutput::displayScrollBar(false);
                }
                else if (encoderState == volumeSettingMode && morseState != morseDecoder) {          //  single click toggles encoder between speed and volume (and character, in Preview Char)
                  encoderState = previewCharModeAvailable ? previewCharMode : speedSettingMode;
                  MorsePreferences::writeVolume();
                  #ifdef CONFIG_TLV320AIC3100
                  MorseOutput::soundSetVolume(MorsePreferences::sidetoneVolume);
                  #endif
                  updateTopLine();          // full repaint, not narrow field patches (see updateTopLine() comment)
                }
                else if (encoderState == previewCharMode) {                                          // character -> speed (only reachable when previewCharModeAvailable got us here)
                  encoderState = speedSettingMode;
                  updateTopLine();
                }
                else {
                  encoderState = volumeSettingMode;
                  updateTopLine();
                }
                break;
      case -1:  if (encoderState == scrollMode) {
                    encoderState = (morseState == morseDecoder ? volumeSettingMode : speedSettingMode);
                    MorseOutput::relPos = MorseOutput::maxPos;
                    //MorseOutput::refreshScrollArea((bottomLine + 1 + relPos) % NoOfLines);
                    MorseOutput::refreshScrollArea(MorseOutput::relPos);
                    MorseOutput::displayScrollBar(false);
                }
                else {
                    encoderState = scrollMode;
                    MorseOutput::displayScrollBar(true);
                }
                break;
      case 2:   MorseOutput::decreaseBrightness();                                                                                       // step through screen brightness levels
                break;
    }

    switch (Buttons::modeButton.clicks) {                                // actions based on encoder button
       case -1:   if (protocolActive())
                      MorseJSON::jsonActivate(ACT_EXIT);
                  MorseMenu::menu_();                                       // long click exits current mode and goes to top menu
                  return;
       case 1:    if (encoderState == memSelMode) {
                    if (ptr != 0) {
                      preparePlay(memList[ptr]);
                      if (protocolActive())
                        MorseJSON::jsonOK();
                    }
                    encoderState = speedSettingMode;
                    updateTopLine();
                 }
                 else if (morseState == morseGenerator || morseState == echoTrainer) {//  start/stop in trainer modi, in others does nothing currently
                  genIsActive = !genIsActive;
                  if (!genIsActive) {
                        keyOut(false, true, 0, 0);
                        showPausePrompt(true);
                  }
                  else {
                    cleanStartSettings();
                  }

#ifdef CONFIG_WINKEYER
              } else if (isWinKeyerMode(morseState)) {     // WinKeyer: stop what the host is sending (and tune)
                    MorseWinKeyer::stopSending();
#endif
              } else if (morseState == morseKeyer || morseState == morseTrx || morseState == kipKeyer) {  // when Keyer is active, we select a keyer memory
                    if (protocolActive())
                        MorseJSON::jsonCreate("message", "Select Memory", "");
                    memoryKeyer();
              }
              break;
       case 2:
#ifdef CONFIG_M32KIP
                // The rig's own settings lead the list, but only while a link is up to a rig that answers
                // configuration requests (D17). Decided HERE rather than at mode entry: a link can come up after
                // the mode starts, and it can drop again, so the list is chosen at the moment the menu opens.
                if (morseState == kipKeyer)
                    MorsePreferences::setCurrentOptions(
                        MorseKipKeyer::rigCfgAvailable() ? MorsePreferences::kipKeyerRigOptions
                                                         : MorsePreferences::kipKeyerOptions,
                        MorseKipKeyer::rigCfgAvailable() ? MorsePreferences::kipKeyerRigOptionsSize
                                                         : MorsePreferences::kipKeyerOptionsSize);
                // ... and open ON the first rig item. Putting them first in the array is not enough: the menu
                // resumes at the last entry the operator used, so without this they are first in a list nobody
                // is looking at.
#ifdef REMOTE_WINKEYER
                if (morseState == morseRemoteWinKeyer)          // the same choice for Remote WinKeyer (R8)
                    MorsePreferences::setCurrentOptions(
                        MorseKipKeyer::rigCfgAvailable() ? MorsePreferences::remoteWinKeyerRigOptions
                                                         : MorsePreferences::remoteWinKeyerOptions,
                        MorseKipKeyer::rigCfgAvailable() ? MorsePreferences::remoteWinKeyerRigOptionsSize
                                                         : MorsePreferences::remoteWinKeyerOptionsSize);
#endif
                if ((morseState == kipKeyer || morseState == morseRemoteWinKeyer) && MorseKipKeyer::rigCfgAvailable())
                    MorsePreferences::startPreferencesAt(posRigDelay);
#endif
#ifdef CONFIG_WINKEYER
                if (isWinKeyerMode(morseState))
                    MorseWinKeyer::beforePreferences();                     // key up, and no host speed may be persisted
#endif
                MorsePreferences::setupPreferences(MorsePreferences::menuPtr);                               // double click shows the preferences menu (true would select a specific option only)
#ifdef CONFIG_WINKEYER
                if (isWinKeyerMode(morseState))
                    MorseWinKeyer::afterPreferences();
#endif
#ifdef CONFIG_BLUETOOTH_KEYBOARD
                MorseMenu::applyBluetoothUse();                              // CW Keyer: a changed Bluetooth Use counts now
#endif
                MorseOutput::clearDisplay();                                 // restore display
                updateTopLine();
                MorseOutput::refreshScrollArea(MorseOutput::relPos);         // clearDisplay() wiped the screen, but not
                                                                              // textBuffer - repaint what was already
                                                                              // there instead of leaving it blank until
                                                                              // new output is generated on resume
                if (morseState == morseGenerator || morseState == echoTrainer)
                    pauseTrainer();                                   // we stop what we had been doing - paused, not a finished pass
                else
                    stopFlag = false;
                //startFirst = true;
                //firstTime = true;
     default: break;
    }

/// and we have time to check the encoder
     if ((t = checkEncoder())) {
        //DEBUG("t: " + String(t));
        MorseOutput::pwmClick(MorsePreferences::sidetoneVolume);         /// click
        MorseOutput::resetTOT();                                         // explicit TOT reset on encoder activity
        if (!genIsActive && (morseState == morseGenerator || morseState == echoTrainer))
            pausePromptDeadline = millis() + PAUSE_PROMPT_QUIET_MS;   // still paused - push the reminder back out
        switch (encoderState) {
          case speedSettingMode:
#ifdef CONFIG_WINKEYER
                                  if (isWinKeyerMode(morseState)) {       // E1: the encoder is the speed pot
                                    MorseWinKeyer::encoderSpeed(t);
                                    break;
                                  }
#endif
                                  changeSpeed(t);
                                  break;
          case volumeSettingMode:
                                  changeVolume(t);
                                  break;
          case scrollMode:
                                  if (t == 1 && MorseOutput::relPos < MorseOutput::maxPos ) {        // up = scroll towards bottom
                                    ++MorseOutput::relPos;
                                    //MorseOutput::refreshScrollArea((bottomLine + 1 + relPos) % NoOfLines);
                                    MorseOutput::refreshScrollArea(MorseOutput::relPos);
                                  }
                                  else if (t == -1 && MorseOutput::relPos > 0) {
                                    --MorseOutput::relPos;
                                    //MorseOutput::refreshScrollArea((bottomLine + 1 + relPos) % NoOfLines);
                                    MorseOutput::refreshScrollArea(MorseOutput::relPos);
                                  }

                                  MorseOutput::displayScrollBar(true);
                                  break;
           case memSelMode:       ptr +=t;
                                  if (ptr == -1)
                                    ptr = maxMemCount;
                                  if (ptr > maxMemCount)
                                    ptr = 0;
                                  dispMem(memList[ptr]);
                                  break;
           case previewCharMode: changePreviewChar(t);
                                  break;
          }
    } // encoder
    checkShutDown(false);         // check for time out
#ifdef LORA_RADIOLIB
    if(loraReceived) {
      loraReceived=false;
      onLoraReceive();
    }
#endif

#ifdef CONFIG_TLV320AIC3100_INT
    if (codec_event) {
      codec_event = false;
      MorseOutput::soundEventHandler();
    }
#endif

/*
#ifdef CONFIG_MCP73871
    MorseOutput::checkPowerpathState();
#endif
*/

}     /////////////////////// end of loop() /////////


void updateManualSpeed() {
  if (MorsePreferences::pliste[posCurtisMode].value == STRAIGHTKEY && speedChanged) {
    speedChanged = false;
    displayCWspeed();
  }
}

// Show the "paused" prompt and (re-)arm pausePromptDeadline so it reappears again after
// another quiet spell, for as long as the mode stays paused. Shared by every place that
// pauses (manual toggle, autostop squeeze, maxSequence stop) and by the reappear check in
// loop() itself.
void showPausePrompt(boolean armReminder) {
    MorseOutput::printOnStatusLine( true, 0, continueMsg4Disp);
    if (protocolActive())
        MorseJSON::jsonCreate("message", continueMsg4Json, "");
    // Arm when we have just paused: the prompt is on screen now, but the first speed or
    // volume change clears it again, so a reminder is owed once the operator goes quiet.
    // Do NOT arm when the reminder itself is what just fired - one reminder per quiet
    // spell, not a repeat every ten seconds for as long as the device sits paused, which
    // would also re-emit the protocol message on every repeat. Disarming rather than
    // simply not re-arming matters: leaving the deadline in the past would fire this on
    // every single loop() iteration. The activity sites below re-arm it, so the next
    // quiet spell gets its own reminder.
    pausePromptDeadline = armReminder ? millis() + PAUSE_PROMPT_QUIET_MS : PAUSE_PROMPT_IDLE;
}

// Pause the CW Generator / Echo Trainer because something interrupted it - not because a
// pass has ended. Same stop as checkStopFlag(), minus the end-of-pass summary: the summary
// is the Echo Trainer's report on a completed set, and it also holds the paddle off for its
// five seconds (see stopSummaryUntil). Returning from the preferences used to raise stopFlag
// and so ran into both: a report on a set that never finished, over a mode that then refused
// the paddle for five seconds while FN and the ENCODER seemed dead too, because the status
// line was showing the summary instead of the speed.
void pauseTrainer() {
    lastWord = clearText;
    genIsActive = stopFlag = false;
    stopSummaryUntil = STOP_SUMMARY_IDLE;        // no summary is owed, and none may be pending
    keyOut(false, true, 0, 0);
    wordCounter = 1; errCounter = 0;
    showPausePrompt(true);
}

void checkStopFlag() {
    if (stopFlag) {
      lastWord = clearText;
      genIsActive = stopFlag = false;
      keyOut(false, true, 0, 0);
      if (morseState == echoTrainer) {
        MorseOutput::clearStatusLine();
        MorseOutput::printOnStatusLine( true, 0, String(errCounter) + " errs (" + String(wordCounter-2) + " wds)" );
        wordCounter = 1; errCounter = 0;
        // Hold the summary on a deadline rather than delay(5000)ing through it. That delay
        // kept loop() out of the button poll for a full five seconds, so FN and the ENCODER
        // were dead while the operator sat looking at the result - and because ClickButton
        // samples the pin inside Update(), a press that began *and* ended inside the gap
        // left no trace at all, while one still held when it ended was acted on late. Same
        // defect, and the same remedy, as the pauses around the verdict in echoTrainerEval()
        // - see the note there. Reported by Rodjo, HB9FUR. The five seconds are unchanged:
        // this is a control-flow change, not a timing change.
        stopSummaryUntil = millis() + STOP_SUMMARY_MS;
        return;                     // the "continue with paddle" prompt follows when it expires
      }
      wordCounter = 1; errCounter = 0;
      //if (MorsePreferences::fileWordPointer > 1)
      //  --MorsePreferences::fileWordPointer;          // avoid that a word is being skipped after interruption
      showPausePrompt(true);
    }
    else if (stopSummaryUntil != STOP_SUMMARY_IDLE && millis() >= stopSummaryUntil) {
      stopSummaryUntil = STOP_SUMMARY_IDLE;             // summary has had its five seconds
      showPausePrompt(true);
    }
}


void cleanStartSettings() {
    if (encoderState == scrollMode) {
        encoderState = speedSettingMode;
        MorseOutput::relPos = MorseOutput::maxPos;
    }
    clearText = "";
    CWword = ""; CWwordPos = 0;
    echoPromptSpeed = 0;
    echoTrainerState = START_ECHO;
    generatorState = KEY_UP;
    keyerState = IDLE_STATE;
    ultDitMemory = ultDahMemory = false;         // a mode abandoned mid-character must not leave
                                                 // an Ultimatic memory pending for the next one
    interWordTimer = 4294967000;                 // almost the biggest possible unsigned long number :-) - do not output a space at the beginning
    pausePromptDeadline = PAUSE_PROMPT_IDLE;     // no longer paused - the reappear check is gated on !genIsActive
                                                  // anyway, but disarm it too so it starts fresh next time we pause
    genTimer = millis()-1;                       // we will be at end of KEY_DOWN when called the first time, so we can fetch a new word etc...
    errCounter = wordCounter = 0;                // reset word and error counter for maxSequence
    stopSummaryUntil = STOP_SUMMARY_IDLE;        // a pass started from the button while the summary was
                                                 // still up must not have it expire into a "paused" prompt
                                                 // five seconds into the new pass
    startFirst = true;
    autoStop = nextword;                             // for autoStop mode
    if (generatorMode == RANDOM_QSO) {
        MorseQsoGen::rewindOver();                   // paused mid-over: hear that over again from its start
        qsoPitchStep = 0;                            // and the opening vvv<ka> at your own pitch
    }
    keyOut(false, true, 0, 0);
    updateTopLine();
}

/// Ultimatic element selection, as described in QST 5/1955 ("Summary of Actions of the Keys").
/// Every other keyer mode decides from the sampled DIT_L/DAH_L latches, which are only written
/// inside the Curtis-B and Latency windows and stay set once written. Ultimatic cannot use them:
/// a closure inside a window would be missed (point 1/7), and a latch left over from a paddle that
/// has since been released would key an element the operator is no longer asking for (point 4).
/// So we decide from the memories plus the *live* paddle levels, and then express the answer in
/// the latch bits, so the state machine below can carry on unchanged.
void ultimaticSelect(boolean dit, boolean dah) {
    keyerControl &= ~(DIT_L + DAH_L);                       // the sampled latches do not apply here
    if (ultDitMemory && ultDahMemory)                       // both memories: the later closure wins
        keyerControl |= (DIT_LAST_CLOSED ? DIT_L : DAH_L);
    else if (ultDitMemory)                                  // one memory: it is guaranteed its element
        keyerControl |= DIT_L;
    else if (ultDahMemory)
        keyerControl |= DAH_L;
    else if (dit && dah)                                    // nothing pending, both still held:
        keyerControl |= (DIT_LAST_CLOSED ? DIT_L : DAH_L);  // the one closed last keeps control
    else if (dit)                                           // nothing pending, one still held
        keyerControl |= DIT_L;
    else if (dah)
        keyerControl |= DAH_L;
    // nothing pending and nothing held: no bit set, and the character ends
}

///////////////////
// we use the paddle for iambic keying
/////

boolean doPaddleIambic (boolean dit, boolean dah) {
  boolean paddleSwap;                      // temp storage if we need to swap left and right
  static long ktimer;                      // timer for current element (dit or dah)
  static long curtistimer;                 // timer for early paddle latch in Curtis mode B+
  static long latencytimer;                // timer for "muting" paddles for some time in state INTER_ELEMENT
  static long corrTime;
  unsigned int pitch;
#if defined(CONFIG_BLUETOOTH_KEYBOARD) || defined(CONFIG_BLE_SERIAL)  // only when BLE is compiled in (biggest heap user) we check heap size here, and only every 10 seconds, to avoid too much overhead
    static unsigned long lastHeapCheck = 0;
    if (millis() - lastHeapCheck > 10000) {
        lastHeapCheck = millis();
        uint32_t freeHeap = ESP.getFreeHeap();
        if (freeHeap < 20000) {
            DEBUG("LOW HEAP: " + String(freeHeap) + " bytes free");
        }
    }
#endif
  if (MorsePreferences::pliste[posCurtisMode].value == STRAIGHTKEY) {
    keyDecoder.decode();
    updateManualSpeed();
    return false;
  }
  if (MorsePreferences::pliste[posPolarity].value == 0)   {              // swap left and right values if necessary!
      paddleSwap = dit; dit = dah; dah = paddleSwap;
  }

  /// Ultimatic needs to know which paddle was closed *most recently*, which the latches alone
  /// cannot tell us: they only record that a paddle is (or was) down, not that it went down again.
  /// So we watch for rising edges on every call. QST 5/1955 ("Summary of Actions of the Keys",
  /// point 6): releasing and re-closing a paddle - even the one that opened the character, with the
  /// other paddle held down all the while - re-arms its memory and seizes control of the sequencer.
  /// On a simultaneous closure the dah wins here, while IDLE_STATE below starts with the dit: that
  /// is the long-standing M32 behaviour for a squeeze (one dit, then a series of dahs).
  /// The same edges arm the Ultimatic memories - but only for the paddle *opposite* to the element
  /// being sent. A re-closure of the paddle whose element is sounding, during its mark or the space
  /// after it, is never stored (SP5DNA's Ultimatic spec, rev. 2026-11-17, section 10.1 and T9):
  /// it only counts as "closed last". To repeat an element you hold the paddle; it is still closed
  /// when the next element is decided, and ultimaticSelect() reads the live level. Quick check:
  /// hold DAH, tap DIT in the space after the dah and again during the dit - the result is N, not D.
  /// This also makes contact bounce on the sending paddle harmless (it can no longer add an
  /// element), so the 5 ms chatter guard that used to filter exactly those edges is gone.
  /// In IDLE_STATE any closure is stored, whatever its type. In the DIT/DAH states the element has
  /// been chosen but DIT_LAST is not yet updated, so the state itself names the current type.
  /// Ultimatic ignores the Latency preference, as it ignores the CurtisB percentages: Latency is a
  /// window measured from the end of an element and cannot tell a re-tap from chatter.
  static boolean prevDit = false, prevDah = false;
  boolean inCycle  = (keyerState != IDLE_STATE);
  boolean sendsDit = (keyerState == DIT) || (keyerState != DAH && (keyerControl & DIT_LAST));
  if (dit && !prevDit) {
      DIT_LAST_CLOSED = true;
      if (!(inCycle && sendsDit))    ultDitMemory = true;
  }
  if (dah && !prevDah) {
      DIT_LAST_CLOSED = false;
      if (!(inCycle && !sendsDit))   ultDahMemory = true;
  }
  prevDit = dit; prevDah = dah;


  switch (keyerState) {                                         // this is the keyer state machine
     case IDLE_STATE:
         // display the interword space, if necessary
         if (millis() > interWordTimer) {
             if (morseState == loraTrx)    {                    // when in Trx mode
                 cwForTx(3);
                 sendWithLora();                        // finalise the string and send it to LoRA
             }
             else if (morseState == wifiTrx)    {                    // when in Trx mode
                 cwForTx(3);
                 sendWithWifi();                        // finalise the string and send it to WiFi
             }

             displayDecodedMorse(keyerTable.retrieveSymbol(), true);
             interWordTimer = 4294967000;                       // almost the biggest possible unsigned long number :-) - do not output extra spaces!
             if (echoTrainerState == COMPLETE_ANSWER)   {       // change the state of the trainer at end of word
                echoTrainerState = EVAL_ANSWER;
                return false;
             }
         }

       // Was there a paddle press?
        if (dit || dah ) {
            updatePaddleLatch(dit, dah);  // trigger the paddle latches
            if (morseState == echoTrainer)   {      // change the state of the trainer at end of word
                if (echoTrainerState == GET_ANSWER)
                    echoFirstKeyAt = millis();      // first closure of the answer (trainer/result latency)
                echoTrainerState = COMPLETE_ANSWER;
             }
            keyerTable.resetTable();
            if (dit) {
                setDITstate();          // set next state
                DIT_FIRST = true;          // first paddle pressed after IDLE was a DIT
            }
            else {
                setDAHstate();
                DIT_FIRST = false;         // first paddle was a DAH
            }
        }
        else {
           // Echo Think T. extends only this deadline for starting the answer. It must not go
           // into genTimer: generateCW() waits for genTimer again before the next prompt.
           if (echoTrainerState == GET_ANSWER && millis() > genTimer + MorsePreferences::pliste[posEchoThinkTime].value * 1000UL) {
            echoTrainerState = EVAL_ANSWER;
         }
         return false;                // we return false if there was no paddle press in IDLE STATE - Arduino can do other tasks for a bit
        }
        break;

    case DIT:
    /// first we check that we have waited as defined by ACS settings
            if ( MorsePreferences::pliste[posACS].value > 0 && (millis() <= acsTimer))  // if we do automatic character spacing, and haven't waited for (3 or whatever) dits...
              break;
            clearPaddleLatches();                           // always clear the paddle latches at beginning of new element
            ultDitMemory = false;                           // ... and consume the Ultimatic dit memory
            keyerControl |= DIT_LAST;                        // remember that we process a DIT

            ktimer = ditLength;                              // prime timer for dit
            switch ( MorsePreferences::pliste[posCurtisMode].value ) {
              case ULTIMATIC:                                // we check early in Ultimatic mode too, to get a dah memory
              case IAMBICB:  curtistimer = 2 + (ditLength * MorsePreferences::pliste[posCurtisBDotTiming].value / 100);
                             break;                         // enhanced Curtis mode B starts checking after some time
              case NONSQUEEZE:
                             curtistimer = 3;
                             break;
              default:
                             curtistimer = ditLength;        // no early paddle checking in Curtis mode A, U oder Non-squeeze
                             break;
            }
            keyerState = KEY_START;                          // set next state of state machine
            break;

    case DAH:
            if ( MorsePreferences::pliste[posACS].value > 0 && (millis() <= acsTimer))  // if we do automatic character spacing, and haven't waited for 3 dits...
              break;
            clearPaddleLatches();                          // clear the paddle latches
            ultDahMemory = false;                          // ... and consume the Ultimatic dah memory
            keyerControl &= ~(DIT_LAST);                    // clear 'dit last' latch  - we are not processing a DIT

            ktimer = dahLength;
            switch (MorsePreferences::pliste[posCurtisMode].value) {
              case ULTIMATIC:                              // we check early in Ultimatic mode too, to get a dit memory
              case IAMBICB:  curtistimer = 2 + (dahLength * MorsePreferences::pliste[posCurtisBDahTiming].value / 100);    // enhanced Curtis mode B starts checking after some time
                             break;
              case NONSQUEEZE:
                             curtistimer = 3;
                             break;
              default:
                             curtistimer = dahLength;        // no early paddle checking in Curtis mode A,  oder Non-squeeze
                             break;
            }
            keyerState = KEY_START;                          // set next state of state machine
            break;



    case KEY_START:
          // Assert key down, start timing, state shared for dit or dah
          pitch = MorseOutput::notes[MorsePreferences::pliste[posPitch].value];
          if ((morseState == echoTrainer || morseState == loraTrx || morseState == wifiTrx) && MorsePreferences::pliste[posEchoToneShift].value != 0) {
             pitch = (MorsePreferences::pliste[posEchoToneShift].value == 1 ? pitch * 18 / 17 : pitch * 17 / 18);        /// one half tone higher or lower, as set in parameters in echo trainer mode
          }

           keyOut(true, true, pitch, MorsePreferences::sidetoneVolume);
           corrTime = millis() - 6;           // need to correct for longer dit and dah time (see output routine)
           ktimer +=corrTime;                     // set ktimer to interval end time
           curtistimer += corrTime;                // set curtistimer to curtis end time
           keyerState = KEYED;                     // next state
           break;

    case KEYED:
                                                   // Wait for timers to expire
           if (millis() >= ktimer) {                // are we at end of key down ?
               keyOut(false, true, 0, 0);
               // inter-element time: keyOut() has just spent its KEYOUT_EDGE_MS before lifting the line, and the next
               // key-down spends it again before asserting it - so the gap leaves that out, as in generateCW().
               // Was `ditLength -1`: measured 2026-11-08 at 20 WpM, every gap 64.6 ms for 60 (marks exact), ≈19.2 WpM.
               ktimer = millis() + ditLength - KEYOUT_EDGE_MS;
               latencytimer = millis() + ((MorsePreferences::pliste[posLatency].value) * ditLength / 8);
               keyerState = INTER_ELEMENT;       // next state
            }
            else if (millis() >= curtistimer ) {     // in Curtis mode we check paddle as soon as Curtis time is off
                 if (keyerControl & DIT_LAST)       // last element was a dit
                    updatePaddleLatch(false, dah);  // not sure here: we only check the opposite paddle - should be ok for Curtis B
                 else
                    updatePaddleLatch(dit, false);
                 // updatePaddleLatch(dit, dah);       // but we remain in the same state until element time is off!
            }
            break;

    case INTER_ELEMENT:
            //if ((p_keyermode != NONSQUEEZE) && (millis() < latencytimer)) {     // or should it be p_keyermode > 2 ? Latency for Ultimatic mode?
            if (millis() < latencytimer) {
              if (keyerControl & DIT_LAST)       // last element was a dit
                    updatePaddleLatch(false, dah);  // not sure here: we only check the opposite paddle - should be ok for Curtis B
              else
                    updatePaddleLatch(dit, false);
            }
            else {
                updatePaddleLatch(dit, dah);          // latch paddle state while between elements
                if (millis() >= ktimer) {               // at end of INTER-ELEMENT
                    if (MorsePreferences::pliste[posCurtisMode].value == ULTIMATIC)
                        ultimaticSelect(dit, dah);      // Ultimatic decides its own way, see above
                    switch(keyerControl) {
                          case 3:                                         // both paddles are latched
                          case 7:
                                  switch (MorsePreferences::pliste[posCurtisMode].value) {
                                      case STRAIGHTKEY: break;
                                      case NONSQUEEZE:  if (DIT_FIRST)                      // when first element was a DIT
                                                               setDITstate();            // next element is a DIT again
                                                        else                                // but when first element was a DAH
                                                               setDAHstate();            // the next element is a DAH again!
                                                        break;
                                      case ULTIMATIC:   if (DIT_LAST_CLOSED)                 // not normally reached: ultimaticSelect()
                                                               setDITstate();            // sets at most one latch bit. Kept so that
                                                        else                                // the mode still behaves if that ever
                                                               setDAHstate();            // changes, rather than falling through to
                                                        break;                              // the iambic default below.
                                      default:          if (keyerControl & DIT_LAST)     // Iambic: last element was a dit - this is case 7, really
                                                            setDAHstate();               // next element will be a DAH
                                                        else                                // and this is case 3 - last element was a DAH
                                                            setDITstate();               // the next element is a DIT
                                   }
                                   break;
                                                                          // dit only is latched, regardless what was last element
                          case 1:
                          case 5:
                                   setDITstate();
                                   break;
                                                                          // dah only latched, regardless what was last element
                          case 2:
                          case 6:
                                   setDAHstate();
                                   break;
                                                                          // none latched, regardless what was last element
                          case 0:
                          case 4:
                                   keyerState = IDLE_STATE;               // we are at the end of the character and go back into IDLE STATE
                                   displayDecodedMorse(keyerTable.retrieveSymbol(), true);                        // display the decoded morse character(s)

                                   if (morseState == loraTrx || morseState == wifiTrx)
                                      cwForTx(0);

                                   ++charCounter;                         // count this character
                                   // if we have seen 12 chars since changing speed, we write the config to preferences (speed and left & right thresholds)
                                   if (charCounter == 12 && !isWinKeyerMode(morseState)) {   // WinKeyer: nothing reaches NVS (D7)
                                        MorsePreferences::fireCharSeen(false);
                                   }
                                   if (MorsePreferences::pliste[posACS].value > 0)
                                        acsTimer = millis() + (MorsePreferences::pliste[posACS].value + 1) * ditLength; // prime the ACS timer
                                   if (morseState == morseKeyer || morseState == loraTrx || morseState == wifiTrx || morseState == morseTrx
                                       || morseState == kipKeyer || isWinKeyerMode(morseState))
                                      // interWordTimer = millis() + 5*ditLength;
                                      interWordTimer = millis() + ditLength * (practiceMode() ? practiceWordGap : MorsePreferences::pliste[posInterWordSpace].value -1);
                                   else if (morseState == echoTrainer) {
                                       echoLastCharAt = millis();                                                          // trainer/result duration
                                       interWordTimer = echoLastCharAt + 2*interCharacterSpace + ditLength + interWordSpace/8;   // waiting for end of word in echo trainer
                                   }
                                   else
                                       interWordTimer = millis() + interWordSpace;  // prime the timer to detect a space between characters
                                                                              // nominally 7 dit-lengths, but we are not quite so strict here in keyer or TrX mode,
                                                                              // use the extended time in echo trainer mode to allow longer space between characters,
                                                                              // like in listening
                                   keyerControl = 0;                          // clear all latches completely before we go to IDLE
                                   ultDitMemory = ultDahMemory = false;       // nothing may be left pending either
                          break;
                    } // switch keyerControl : evaluation of flags
                }
            } // end of INTER_ELEMENT
  } // end switch keyerState - end of state machine

  if (keyerControl & 3)                                               // any paddle latch?
    return true;                                                      // we return true - we processed a paddle press
  else
    return false;                                                     // when paddle latches are cleared, we return false
} /////////////////// end function doPaddleIambic()



//// this function checks the paddles (touch or external), returns true when a paddle has been activated,
///// and sets the global variable leftKey and rightKey accordingly


boolean checkPaddles() {
  //long int timer = micros();
  static boolean oldL = false, newL, oldR = false, newR;
  int left, right;
  static long lTimer = 0, rTimer = 0;
  const int debDelay = 512;       // debounce time = 0,512  ms

  /* internal and external paddles are now working in parallel - the parameter p_useExtPaddle is used to indicate reverse polarity of external paddle
  */
  left = MorsePreferences::pliste[posExtPddlPolarity].value ? rightPin : leftPin;
  right = MorsePreferences::pliste[posExtPddlPolarity].value ? leftPin : rightPin;
#ifdef CONFIG_CN3_PADDLE
  if (MorsePreferences::cn3Mechanical) {
    // CN3 in mechanical mode: read IO4/IO5 as active-low digital inputs (INPUT_PULLUP set in
    // initSensors()); no touch FSM. Pin mapping matches the touch assignment (pin2 = left, pin3 =
    // right); dit/dah orientation is handled downstream by posPolarity, exactly as for touch.
    newL = !digitalRead(LEFT);
    newR = !digitalRead(RIGHT);
  } else
#endif
  {
    sensor = readSensors(LEFT, RIGHT, false);
    newL = (sensor >> 1);
    newR = (sensor & 0x01);
  }
                                                          // read external paddle presses
  newL = newL | (!digitalRead(left)) ;                    // tip (=left) always, to be able to use straight key to initiate echo trainer etc
  if (MorsePreferences::pliste[posCurtisMode].value != STRAIGHTKEY) {
      newR = newR | (!digitalRead(right)) ;               // ring (=right) only when in straight key mode, to prevent continuous activation
  }                                                       // when used with a 2-pole jack on the straight key

  if ((MorsePreferences::pliste[posCurtisMode].value == NONSQUEEZE) && newL && newR)
    return (leftKey || rightKey);

  if (newL != oldL)
      lTimer = micros();
  if (newR != oldR)
      rTimer = micros();
  if (micros() - lTimer > debDelay)
      if (newL != leftKey)
          leftKey = newL;
  if (micros() - rTimer > debDelay)
      if (newR != rightKey)
          rightKey = newR;

  oldL = newL;
  oldR = newR;
#ifdef CONFIG_USB_HOSTIO
  if (morseState == morseKeyer) {                                     // USB MIDI notes 20 (dit) / 21 (dah)
    bool swap = MorsePreferences::pliste[posPolarity].value == 0;     // same swap as the keyer applies
    MorseUsbIO::paddles(swap ? rightKey : leftKey, swap ? leftKey : rightKey);
  }
#endif
  return (leftKey || rightKey);
}

///
/// Keyer subroutines
///

// update the paddle latches in keyerControl
void updatePaddleLatch(boolean dit, boolean dah)
{
    if (dit || dah)
      MorseOutput::resetTOT();          // explicit TOT reset on paddle activity (was implicit via screen updates)
    if (dit)
      keyerControl |= DIT_L;
    if (dah)
      keyerControl |= DAH_L;
}

// clear the paddle latches in keyer control
void clearPaddleLatches ()
{
    keyerControl &= ~(DIT_L + DAH_L);   // clear both paddle latch bits
}

// functions to set DIT and DAH keyer states
void setDITstate() {
  keyerState = DIT;
  keyerTable.recordDit();
  if (morseState == loraTrx || morseState == wifiTrx)
      cwForTx(1);                         // build compressed string for LoRa & Wifi
}

void setDAHstate() {
  keyerState = DAH;
  keyerTable.recordDah();
  if (morseState == loraTrx || morseState == wifiTrx)
      cwForTx(2);
}


/// function to read sensors:
/// read both left and right twice, repeat reading if it returns 0
/// return a binary value, depending on a (adaptable?) threshold:
/// 0 = nothing touched,  1= right touched, 2 = left touched, 3 = both touched
/// binary:   00          01                10                11

uint8_t readSensors(int left, int right, boolean init) {
#ifdef TOUCHPADDLES_DISABLED
  return 0;
#else
  //long int timer = micros();
  //static boolean first = true;
  touch_value_t v, lValue, rValue;

  while ( !(v=touchRead(left)) )
    ;                                       // ignore readings with value 0
  lValue = v;
   while ( !(v=touchRead(right)) )
    ;                                       // ignore readings with value 0
  rValue = v;
  if (init == false) {
    if (sizeof(touch_value_t) < 4) {     // pre ESP32-S2/S3 chips use touch values below 32bit so calibration is needed
      if (lValue < (MorsePreferences::tLeft+10))     {           //adaptive calibration
          MorsePreferences::tLeft = ( 7*MorsePreferences::tLeft +  ((lValue+lUntouched) / SENS_FACTOR) ) / 8;
      }
      if (rValue < (MorsePreferences::tRight+10))     {           //adaptive calibration
          MorsePreferences::tRight = ( 7*MorsePreferences::tRight +  ((rValue+rUntouched) / SENS_FACTOR) ) / 8;
      }
      return ( lValue < MorsePreferences::tLeft ? 2 : 0 ) + (rValue < MorsePreferences::tRight ? 1 : 0 );
    } else { // ESP32-S2 & S3
      return ( lValue > MorsePreferences::tLeft ? 2 : 0 ) + (rValue > MorsePreferences::tRight ? 1 : 0 );
    }
  } else {
    //DEBUG("@1464: tLeft: " + String(MorsePreferences::tLeft));
    //lValue -=25; rValue -=25;
    //DEBUG("@1466: lValue, rValue: " + String (lValue) + " " + String(rValue));
    if (sizeof(touch_value_t) < 4) {
        if (lValue < 32 || rValue < 32)
          return 3;
        else
          return 0;
          }
    else {
        if (lValue > 40000 || rValue > 40000) // TOUCH SENSITIVITY for S3 - was 85000
          return 3;
        else
          return 0;
    }
  }
#endif
}


void initSensors() {
#ifdef CONFIG_CN3_PADDLE
  if (MorsePreferences::cn3Mechanical) {
    // mechanical CN3: no touch calibration. Claim IO4/IO5 as active-low digital inputs for
    // the session — checkKey()'s boot-time touchRead probe leaves them configured as touch
    // pads, so this pinMode (after that probe) is what checkPaddles() relies on.
    pinMode(LEFT,  INPUT_PULLUP);
    pinMode(RIGHT, INPUT_PULLUP);
    return;
  }
#endif
#ifndef TOUCHPADDLES_DISABLED
  touch_value_t v;
  lUntouched = rUntouched = 60;       /// new: we seek minimum
  for (int i=0; i<8; ++i) {
      while ( !(v=touchRead(LEFT)) )
        ;                                       // ignore readings with value 0
        lUntouched += v;
        //lUntouched = _min(lUntouched, v);
       while ( !(v=touchRead(RIGHT)) )
        ;                                       // ignore readings with value 0
        rUntouched += v;
        //rUntouched = _min(rUntouched, v);
  }
  lUntouched /= 8;
  rUntouched /= 8;
  if (sizeof(touch_value_t) < 4) { // ESP32 pre S2/S3
    MorsePreferences::tLeft = lUntouched - 9;
    MorsePreferences::tRight = rUntouched - 9;
  } else { // fixed threshold works fine on ESP32 S2&S3 due to 32 bit value ranges
   // MorsePreferences::tLeft = lUntouched + 10000;
   //MorsePreferences::tRight = rUntouched + 10000;
    MorsePreferences::tLeft = lUntouched + 3000;
    MorsePreferences::tRight = rUntouched + 3000;
  }
#endif
}


String getRandomWord(uint8_t lengthPref) {      //// a random English word for the Word Length setting (posWordLength values)
    if (kochActive)
        return koch.getRandomWord();               // filtered by Koch.createWords(), Word Length included
    uint8_t minLen, maxLen;
    MorsePreferences::wordLengthLimits(lengthPref, minLen, maxLen);
#ifdef CONFIG_ENGLISH_OXFORD
    return getEnglishWord(minLen, maxLen);
#else
    // the short list is sorted by length, longest first; WORDS_POINTER[n] = first word of length n (0 = all)
    int first = minLen > 1 ? 0 : EnglishWords::WORDS_POINTER[maxLen > 7 ? 0 : maxLen];
    int last = minLen > 1 ? EnglishWords::WORDS_POINTER[minLen - 1] : EnglishWords::WORDS_NUMBER_OF_ELEMENTS;
    return EnglishWords::words[random(first, last)];
#endif
}

String getRandomAbbrev( int maxLength) {        //// give me a random CW abbreviation , max maxLength chars long (1-5 = 2-6) - 0 returns any length
    if (maxLength > 5)
      maxLength = 0;
    else if (maxLength != 0)
      ++maxLength;
    if (kochActive)
        return koch.getRandomAbbrev();
    else
        return Abbrev::abbreviations[random(Abbrev::ABBREV_POINTER[maxLength], Abbrev::ABBREV_NUMBER_OF_ELEMENTS)];
}

// we use substrings as char pool for trainer mode
  // SANK will be replaced by <as>, <ka>, <kn> and <sk> (the 2nd letter is the key)
  // Options:
  //    0: a9?<> = CWchars; all of them; same as Koch 45+
  //    1: a = CWchars.substring(0,26);
  //    2: 9 = CWchars.substring(26,36);
  //    3: ? = CWchars.substring(36,45);
  //    4: <> = CWchars.substring(44,51);
  //    5: a9 = CWchars.substring(0,36);
  //    6: 9? = CWchars.substring(26,45);
  //    7: ?<> = CWchars.substring(36,51);
  //    8: a9? = CWchars.substring(0,45);
  //    9: 9?<> = CWchars.substring(26,51);
  //  {OPT_ALL, OPT_ALPHA, OPT_NUM, OPT_PUNCT, OPT_PRO, OPT_ALNUM, OPT_NUMPUNCT, OPT_PUNCTPRO, OPT_ALNUMPUNCT, OPT_NUMPUNCTPRO}


String getRandomChars(int maxLength, int option) {
    static char buf[8];         // max 6 chars + null
    int s = 0, e = 51;
 
    if (maxLength > 6) {
        maxLength = random(2, maxLength - 3);
    }
 
    // "Practice Set" — device-picked pool (CW Generator/Echo Trainer "Practice Set"
    // leaves), independent of kochActive/the Koch Trainer entirely; guaranteed
    // non-empty here since the menu only sets usePracticeChars after checking that.
    if (MorsePreferences::usePracticeChars) {
        String result; result.reserve(7);
        const String& pool = MorsePreferences::practiceCharSet;
        for (int i = 0; i < maxLength; ++i)
            result += pool.charAt(random(pool.length()));
        return result;
    }

    // Koch paths — these return String from methods in MorsePreferences.cpp.
    // We can't avoid that heap allocation (it's in another file), but we
    // avoid the per-character += allocations in the non-Koch path below.
    if (kochActive) {
        if (option == OPT_KOCH_ADAPTIVE)
            return koch.getAdaptiveChar(maxLength);
        else
            return koch.getRandomChar(maxLength);
    }
 
    switch (option) {
        case OPT_NUM: case OPT_NUMPUNCT: case OPT_NUMPUNCTPRO: s = 26; break;
        case OPT_PUNCT: case OPT_PUNCTPRO:                      s = 36; break;
        case OPT_PRO:                                            s = 44; break;
        default:                                                 s = 0;  break;
    }
    switch (option) {
        case OPT_ALPHA:                                          e = 26; break;
        case OPT_ALNUM: case OPT_NUM:                            e = 36; break;
        case OPT_ALNUMPUNCT: case OPT_NUMPUNCT: case OPT_PUNCT:  e = 45; break;
        default:                                                 e = 51; break;
    }
 
    int len = (maxLength > 6) ? 6 : maxLength;

    // Practice Chars Boost (posRandomBoost): raise the odds that characters from
    // the "Practice Set" (practiceCharSet) come up in this plain Random
    // Characters draw. Strictly intersected with [s,e) - the subset the user
    // picked via "Random Groups" - so a practice char outside that subset
    // (e.g. a digit while "Alpha" is active) never leaks in; it simply has no
    // effect, exactly as if the boost preference were off.
    //
    // NOTE: this is an exact weighted draw, a different mechanism from the
    // bounded rejection sampling Koch::getRandomChar()/getAdaptiveChar() use
    // for the same preference (MorsePreferences.cpp) - that path redraws
    // rather than reweights, specifically to leave Koch's own weighting
    // untouched. The two are NOT calibrated against each other; keep the
    // multiplier here and the attempt count there tuned independently.
    uint8_t boostLevel = MorsePreferences::pliste[posRandomBoost].value;
    if (boostLevel && MorsePreferences::practiceCharSet.length()) {
        static const uint8_t boostMultiplier[] = {3, 8};      // Moderate, Strong
        uint8_t mult = boostMultiplier[boostLevel - 1];
        const String& pool = MorsePreferences::practiceCharSet;
        uint8_t weight[51];             // e-s <= 51 (OPT_ALL is the widest range)
        int totalWeight = 0;
        for (int i = s; i < e; ++i) {
            weight[i - s] = (pool.indexOf(CWchars[i]) >= 0) ? mult : 1;
            totalWeight += weight[i - s];
        }
        for (int i = 0; i < len; ++i) {
            int roll = random(totalWeight);
            int j = 0;
            while ((roll -= weight[j]) >= 0)
                ++j;
            buf[i] = CWchars[s + j];
        }
        buf[len] = '\0';
        return String(buf);
    }

    for (int i = 0; i < len; ++i)
        buf[i] = CWchars[random(s, e)];
    buf[len] = '\0';

    return String(buf);     // one allocation for the return value
}
 
// IMPROVEMENT: old code did up to 6 heap reallocs (one per += in the loop).
// New code: zero heap work during the loop, one String construction at return.
 

// Helper: read a PrefixEntry from PROGMEM
static void readPrefix(int index, char* buf, uint8_t* cont, uint8_t* weight, uint8_t* flags) {
    memcpy_P(buf, prefixTable[index].prefix, 5);
    *cont   = pgm_read_byte(&prefixTable[index].continent);
    *weight = pgm_read_byte(&prefixTable[index].weight);
    *flags  = pgm_read_byte(&prefixTable[index].flags);
}

// Draw the call-area digit for a prefix entry by its digit weights (how often each
// digit occurs on the air - OE3 far more than OE7, OE0 never). Returns 0 when the
// entry takes no digit: its base is the whole prefix (3B8, KH6, I1 -> I1ABC).
static char pickAreaDigit(int index) {
    uint8_t w[10];
    uint16_t sum = 0;
    for (int i = 0; i < 5; i++) {
        uint8_t b = pgm_read_byte(&prefixTable[index].digits[i]);
        w[2 * i]     = b & 0x0F;
        w[2 * i + 1] = b >> 4;
        sum += w[2 * i] + w[2 * i + 1];
    }
    if (sum == 0)
        return 0;
    int r = random(0, sum);
    for (int d = 0; d < 10; d++)
        if ((r -= w[d]) < 0)
            return '0' + d;
    return 0;                                         // not reached
}

// Map preference value (0-6) to continent bitmask
static uint8_t getContinentMask(uint8_t prefValue) {
    static const uint8_t masks[] = {
        CONT_ALL, CONT_EU, CONT_NA, CONT_SA, CONT_AF, CONT_AS, CONT_OC
    };
    return (prefValue <= 6) ? masks[prefValue] : CONT_ALL;
}
 
// Continent (CONT_* bitmask) and CQ zone (1-40) of the prefix chosen by
// the most recent getRandomCall(). The QSO Bot reads these to pick a
// summit/park reference on the same continent as the bot's generated
// callsign, and to give a realistic CQ-zone exchange in CQ WW. Default
// to CONT_ALL / 0 for the fallback (no-matching-prefix) path.
uint8_t lastGeneratedCallContinent = CONT_ALL;
uint8_t lastGeneratedCallCqZone    = 0;

// The prefix part of a call sign - the base prefix plus its call-area digit (oe3, kd9,
// vk2, 3b8) - written lowercase to call[0..]; returns its length. Calls Region and
// Call Prefixes apply; maxLength is getRandomCall()'s (0 = no limit). getRandomCall()
// adds the suffix, getRandomPrefix() uses it as it is; vkzl tells which of the two
// generators made it (the VK/ZL one has its own suffix lengths).
static int buildRandomPrefix(char* call, int maxLength, bool &vkzl) {
    int pos = 0;
    uint8_t contMask;
    uint8_t contPref = MorsePreferences::pliste[posCallContinent].value;
    // "max. 3 characters" asks for one of the handful of 3-character calls, which
    // exist only in a few NA/EU prefixes - so every region setting is deliberately
    // ignored in that case (contMask = CONT_ALL below, and the manual says so).
    // VK/ZL follows the same rule instead of being a silent exception: there is no
    // 3-character VK or ZL call, so honouring the region here would either produce
    // a call that breaks the length the user asked for, or nothing at all.
    vkzl = (contPref == 7) && (maxLength != 1);
    // Get filter settings
    if (maxLength != 1)     /// means the max call length is not 3 
        contMask = vkzl ? CONT_OC : getContinentMask(contPref);
    else                    /// maxLength == 1 means we want a 3-character call; these only exist in NA and EU, so we include those two.
        contMask = CONT_ALL;
    // "Common" = the prefix's country entry was heard often enough in the real call
    // data (PFX_COMMON, set by the table generator at the old weight threshold of 81 -
    // Claude recommended 2 but that gave way too many rare prefixes).
    bool commonOnly  = (MorsePreferences::pliste[posCallCommon].value == 1);
 
    // --- VK/ZL custom generator ---
    if (vkzl) {
        // VK/ZL weighted area generator
        // Overall: 85% VK, 15% ZL
        bool isVK = (random(0, 100) < 85);
        int area;
        if (isVK) {
            // VK area weights: 0=1,1=10,2=20,3=20,4=15,5=10,6=5,7=15,8=3,9=1
            int r = random(0, 100);
            if      (r < 1)  area = 0;
            else if (r < 11) area = 1;
            else if (r < 31) area = 2;
            else if (r < 51) area = 3;
            else if (r < 66) area = 4;
            else if (r < 76) area = 5;
            else if (r < 81) area = 6;
            else if (r < 96) area = 7;
            else if (r < 99) area = 8;
            else             area = 9;
            call[pos++] = 'v';
            call[pos++] = 'k';
        } else {
            // ZL area weights: 1=35,2=35,3=20,4=10
            int r = random(0, 100);
            if      (r < 35) area = 1;
            else if (r < 70) area = 2;
            else if (r < 90) area = 3;
            else             area = 4;
            call[pos++] = 'z';
            call[pos++] = 'l';
        }
        call[pos++] = '0' + area;
        lastGeneratedCallContinent = CONT_OC;
        lastGeneratedCallCqZone    = isVK ? 29 : 32;
        return pos;
    }

    // --- Weighted random prefix selection (two-pass) ---
 
    // Pass 1: sum weights of matching entries
    uint32_t totalWeight = 0;
    char pfxBuf[5];
    uint8_t cont, weight, flags;
    int maxPfxLen = (maxLength > 0) ? maxLength : 99;
 
    for (int i = 0; i < PREFIX_COUNT; i++) {
        readPrefix(i, pfxBuf, &cont, &weight, &flags);
        if (!(cont & contMask)) continue;
        if (commonOnly && !(flags & PFX_COMMON)) continue;
        if ((int)strlen(pfxBuf) > maxPfxLen) continue;
        totalWeight += weight;
    }
 
    // Fallback if no matching prefixes (e.g., AN with common filter)
    if (totalWeight == 0) {
        lastGeneratedCallContinent = CONT_ALL;
        lastGeneratedCallCqZone    = 0;
        // old-style random prefix: a letter and a digit
        call[pos++] = 'a' + random(0, 26);
        call[pos++] = '0' + random(0, 10);
        return pos;
    }
 
    // Pass 2: weighted random selection
    uint32_t pick = random(0, totalWeight);
    uint32_t cumulative = 0;
    int chosen = 0;
 
    for (int i = 0; i < PREFIX_COUNT; i++) {
        readPrefix(i, pfxBuf, &cont, &weight, &flags);
        if (!(cont & contMask)) continue;
        if (commonOnly && !(flags & PFX_COMMON)) continue;
        if ((int)strlen(pfxBuf) > maxPfxLen) continue;
        cumulative += weight;
        if (cumulative > pick) {
            chosen = i;
            break;
        }
    }
 
    // Read chosen prefix
    readPrefix(chosen, pfxBuf, &cont, &weight, &flags);
    lastGeneratedCallContinent = cont;
    lastGeneratedCallCqZone    = pgm_read_byte(&prefixTable[chosen].cqZone);

    // Copy prefix (lowercase for consistency with CW generator - uppercase single
    // characters are prosign codes)
    for (int i = 0; pfxBuf[i]; i++) {
        char c = pfxBuf[i];
        if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';  // lowercase
        call[pos++] = c;
    }
    // The call-area digit between prefix letters and suffix letters ("9A" -> "9a1",
    // "OE" -> "oe3"), unless the base already is the whole prefix ("3B8", "I1")
    char digit = pickAreaDigit(chosen);
    if (digit)
        call[pos++] = digit;
    return pos;
}

String getRandomCall(int maxLength) {
    static char call[16];
    bool vkzl;
    int pos = buildRandomPrefix(call, maxLength, vkzl);

    // --- Build the call sign ---
    if (vkzl) {
        // Suffix: 30% two letters, 70% three letters
        int suffixLen = (random(0, 10) < 3) ? 2 : 3;
        for (int i = 0; i < suffixLen; i++)
            call[pos++] = 'a' + random(0, 26);
        call[pos] = '\0';
        return String(call);
    }

    // Determine max total length
    int maxTotal;
    if (maxLength == 0)       maxTotal = 10;    // unlimited
    else if (maxLength > 4)   maxTotal = 6;
    else                      maxTotal = maxLength + 2;  // same mapping as before
 
    // Calculate suffix length (1-3 letters)
    int suffixSpace = maxTotal - pos;
    if (suffixSpace < 1) suffixSpace = 1;
    if (suffixSpace > 3) suffixSpace = 3;
 
    int suffLen;
    if (maxLength == 0) {
        // Unlimited: weighted random, prefer 2-3 letters
        suffLen = random(1, 4);
        if (suffLen == 1 && random(0, 3) != 0)
            suffLen = random(2, 4);
    } else {
        suffLen = suffixSpace;
    }
 
    // Generate random suffix letters
    while (suffLen-- > 0 && pos < 12) {
        call[pos++] = 'a' + random(0, 26);
    }
 
    // Rare /p or /m (only in unlimited mode)
    if (maxLength == 0 && random(0, 8) == 0) {
        call[pos++] = '/';
        call[pos++] = (random(0, 2) ? 'm' : 'p');
    }
 
    call[pos] = '\0';
    return String(call);
}

String getRandomPrefix() {      //// a random prefix (oe3, kd9, vk2): the start of a call sign up to its call-area digit; Calls Region and Call Prefixes apply, Length Calls does not
    static char pfx[8];
    bool vkzl;
    int pos = buildRandomPrefix(pfx, 0, vkzl);
    pfx[pos] = '\0';
    return String(pfx);
}

// The prefix-table entry a call sign comes from, for qso_content's placeOf() (the country, region and CQ zone
// of a Random QSO station or the QSO Bot): the longest base prefix the call starts with - followed by a
// call-area digit, unless the entry is a whole prefix (3B8, KH6) - and among the entries of one base (UA in
// Europe and in Asia) the one that draws that digit. *area = the digit ('\0' for a whole prefix), *zone = the
// entry's CQ zone; -1 when no entry fits.
int prefixEntryOf(const char* call, char* area, uint8_t* zone) {
    const int len = strlen(call);
    char pfx[5];
    uint8_t cont, weight, flags;
    for (int n = 4; n >= 1; n--) {
        if (n > len)
            continue;
        int fallback = -1;
        for (int i = 0; i < PREFIX_COUNT; i++) {
            readPrefix(i, pfx, &cont, &weight, &flags);
            if ((int) strlen(pfx) != n)
                continue;
            int k = 0;
            while (k < n && toupper((unsigned char) call[k]) == pfx[k])
                k++;
            if (k < n)
                continue;
            uint8_t digits[5];
            uint16_t sum = 0;
            for (int b = 0; b < 5; b++)
                sum += (digits[b] = pgm_read_byte(&prefixTable[i].digits[b]));
            const char d = call[n];
            if (sum == 0) {                                   // a whole prefix: 3B8AB
                *area = '\0';
                *zone = pgm_read_byte(&prefixTable[i].cqZone);
                return i;
            }
            if (d < '0' || d > '9')
                continue;
            const uint8_t b = digits[(d - '0') / 2];
            if ((d - '0') % 2 ? b >> 4 : b & 0x0F) {           // this entry draws the digit
                *area = d;
                *zone = pgm_read_byte(&prefixTable[i].cqZone);
                return i;
            }
            if (fallback < 0)
                fallback = i;
        }
        if (fallback >= 0) {                                  // a digit no entry draws (vk9 from the VK/ZL generator)
            *area = call[n];
            *zone = pgm_read_byte(&prefixTable[fallback].cqZone);
            return fallback;
        }
    }
    return -1;
}

// Random QSO (MorseQsoGen) draws its stations from here, so they follow Length Calls, Calls Region and Call
// Prefixes like the Call Signs entry; the continent and CQ zone come along for the name, QTH and contest exchange.
void qsoGenRandomCall(char* out, size_t cap, uint8_t& continent, uint8_t& cqZone) {
    String call = getRandomCall(MorsePreferences::pliste[posCallLength].value);
    strlcpy(out, call.c_str(), cap);
    for (char* p = out; *p; p++)
        *p = tolower((unsigned char) *p);
    continent = lastGeneratedCallContinent;
    cqZone    = lastGeneratedCallCqZone;
}
  
/////// generate CW representations from its input string
/////// CWchars = "abcdefghijklmnopqrstuvwxyz0123456789.,:-/=?@+SANKEäöüH";

// Since CWword is still a global String, we still return a String. But we
// build it in a static char[] first — one final String construction instead
// of dozens of += reallocations.
 
String generateCWword(const String& symbols) {    // Max CW word: 14 chars × (7 elements + 1 separator) + margin = ~128 bytes
    static char buf[160];
    int pos = 0;
 
    int l = symbols.length();
 // DEBUG("@1673: symbols: " + symbols);
    for (int i = 0; i < l; ++i) {
        char c = symbols.charAt(i);
 
        int pointer = indexOfConstStr(CWchars, c);
        if (pointer < 0) continue;                   // skip unknown chars (safety)
 
        byte NoE     = pool[pointer][1];             // number of elements
        byte bitMask = pool[pointer][0];             // dit/dah bitmask
 
        for (int j = 0; j < NoE; ++j) {
            if (pos >= (int)sizeof(buf) - 2) goto done;  // overflow protection
            buf[pos++] = (bitMask & B10000000) ? '2' : '1';
            bitMask <<= 1;
        }
        buf[pos++] = '0';                            // inter-character separator
    }
    if (pos > 0) --pos;                              // remove trailing '0'
done:
    buf[pos] = '\0';
 // DEBUG("@1693: generated CW: " + String(buf));
    return String(buf);    // one heap allocation for the final result
}
 
// WHY THIS IS BETTER:
//   Old code: for a 5-letter word with average 3 elements each, that's
//   5×3 = 15 calls to result += "1"/"2" plus 5 calls to result += "0".
//   Each += may realloc. That's up to 20 heap operations.
//   New code: zero heap operations during the loop, one String construction
//   at the end.
 

//Returns the index of the first occurence of char c in char* string. If not found -1 is returned. sort of equiv to String.indexOf()
int indexOfConstStr(const char* string, char c) {
    char *e = strchr(string, c);
    if (e == NULL) {
        return -1;
    }
    return (int)(e - string);
}

void generateCW () {          ////// this is called from loop() (frequently!)  and generates CW  ////////////////////////////

  static int l;
  static char c;
  boolean silentEcho;

#ifdef CONFIG_AUDIO_A11Y
  // Hold the CW generator silent while a voice clip is playing. Both audio paths share
  // one I2S pipeline on the Pocket, so a generator that keeps calling pwmTone / pwmNoTone
  // through a clip fights the mixer and produces clicks instead of CW. Gate on KEY_UP
  // only, not on KEY_DOWN: an active dit or dah must be allowed to complete its natural
  // key-off, otherwise the tone hangs on until speech ends. Once we land in KEY_UP we
  // stay here (returning early) until MorseVoice::isSpeaking() clears; then the state
  // machine advances the next element as usual. Reported by a blind operator (2026-09-11).
  if (MorseVoice::isSpeaking() && generatorState == KEY_UP)
      return;
#endif

  switch (generatorState) {                                             // CW generator state machine - key is up or down
    case KEY_UP:
            if (millis() < genTimer)                                    // not yet at end of the pause: just wait
                return;                                                 // therefore we return to loop()
             // here we continue if the pause has been long enough
            if (startFirst == true) {
                CWword = ""; CWwordPos = 0;
            }
            l = CWword.length() - CWwordPos;
            if (l<=0)  {                                               // fetch a new word if we have an empty word
                if (clearText.length() > 0) {                          // text is left only when displaying word by word (by char consumes it)
                  //DEBUG("Text left: " + clearText);

                if (MorsePreferences::pliste[posGeneratorDisplay].value == DISPLAY_BY_WORD &&
                    (morseState == loraTrx || morseState == wifiTrx || morseState == morseGenerator || playCW == true))
                  {
                      displayGeneratedMorse(
                          (morseState == morseGenerator && !frameWordForDisplay) ? REGULAR : BOLD,
                          cleanUpProSigns(clearText));
                      // The word is shown: consume it. In LoRa/WiFi Trx, fetchNewWord() returns without touching
                      // clearText while no packet is waiting, so a word left here was shown again on every loop()
                      // pass - the screen filled with the last received word, silently, until the next packet.
                      clearText = "";
                  }
                }
                fetchNewWord();
                if (CWword.length() - CWwordPos <= 0)                         // we really should have something here - unless in trx mode or in a pause; in this case return
                  return;
                if ((morseState == echoTrainer)) {
                  displayGeneratedMorse(REGULAR, "\n");
                }
            }
            c = CWword[CWwordPos++];                                            // retrieve next element from CWword; if 0, we were at end of character
            if (c == '0' || CWwordPos >= (int)CWword.length())    {                      // a character just had been finished //// is there an error here?
                   if (c == '0') {
                      c = CWword[CWwordPos++];                                 // retrieve next element from CWword;
                      if (morseState == morseGenerator && MorsePreferences::pliste[posLoraCwTransmit].value >= 1)
                          cwForTx(0);                             // send end of character to transmit buffer
                      }
            }   /// at end of character

            //// insert code here for outputting only on display, and not as morse characters - for echo trainer
            //// genTimer vy short (1ms?)
            //// no keyOut()
            if (morseState == echoTrainer && MorsePreferences::pliste[posEchoDisplay].value == DISP_ONLY)
                genTimer = millis() + 2;      // very short timing
            else if (morseState != loraTrx && morseState != wifiTrx)
                genTimer = millis() + (c == '1' ? ditLength : dahLength);       // start a dit or a dah: full length, keyOut()'s waits cancel over a mark
            else
                genTimer = millis() + (c == '1' ? rxDitLength : rxDahLength);
            if (morseState == morseGenerator && MorsePreferences::pliste[posLoraCwTransmit].value >= 1)             // send the element to transmit buffer
                c == '1' ? cwForTx(1) : cwForTx(2) ;
            /// if Koch learn character or Koch preview we show dit or dah
            if (generatorMode == KOCH_LEARN || generatorMode == KOCH_PREVIEW)
                displayGeneratedMorse(BOLD, c == '1' ? "."  : "-");
            silentEcho = (morseState == echoTrainer && MorsePreferences::pliste[posEchoDisplay].value == DISP_ONLY); // echo mode with no audible prompt

            if (silentEcho || stopFlag)                                             // we finished maxSequence and so do start output (otherwise we get a short click)
              ;
            else  {
#ifdef CONFIG_USB_HOSTIO
                if (morseState == morseKeyer && playCW)          // a memory taps the USB MIDI paddles like a person
                    MorseUsbIO::element(c != '1', c == '1' ? ditLength : dahLength);
#endif
                keyOut(true, (morseState != loraTrx && morseState != wifiTrx), pitch(), MorsePreferences::sidetoneVolume);
            }
            generatorState = KEY_DOWN;                              // next state = key down = dit or dah

            break;
    case KEY_DOWN:
#ifdef CONFIG_USB_HOSTIO
            MorseUsbIO::service();                                  // lift a memory's paddle tap on time
#endif
            if (millis() < genTimer)                                // if not at end of key down we need to wait, so we just return to loop()
                return;
            //// otherwise we continue here; stop keying,  and determine the length of the following pause: inter Element, interCharacter or InterWord?

           keyOut(false, (morseState != loraTrx && morseState != wifiTrx), 0, 0);
            // The space starts now, at key-up - not after dispGeneratedChar() below: drawing a character (and,
            // at a word start, a pre-emptive line wrap with its scroll) takes tens of ms on the display, and
            // timing the space from millis() after it added that to every character and word space. Measured
            // 2026-11-08 on keyer-memory playback at 20 WpM: 4 dits between characters, 8 between words, ~18 WpM.
            const unsigned long keyUpAt = millis();
            if (CWwordPos >= (int)CWword.length())   {                                 // we just ended the the word, ...  //// intercept here in Echo Trainer mode or autoStop mode
              if (morseState == morseGenerator)
                    autoStop = MorsePreferences::pliste[posAutoStop].value ? halt : nextword;
                dispGeneratedChar();
                // protocol 1.6: a client's cw/play is done with its last element, not after the word space that
                // fetchNewWord() would wait out before finding the buffer empty (that would make every typed-copy
                // latency look a word space too long). After dispGeneratedChar(), so a Serial Output echo of the
                // last character still comes before the event.
                if (playCW && playCWDoneOwed && !playCWHasMore())
                    cwPlayDone(false);
                if (morseState == echoTrainer) {
                    switch (echoTrainerState) {
                        case START_ECHO:  echoTrainerState = SEND_WORD;
                                          genTimer = millis() + 300 + interCharacterSpace + interWordSpace / 8;
                                          //DEBUG("@1551: wait_time_1: " + String (genTimer - millis()));

                                          break;
                        case REPEAT_WORD:
                                          // fall through
                        case SEND_WORD:   if (echoStop)
                                                break;
                                          else {
                                                echoTrainerState = GET_ANSWER;
                                                echoPromptEndAt = millis();         // trainer/result latency starts here
                                                echoFirstKeyAt = 0;
                                                if (MorsePreferences::pliste[posEchoDisplay].value != CODE_ONLY) {
                                                    displayGeneratedMorse(REGULAR, " ");
                                                    displayGeneratedMorse(INVERSE_REGULAR, ">");
                                                }
                                                ++repeats;
                                                genTimer = millis() + 1400 + interCharacterSpace + interWordSpace / 3;   // Echo Think T. is added in doPaddleIambic()'s GET_ANSWER deadline only
 
                                                // Apply response speed limit
                                                uint8_t speedMaxIdx = MorsePreferences::pliste[posEchoSpeedMax].value;
                                                uint8_t speedMax = speedMaxIdx * 5;  // 0=disabled, 5, 10, 15, ...
                                                if (speedMax > 0 && MorsePreferences::wpm > speedMax) {
                                                    echoPromptSpeed = MorsePreferences::wpm;  // remember prompt speed
                                                    MorsePreferences::wpm = speedMax;
                                                    updateTimings();
                                                    displayCWspeed();
                                                }
                                          }
                        default:          break;
                    }
                }
                else {
                      genTimer = keyUpAt + ((morseState == loraTrx || morseState == wifiTrx) ? rxInterWordSpace : soundedWordSpace() - KEYOUT_EDGE_MS) ;  // we need a pause for interWordSpace
                      if (morseState == morseGenerator && MorsePreferences::pliste[posLoraCwTransmit].value >= 1) {                                   // in generator mode and we want to send with LoRa
                          cwForTx(0);
                          cwForTx(3);                           // as we have just finished a word
//DEBUG ("1773: value = " + String(MorsePreferences::pliste[posLoraCwTransmit].value));                          
                      if (MorsePreferences::pliste[posLoraCwTransmit].value == 1)
                          sendWithWifi();                         // finalise the string and send it to WiFi
                          else  sendWithLora();                       // or LoRa
                          delay(interCharacterSpace+ditLength);             // we need a slightly longer pause otherwise the receiving end might fall too far behind...
                      }
                }
             }
             else if ((c = CWword[CWwordPos]) == '0') {                                                                        // we are at end of character
//              // display last character
//              // genTimer small if in echo mode and no code!
                dispGeneratedChar();
                if (morseState == echoTrainer && MorsePreferences::pliste[posEchoDisplay].value == DISP_ONLY)
                    genTimer = millis() +1;
                else
                    genTimer = keyUpAt + ((morseState == loraTrx || morseState == wifiTrx) ? rxInterCharacterSpace : wordDoublerICS() - KEYOUT_EDGE_MS);          // pause = intercharacter space
             }
             else  {                                                                                                   // we are in the middle of a character
                genTimer = keyUpAt + ((morseState == loraTrx  || morseState == wifiTrx) ? rxDitLength : ditLength - KEYOUT_EDGE_MS);                              // pause = interelement space
             }
             generatorState = KEY_UP;                               // next state = key up = pause
             break;
  }   /// end switch (generatorState)
}

unsigned int wordDoublerICS() {
    if (practiceMode() && practiceCharSpace != 0)
      return practiceCharSpace * ditLength;         // PUT cw/spacing
    if (keyerPlayback())
      return 3 * ditLength;                         // a keyer memory or cw/play: standard spacing, see keyerPlayback()
    if (morseState != morseGenerator || (MorsePreferences::pliste[posWordDoubler].value == 0) || ( MorsePreferences::pliste[posWordDoubler].value != 0 && firstTime == false))
      return interCharacterSpace;

    switch (MorsePreferences::pliste[posWordDoubler].value) {

      case 2: return halfICS;
              break;
      case 3: return 3*ditLength;
              break;
      default: return interCharacterSpace;   // case 1:
              break;
    }
}

int pitch() {                 // find out which pitch to use for the generated CW tone
    if (generatorMode == RANDOM_QSO && morseState == morseGenerator && qsoPitchStep != 0) {
        // Random QSO: you are tuned to the station that holds the frequency, at your Pitch; its partner is one step
        // away on the same scale - the other way at either end of the table (Willi, 2026-12-08)
        const int n = sizeof(MorseOutput::notes) / sizeof(MorseOutput::notes[0]);
        int i = MorsePreferences::pliste[posPitch].value + qsoPitchStep;
        if (i < 0 || i >= n)
            i = MorsePreferences::pliste[posPitch].value - qsoPitchStep;
        return MorseOutput::notes[i];
    }
    int p = MorseOutput::notes[MorsePreferences::pliste[posPitch].value];
    // The file's tone marker (<t> \t [t]) toggles alternatePitch. No Tone Shift (0) means no change, as the manual
    // says; this used to shift down a half tone for 0 as well as for Down (2).
    if (alternatePitch && morseState == morseGenerator && MorsePreferences::pliste[posEchoToneShift].value != 0)
      p = (MorsePreferences::pliste[posEchoToneShift].value == 1 ? p * 18 / 17 : p * 17 / 18);
    return p;
}

/// when generating CW, we display the character (under certain circumstances)
/// add code to display in echo mode when parameter is so set
/// p_echoDisplay 1 = CODE_ONLY 2 = DISP_ONLY 3 = CODE_AND_DISP



/// set by fetchNewWord(), consumed by the next dispGeneratedChar(): the character
/// about to be shown is the first one of a new word (see the word-wrap look-ahead below)
static boolean newWordForDisplay = false;

void dispGeneratedChar() {
    static char charBuf[6];   // max 2 UTF-8 bytes + null (prosign expansion happens later)
    int charBufLen = 0;
    boolean wordStart = newWordForDisplay;      // consume it here, whether or not we display anything
    newWordForDisplay = false;

    if (generatorMode == KOCH_LEARN || generatorMode == KOCH_PREVIEW ||
            (MorsePreferences::pliste[posGeneratorDisplay].value == DISPLAY_BY_CHAR &&
            (morseState == loraTrx || morseState == wifiTrx || morseState == morseGenerator || playCW)) ||
            (morseState == echoTrainer && MorsePreferences::pliste[posEchoDisplay].value != CODE_ONLY))
    {
        // Generated text only (CW Generator, LoRa/WiFi receive, CW play), and
        // only for the first character of a word: clearText still holds the
        // whole word (up to the next space), so -- unlike live keyed/decoded
        // input, where we only find out a word is finished once it's over --
        // its length is already known before the first character is shown.
        // Use that to wrap pre-emptively at the word boundary instead of
        // leaving it to MorseOutput's per-character wrap, which only ever sees
        // one token at a time and so can split a word across lines. The Echo
        // Trainer is left out on purpose: it starts every prompt on a fresh
        // line anyway. The line break is display-only: it deliberately does
        // not go through displayGeneratedMorse(), which would also push a "\n"
        // into the serial/BLE character echo and, with the Bluetooth keyboard
        // active, type a Return on the host - a screen layout decision has no
        // business showing up there.
        if (wordStart && !practicePlayedHidden() && (morseState == morseGenerator || morseState == loraTrx ||
                          morseState == wifiTrx || playCW)) {
            int nextSpace = clearText.indexOf(' ');
            uint16_t wordLen = (uint16_t) ((nextSpace == -1) ? clearText.length() : nextSpace);
            if (MorseOutput::wordNeedsWrap(wordLen)) {
                MorseOutput::printToScroll(REGULAR, "\n", true, encoderState == scrollMode);
            }
        }

        if (clearText.charAt(0) == (char)0xC3) {           // UTF-8 two-byte char
            charBuf[0] = clearText.charAt(0);
            charBuf[1] = clearText.charAt(1);
            charBuf[2] = '\0';
            charBufLen = 2;
            clearText.remove(0, 2);
        }
        else {
            charBuf[0] = clearText.charAt(0);
            charBuf[1] = '\0';
            charBufLen = 1;
            clearText.remove(0, 1);
        }
 
        if (generatorMode == KOCH_LEARN || generatorMode == KOCH_PREVIEW) {
            displayGeneratedMorse(REGULAR, " ");
        }
        displayGeneratedMorse(
            ((frameWordForDisplay && morseState == morseGenerator) ||
             morseState == loraTrx || morseState == wifiTrx || generatorMode == KOCH_LEARN || generatorMode == KOCH_PREVIEW)
                ? BOLD : REGULAR,
            cleanUpProSigns(charBuf));
        if (generatorMode == KOCH_LEARN || generatorMode == KOCH_PREVIEW) {
            displayGeneratedMorse(REGULAR, " ");
        }
    }
 
    ++charCounter;
    if (charCounter == 12) {
        MorsePreferences::fireCharSeen(true);
    }
}
 
// Random QSO (CW Generator): the words come from MorseQsoGen one at a time, and so do the silences between overs,
// QSOs and stations - as pauses, the way the File Player's <p> makes one. Max # of Words still counts words (a pause
// is none), but a run never stops in the middle of a QSO (Willi, 2026-12-08): the "+" and the stop come after the
// QSO in which the limit was reached. With Stop<Next>Rep on there is no limit, as in the other generator modes.
static void fetchQsoWord() {
    clearText = "";
    qsoPitchStep = 0;
    const uint8_t maxSeq = MorsePreferences::pliste[posMaxSequence].value;
    if (maxSeq != 0 && !MorsePreferences::pliste[posAutoStop].value && wordCounter >= maxSeq && MorseQsoGen::qsoEnded()) {
        if (wordCounter == maxSeq) {
            clearText = "+";                            // the end of the run, as in the other modes
            frameWordForDisplay = true;
            wordCounter = maxSeq + 1;
            MorseQsoGen::settle();                      // starting again goes on with the next QSO
        }
        else
            stopFlag = true;                            // and pause: checkStopFlag() does the rest
        return;
    }
#ifdef CONFIG_QSO_BOT
    MorseQsoGen::setContestType(MorsePreferences::pliste[posQsoBotContestType].value);
#endif
    char word[MorseQsoGen::MAX_WORD];
    uint16_t pauseMs;
    int8_t step;
    bool overStart;
    if (MorseQsoGen::next(word, sizeof word, pauseMs, step, overStart) == MorseQsoGen::PAUSE) {
        genTimer = millis() + pauseMs;                  // nothing to key: generateCW() waits, then asks again
        return;
    }
    clearText = word;
    qsoPitchStep = step;
    if (wordCounter < maxSeq)
        ++wordCounter;
    // Each over on a line of its own, so you can read who said what. Display only, like the word wrap in
    // dispGeneratedChar(): a "\n" through displayGeneratedMorse() would reach the serial echo and type a Return
    // over a Bluetooth keyboard. Not on a line that is still empty: the separator blank fetchNewWord() printed
    // may have wrapped already, and a second break would leave a blank line.
    if (overStart && MorsePreferences::pliste[posGeneratorDisplay].value != NO_DISPLAY && !practicePlayedHidden()
            && !MorseOutput::atScrollLineStart())
        MorseOutput::printToScroll(REGULAR, "\n", true, encoderState == scrollMode);
#ifdef CONFIG_PRACTICE_STATS
    MorsePracticeStats::wordPresented(clearText);
#endif
}

// IMPROVEMENT: eliminated the static String charString and its .reserve(10)
// permanent heap allocation. The String construction at the call boundary
// is a short-lived temporary — much better than a persistent heap object
// that gets reassigned repeatedly.
 
void fetchNewWord() {
  int rssi, rxWpm, rv;
  char numBuffer[16];                // for number to string conversion with sprintf()

  frameWordForDisplay = false;       // only the "vvv<ka>" opener and "+" closer below turn this back on


    if (morseState == loraTrx || morseState == wifiTrx) {                     // we check the rxBuffer and see if we received something
       MorseOutput::updateSMeter(0);                                         // at end of word we set S-meter to 0 until we receive something again
       startFirst = false;
       ////// from here: retrieve next CWword from buffer!
       if (cwBuReady()) {
            uint8_t header = decodePacket(&rssi, &rxWpm, &CWword); CWwordPos = 0;
            if (header == 0)  {                                   // invalid packet
              DEBUG("Invalid LoRa packet: EOW within packet!");
              return;
            }
            if ((header >> 6) != 1)                             // invalid protocol version
              return;
            if ((rxWpm < 5) || (rxWpm >60))                    // invalid speed
              return;

            displayGeneratedMorse(BOLD, " ");
            clearText = CWwordToClearText(CWword);
            newWordForDisplay = true;           // next dispGeneratedChar() shows the 1st char of this word
            // DEBUG("@1978: Received clearText: " + clearText);
            rxDitLength = 1200 /   rxWpm ;                      // set new value for length of dits and dahs and other timings
            rxDahLength = 3* rxDitLength ;                      // calculate the other timing values
            rxInterCharacterSpace = 3 * rxDitLength;
            rxInterWordSpace = 7 * rxDitLength;
            sprintf(numBuffer, "%2ir", rxWpm);
            MorseOutput::printOnStatusLine( true, 4,  numBuffer);
            MorseOutput::printOnStatusLine( true, 9, "s");
            MorseOutput::updateSMeter(rssi);                                 // indicate signal strength of new packet
       }
       else return;                                             // we did not receive anything

    } // end if loraTrx or wifiTrx
    else if (playCW) {                      //// playCW  //// - get next word from m32protocol input buffer
        clearText = getM32PWord();
        if (clearText == "") {              // nothing left in buffer
          playCW = false;
          cwPlayDone(false);                // normally sent already at the last element (generateCW); this catches
          return;                           // a text with nothing playable in it
        }
        clearText.replace("T", "");
        if (clearText.indexOf('P') != -1) {
            genTimer = 3 * interWordSpace + millis();
            clearText = "";
        }
        CWword = generateCWword(clearText); CWwordPos = 0;
        displayGeneratedMorse(REGULAR, " ");
        newWordForDisplay = true;               // next dispGeneratedChar() shows the 1st char of this word
        return;
    }
    else {
    if ((morseState == morseGenerator) /*&& !MorsePreferences::pliste[posAutoStop].value*/ ) {
        displayGeneratedMorse(REGULAR, " ");    /// in any case, add a blank after the word on the display
    }

    if (generatorMode == KOCH_LEARN || generatorMode == KOCH_PREVIEW) {
        startFirst = false;
        echoTrainerState = SEND_WORD;
    }
    if (startFirst == true)  {                                 /// do the intial sequence in trainer mode, too
        clearText = "vvvA";
        frameWordForDisplay = true;
        startFirst = false;
    } else if (morseState == morseGenerator && MorsePreferences::pliste[posWordDoubler].value != 0 && firstTime == false) {
        clearText = echoTrainerWord;
        firstTime = true;
    } else if (morseState == morseGenerator && autoStop == repeatword) {
        clearText = echoTrainerWord;
        autoStop = nextword;
    } else if (morseState == morseGenerator && generatorMode == RANDOM_QSO) {
        repeats = 0;
        fetchQsoWord();                                 // its own source, pauses and run length - see there
        firstTime = false;
    } else if (morseState == echoTrainer) {
        interWordTimer = 4294967000;                   /// interword timer should not trigger something now
        //DEBUG("echoTrainerState: " + String(echoTrainerState));
        switch (echoTrainerState) {
            case  REPEAT_WORD:  if (MorsePreferences::pliste[posEchoRepeats].value == 7 || repeats <= MorsePreferences::pliste[posEchoRepeats].value)
                                    clearText = echoTrainerWord;
                                else {
                                    clearText = echoTrainerWord;
                                    if (generatorMode != KOCH_LEARN && generatorMode != KOCH_PREVIEW) {
                                        displayGeneratedMorse(INVERSE_REGULAR, cleanUpProSigns(clearText));    //// clean up first!
                                        displayGeneratedMorse(REGULAR, " ");
                                    }
                                    goto randomGenerate;
                                }
                                break;
            //case  START_ECHO:
            case  SEND_WORD:    goto randomGenerate;
            default:            break;
        }   /// end special cases for echo Trainer
    } else {

      randomGenerate:       repeats = 0;
                            clearText = "";
#ifdef CONFIG_PRACTICE_STATS
                            bool statsDiscardWord = false;   // set only for the one phantom word below, not tied to stopFlag's own lifecycle
#endif
                            if ((MorsePreferences::pliste[posMaxSequence].value != 0) && (generatorMode != KOCH_LEARN) && (generatorMode != KOCH_PREVIEW))
                              if ( morseState == echoTrainer || ((morseState == morseGenerator) && !MorsePreferences::pliste[posAutoStop].value) ) {
                                // a case for maxSequence - no maxSequence in autostop mode
                                ++ wordCounter;                                                               //
                                int limit = 1 + MorsePreferences::pliste[posMaxSequence].value;
                                if (wordCounter == limit) {
                                  clearText = "+";
                                  frameWordForDisplay = true;
                                  echoStop = true;
                                  if (echoTrainerState == REPEAT_WORD)
                                    echoTrainerState = SEND_WORD;
                                }
                                else if (wordCounter == (limit+1)) {
                                    stopFlag = true;
                                    echoStop = false;
#ifdef CONFIG_PRACTICE_STATS
                                    statsDiscardWord = true;
#endif
                                    //wordCounter = 1;
                                }
                            }
                            if (clearText != "+") {
                                switch (generatorMode) {
                                      case  RANDOMS:  clearText = getRandomChars(MorsePreferences::pliste[posRandomLength].value, MorsePreferences::pliste[posRandomOption].value);
                                                      break;
                                      case  CALLS:    clearText = getRandomCall(MorsePreferences::pliste[posCallLength].value);
                                                      break;
                                      case  PREFIXES: clearText = getRandomPrefix();
                                                      break;
                                      case  ABBREVS:  clearText = getRandomAbbrev(MorsePreferences::pliste[posAbbrevLength].value);
                                                      break;
                                      case  WORDS:    clearText = getRandomWord(MorsePreferences::pliste[posWordLength].value);
                                                      break;
                                      case  KOCH_LEARN:clearText = koch.getNewChar();
                                                      break;
                                      case  KOCH_PREVIEW:clearText = koch.getKochChar(MorsePreferences::previewCharIndex);
                                                      break;
                                      case  MIXED:    rv = random(4);
                                                      switch (rv) {
                                                        case  0:  clearText = getRandomWord(MorsePreferences::pliste[posWordLength].value);
                                                                  break;
                                                        case  1:  clearText = getRandomAbbrev(MorsePreferences::pliste[posAbbrevLength].value);
                                                                    break;
                                                        case  2:  clearText = getRandomCall(MorsePreferences::pliste[posCallLength].value);
                                                                  break;
                                                        case  3:  clearText = getRandomChars(1,OPT_PUNCTPRO);        // just a single pro-sign or interpunct
                                                                  break;
                                                      }
                                                      break;
                                      case KOCH_MIXED:rv = random(3);
                                                      switch (rv) {
                                                        case  0:  clearText = getRandomWord(MorsePreferences::pliste[posWordLength].value);
                                                                  break;
                                                        case  1:  clearText = getRandomAbbrev(MorsePreferences::pliste[posAbbrevLength].value);
                                                                    break;
                                                        case  2:  clearText = getRandomChars(MorsePreferences::pliste[posRandomLength].value, OPT_KOCH);        // Koch option!
                                                                  break;
                                                      }
                                                      break;
                                      case KOCH_ADAPTIVE:clearText = getRandomChars(MorsePreferences::pliste[posRandomLength].value, OPT_KOCH_ADAPTIVE);
                                                      break;
                                      case PLAYER:    if (MorsePreferences::pliste[posRandomFile].value != 0)
                                                          skipWords(random(256));
                                                      if (lastWord == "")
                                                          clearText = getWord();                // includes cleanUptext()
                                                      else {
                                                          clearText = lastWord;
                                                          lastWord = "";
                                                      }
                                                      break;
                                    }   // end switch (generatorMode)
#ifdef CONFIG_PRACTICE_STATS
                                    // statsDiscardWord is set only for the maxSequence limit+1 call above,
                                    // whose word checkStopFlag() discards before it's ever keyed/shown (see
                                    // its lastWord stash, only consumed by PLAYER mode) — don't count what the
                                    // user never actually saw or heard. Deliberately NOT keyed off stopFlag
                                    // itself: that flag has its own lifecycle (reset elsewhere, once per loop()
                                    // iteration in the morseGenerator/echoTrainer cases) and if it were ever
                                    // left true for an unrelated reason, gating on it here would silently zero
                                    // out word counts for a whole session instead of just skipping one word.
                                    if (!statsDiscardWord)
                                        MorsePracticeStats::wordPresented(clearText);
#endif
                            }
                            firstTime = false;
      }       /// end if else - we either already had something in trainer mode, or we got a new word


      if (clearText.indexOf('P') != -1) {
        genTimer = 3 * interWordSpace + millis();
        clearText = "";
        //return;
      }
      if (clearText.indexOf('T') != -1) {
        alternatePitch = !alternatePitch;
        clearText = "";
        //return;
      }
      CWword = generateCWword(clearText); CWwordPos = 0;
      echoTrainerWord = clearText;
      newWordForDisplay = true;                 // next dispGeneratedChar() shows the 1st char of this word
    } /// else (= not in loraTrx or wifiTrx mode, or in PlayCW, or other generator modes)
} // end of fetchNewWord()


/// the next function is used to display KEYED and DECODED characters


void displayDecodedMorse(String symbol, boolean keyed) {
#ifdef CONFIG_WINKEYER
    if (isWinKeyerMode(morseState))
        MorseWinKeyer::paddleChar(symbol);      // paddle echo to the host (trims the decoder's space itself)
#endif
#if defined(CONFIG_CW_GAME) || defined(CONFIG_QSO_BOT)
    // In game mode (Pocket TFT games), redirect the decoded character
    // to the game buffer and bypass the scroll display entirely — the
    // games draw their own canvas. gameMode + gameCharBuffer are
    // declared unconditionally in MorseGame.{h,cpp} so this works on
    // the classic build too.
    if (gameMode) {
        String encoded = symbol;
        encodeProSigns(encoded);
        if (encoded.length() >= 1) {
            gameCharBuffer = encoded.charAt(0);
        }
        return;
    }
#endif
#ifdef CONFIG_QSO_BOT
    // In QSO-Bot mode, ALSO copy the decoded character into the game
    // buffer (so the bot's matcher sees it), but DO NOT bypass the
    // scroll display — the bot uses the same status-line + scroll
    // buffer layout as the CW Keyer / transceiver modes, and the user
    // should see what they keyed naturally.
    if (qsoBotMode) {
        String encoded = symbol;
        encodeProSigns(encoded);
        if (encoded.length() >= 1) {
            gameCharBuffer = encoded.charAt(0);
        }
        // fall through to the standard scroll display
    }
#endif
    // Check for "eeee" error sequence.
    // In echo trainer mode skip the conversion when the fourth e is still a valid
    // continuation of the target word — otherwise a correct answer to a word that
    // contains four or more consecutive e's is incorrectly marked as an error.
    if (symbol == "e" && echoResponse.endsWith("eee")) {
        if (morseState != echoTrainer || !echoTrainerWord.startsWith(echoResponse + "e"))
            symbol = "<err>";
    }
    String tmp_str = symbol;
    if (MorsePreferences::pliste[posOutputCase].value) {
        toUpperCaseM32(tmp_str);            // ASCII *and* the decoder's ä ö ü (+ Decoder Chars letters)
    }
    // M6: keyed + decoded characters are CW transcription. Weight follows the
    // device convention "incoming CW = bold, your own keying = regular":
    // decoded-from-audio (Decoder, external Trx receive) is incoming, so it is
    // bold; your keying stays regular. On TFT it also carries the theme Morse
    // colour.
#ifdef CONFIG_TFT
    FONT_ATTRIB cwStyle = keyed ? MORSE_REGULAR : MORSE_BOLD;
#else
    FONT_ATTRIB cwStyle = keyed ? REGULAR : BOLD;
#endif
    MorseOutput::printToScroll(cwStyle, tmp_str, true, encoderState == scrollMode);
    SerialOutMorse(tmp_str, keyed ? 0b001 : 0b010);
 
#ifdef CONFIG_BLUETOOTH_KEYBOARD
    if ((MorseBluetooth::keyboardMode() & 0x6) >= 0x2)      // keyboardMode, not the raw pliste value:
        MorseBluetooth::bluetoothTypeString(tmp_str);       // 5 (BLE Serial) must never pass a HID gate
#endif
 
    if (morseState == echoTrainer) {
        // Instead of 8× symbol.replace(), use encodeProSigns() from Phase 1B
        // which does a single-pass replacement into a static buffer.
        // encodeProSigns modifies its argument in place and returns it.
        encodeProSigns(symbol);   // symbol is now the encoded version
 
        if (symbol == "R")
            echoResponse = "";
        else if (symbol != " ")
            echoResponse.concat(symbol);
    }
}
 
// IMPROVEMENT: in echo trainer mode, old code did 8 heap-reallocating
// .replace() calls. New code: one call to encodeProSigns() which we
// already optimised in Phase 1B (single-pass, static buffer, one final
// String assignment).
 

//// the next function is used to display GENERATED characters

void displayGeneratedMorse(FONT_ATTRIB style, const String& s) {
    if (practicePlayedHidden())
        return;
#ifdef CONFIG_TFT
    // M6: this is CW transcription — render it in the theme's Morse colour while
    // keeping the incoming(REGULAR)/outgoing(BOLD) weight. OLED stays mono.
    if (style == REGULAR)   style = MORSE_REGULAR;
    else if (style == BOLD) style = MORSE_BOLD;
#endif
    if (MorsePreferences::pliste[posOutputCase].value) {
        String upper = s;
        toUpperCaseM32(upper);
        MorseOutput::printToScroll(style, upper, true, encoderState == scrollMode);
        SerialOutMorse(upper, 0b100);
#ifdef CONFIG_BLUETOOTH_KEYBOARD
        if ((MorseBluetooth::keyboardMode() & 0x6) >= 0x2)
            MorseBluetooth::bluetoothTypeString(upper);
#endif
    } else {
        MorseOutput::printToScroll(style, s, true, encoderState == scrollMode);
        SerialOutMorse(s, 0b100);
#ifdef CONFIG_BLUETOOTH_KEYBOARD
        if ((MorseBluetooth::keyboardMode() & 0x6) >= 0x2)
            MorseBluetooth::bluetoothTypeString(s);
#endif
    }
}

/// send chars to serial port, if appropriate

void SerialOutMorse(const String& s, uint8_t origin) {
  uint8_t bitmap = (MorsePreferences::pliste[posSerialOut].value < 5 ? MorsePreferences::pliste[posSerialOut].value : 7);
  if (practiceMode())
      bitmap = 0b011;       // keyed characters only, whatever Serial Output says (a straight key comes through the decoder)
  if (origin & bitmap)
      m32out.echo(s);       // USB always (as before); a handshaken BLE client gets a copy, drop-immediately (keying path)
}


//////// Display the current CW speed
/////// pos 7-8, "Wpm" on 10-12

void displayCWspeed() {
  char numBuf[16];                // for number to string conversion with sprintf()
  uint8_t wpm;

  // The character readout occupies these columns while the encoder owns the character, so
  // every caller that repaints speed has to respect it - the echo trainer's own adaptive
  // changeSpeed() included, which fires on a correct answer and would otherwise flip the
  // line back to WpM underneath the operator mid-browse.
  if (encoderState == previewCharMode) {
      displayPreviewChar();
      return;
  }

  wpm = lastWasKey ? keyDecoder.getWpm() : audioDecoder.getWpm();
  if ((morseState ==  echoTrainer && MorsePreferences::pliste[posCurtisMode].value == STRAIGHTKEY))
    sprintf(numBuf, "(%2i)", wpm);
  else if (( morseState == morseGenerator || morseState ==  echoTrainer ))
    sprintf(numBuf, "(%2i)", effWpm);
  else if (morseState == morseTrx )
    sprintf(numBuf, "r%2is", audioDecoder.getWpm());
#ifdef CONFIG_WINKEYER
  else if (isWinKeyerMode(morseState))
    sprintf(numBuf, MorseWinKeyer::isOpen() ? "Host" : "    ");     // a WinKeyer host session is open
#endif
  else sprintf(numBuf, "    ");

  MorseOutput::printOnStatusLine(false, 3,  numBuf);                                         // effective wpm or rxwpm

  if (MorsePreferences::pliste[posCurtisMode].value == STRAIGHTKEY &&
      (morseState == morseKeyer || morseState == loraTrx || morseState == wifiTrx || morseState == kipKeyer))
        sprintf(numBuf, "%2i", wpm);
  else
    sprintf(numBuf, "%2i", (morseState == morseDecoder ? wpm : MorsePreferences::wpm));         // d_wpm (decode) or p_wpm (default)
  MorseOutput::printOnStatusLine(encoderState == speedSettingMode ? true : false, 7,  numBuf);
  MorseOutput::printOnStatusLine(false, 10,  "WpM");
  MorseOutput::refreshDisplay();
}

// Koch Preview Char's third encoder role indicator. It takes over the speed widget's own
// columns while the role is active - neither WpM number can be adjusted in this role, and
// what the operator is actually looking at is the character being auditioned.
//
// OLED budget (18 columns of 7 px; the volume meter starts at column 13):
//   cols 3-9    "%2d:%-4s"  position + character, BOLD by the same "which role does the
//                           encoder own" idiom as displayCWspeed()'s WpM number
//   cols 10-12  "Chr"       the unit label, exactly where "WpM" sits, so it ends 2 px clear
//                           of the meter - the margin "WpM" already has
// Both status-line fonts are strictly monospaced at 7 px in either weight, so the column
// arithmetic is exact and bold does not push anything sideways. The "%-4s" pad is what
// erases a longer previous glyph: prosigns expand to four characters, plain letters to one.
//
// The glyph goes through cleanUpProSigns() - a lone raw "K" for <sk> is a bare prosign code
// on screen, differing from the letter "k" by case alone, which is what hard rule 4 exists
// to prevent. The picker's own display makes the same call.
//
// Guarded on encoderState alone, and that is deliberate: previewCharMode is only ever
// entered while the role is available, and menu_() resets encoderState on every menu entry,
// so this cannot paint into an unrelated mode the way a generatorMode test would - that
// global stays set after leaving Preview Char.
void displayPreviewChar() {
  if (encoderState != previewCharMode)
      return;
  char numBuf[16];
  String glyph = cleanUpProSigns(koch.getKochChar(MorsePreferences::previewCharIndex));
  sprintf(numBuf, "%2d:%-4s", MorsePreferences::previewCharIndex + 1, glyph.c_str());
  MorseOutput::printOnStatusLine(true,  3, numBuf);
  MorseOutput::printOnStatusLine(false, 10, "Chr");
  MorseOutput::refreshDisplay();
}


// Full status-line repaint. Deliberately used - instead of patching the individual
// displayCWspeed()/displayVolume()/displayPreviewChar() fields in place - by anything that
// might run while the line currently holds a full-width message (e.g. continueMsg4Disp,
// "Continue with paddle"): printOnStatusLine() only clears the pixel width of what it draws,
// so a narrow field written on top of a wider message leaves fragments of that message
// behind instead of a clean line.
void updateTopLine() {
  String symbol;
  symbol.reserve(5);

  MorseOutput::clearStatusLine();

  if (morseState == morseGenerator) {
    if (MorsePreferences::pliste[posWordDoubler].value != 0)
      symbol = "x2 ";
    else if (MorsePreferences::pliste[posAutoStop].value)
      symbol = "<> ";
    else
      symbol = "   ";
    MorseOutput::printOnStatusLine(true, 1,  symbol);
  }
  else if (morseState != morseDecoder)
    MorseOutput::printOnStatusLine(false, 2,  getKeyerModeSymbol() + " ");
  else
    MorseOutput::printOnStatusLine(false, 2,  "d  ");
  displayPreviewChar();

  MorseOutput::printOnStatusLine(false, 3,  MorsePreferences::pliste[posCurtisMode].value == STRAIGHTKEY ? "SK" : "CK");

  displayCWspeed();                                     // update display of CW speed
  if ((morseState == loraTrx ) || (morseState == morseGenerator  && MorsePreferences::pliste[posLoraCwTransmit].value == 2))
    MorseOutput::dispLoraLogo();
  else if ((morseState == wifiTrx) || (morseState == morseGenerator  && MorsePreferences::pliste[posLoraCwTransmit].value == 1))
      MorseOutput::dispWifiLogo();
#ifdef CONFIG_M32KIP
  else if ((morseState == kipKeyer || morseState == morseRemoteWinKeyer) && MorseKipKeyer::linked())
      MorseOutput::dispWifiLogo();                      // Remote Keyer / Remote WinKeyer: there while the rig answers
#endif
#ifdef CONFIG_BLE_SERIAL
  else if (bleProtocol)                                 // one slot, so RF wins: "I am transmitting"
      MorseOutput::dispBleLogo(true);                   // is more urgent than "a client is attached"
#endif
#ifdef CONFIG_BLUETOOTH_KEYBOARD
  else if (morseState == morseKeyer && MorseBluetooth::hostConnected())
      MorseOutput::dispBleLogo(true);                   // a host (vBand, ...) is connected to the keyboard
#endif

  // "is volume NOT the encoder's current role" - not "== speedSettingMode": with
  // previewCharMode added, that used to be a 2-way check and silently went wrong for the
  // 3rd state (showed the volume bar as owned while character was actually selected).
  MorseOutput::displayVolume(encoderState != volumeSettingMode, MorsePreferences::sidetoneVolume);                                     // sidetone volume
  MorseOutput::refreshDisplay();
}


// Repaint a running mode's screen in place when it went stale underneath the mode - the theme
// (or Font Size) was changed from the config tool: the same restore as after the preferences
// menu, plus the scroll bar when the encoder is scrolling. A full-width status message (the pause
// prompt, the echo summary) gives way to the normal top line, as on a speed or volume change.
// Used by loop() and the QSO Bot.
void repaintModeScreen() {
  MorseOutput::clearDisplay();
  updateTopLine();
  MorseOutput::refreshScrollArea(MorseOutput::relPos);
  if (encoderState == scrollMode)
    MorseOutput::displayScrollBar(true);
}


String getKeyerModeSymbol() {             /// symbol to be displayed on status line
  const char symbols[] = " ABUNS";        /// start with blank as we have no keyer mode 0!
  return String(symbols[MorsePreferences::pliste[posCurtisMode].value]);
}

///////// evaluate the response in Echo Trainer Mode
// Evaluate the operator's answer and pace the two pauses around the verdict.
//
// These pauses used to be plain delay()s - interCharacterSpace/2 before the verdict, and
// 16*ditLength + interWordSpace/12 after it. That is up to 1.8 s at 12 WpM (1.1 s at 20)
// during which loop() never reached the button poll, so FN and the black knob were dead
// between repetitions: ClickButton samples the pin inside Update(), so a press that began
// and ended inside the gap left no trace at all, and one still held when the gap ended was
// acted on late. It was most obvious in Koch "Preview Char", where the verdict runs on
// every repetition and FN is the mode's main control, but Echo Trainer, Koch Learn New Chr
// and the Koch Echo modes all had it.
//
// The pauses are now deadlines on echoEvalTimer, with the evaluation split over three
// states so loop() keeps turning through them. Their LENGTHS are unchanged - this is a
// control-flow change, not a timing change.
//
// The verdict is taken once, on entry, and held in echoEvalCorrect: the original compared
// echoResponse after its first delay(), which was equivalent because nothing could run
// during a delay(). Nothing can change echoResponse during these pauses either - the
// decoder only runs from doPaddleIambic(), which loop() calls in GET_ANSWER /
// COMPLETE_ANSWER, not in these states - but taking it once makes that independent of
// what else may some day run in the gap.
void echoTrainerEval() {
    switch (echoTrainerState) {

      case EVAL_ANSWER:                             // arrived: restore prompt speed, then pause
            if (echoPromptSpeed > 0) {
                MorsePreferences::wpm = echoPromptSpeed;
                echoPromptSpeed = 0;
                updateTimings();
                displayCWspeed();
            }
            echoEvalCorrect = (echoResponse == echoTrainerWord);
            // protocol 1.6: one trainer/result per evaluated word - the words EVAL_FEEDBACK shows OK or ERR for, so
            // not Koch Learn New Chr / Preview Char's unanswered repetitions. wpm is the prompt's speed (restored above).
            // koch in every Koch Trainer mode: Learn New Chr and Preview Char leave kochActive off (it also steers the
            // word probabilities), so they are named here.
            if (protocolActive() && (echoEvalCorrect || (generatorMode != KOCH_LEARN && generatorMode != KOCH_PREVIEW) || echoResponse != "")) {
                boolean timedOut = (echoFirstKeyAt == 0);
                MorseJSON::jsonTrainerResult(generatorMode == KOCH_LEARN ? "learn" : generatorMode == KOCH_PREVIEW ? "preview" : "echo",
                                             cleanUpProSigns(echoTrainerWord), cleanUpProSigns(echoResponse), echoEvalCorrect,
                                             repeats > 0 ? repeats - 1 : 0, MorsePreferences::wpm,
                                             (kochActive || generatorMode == KOCH_LEARN || generatorMode == KOCH_PREVIEW)
                                                 ? MorsePreferences::kochFilter : 0, timedOut,
                                             timedOut ? 0 : echoFirstKeyAt - echoPromptEndAt,
                                             (timedOut || echoLastCharAt < echoFirstKeyAt) ? 0 : echoLastCharAt - echoFirstKeyAt);
            }
            echoEvalTimer = millis() + interCharacterSpace / 2;
            echoTrainerState = EVAL_FEEDBACK;
            break;

      case EVAL_FEEDBACK:                           // pause over: show and sound the verdict
            if (millis() < echoEvalTimer)
                break;
            if (echoEvalCorrect) {
                displayGeneratedMorse(OK_RESULT, "OK");
                if (MorsePreferences::pliste[posEchoConf].value)
                    MorseOutput::soundSignalOK();
                if (kochActive) {
                    koch.decreaseWordProbability(echoTrainerWord);
#ifdef CONFIG_PRACTICE_STATS
                    MorsePracticeStats::recordWord(echoTrainerWord, echoResponse);
#endif
                }
            }
            else if ((generatorMode != KOCH_LEARN && generatorMode != KOCH_PREVIEW) || echoResponse != "") {
                ++errCounter;
                displayGeneratedMorse(ERR_RESULT, "ERR");
                if (MorsePreferences::pliste[posEchoConf].value)
                    MorseOutput::soundSignalERR();
                if (kochActive) {
                    koch.increaseWordProbability(echoTrainerWord, echoResponse);
#ifdef CONFIG_PRACTICE_STATS
                    MorsePracticeStats::recordWord(echoTrainerWord, echoResponse);
#endif
                }
            }
            echoEvalTimer = millis() + 16*ditLength + interWordSpace/12;
            echoTrainerState = EVAL_SETTLE;
            break;

      case EVAL_SETTLE:                             // second pause over: adapt speed, carry on
            if (millis() < echoEvalTimer)
                break;
            if (MorsePreferences::pliste[posSpeedAdapt].value)
                changeSpeed(echoEvalCorrect ? 1 : -1);
            echoResponse = "";
            clearPaddleLatches();
            echoTrainerState = echoEvalCorrect ? SEND_WORD : REPEAT_WORD;
            break;

      default:
            break;
    }
}   // end of function


void updateTimings() {
  ditLength = 1200 / MorsePreferences::wpm;                    // set new value for length of dits and dahs and other timings
  dahLength = 3 * ditLength;
  interCharacterSpace =  MorsePreferences::pliste[posInterCharSpace].value *  ditLength;
  halfICS = (3 + MorsePreferences::pliste[posInterCharSpace].value) * ditLength / 2;
  interWordSpace = _max(MorsePreferences::pliste[posInterWordSpace].value, MorsePreferences::pliste[posInterCharSpace].value+4) * ditLength;
  effWpm = 60000 / (31 * ditLength + 4 * interCharacterSpace + interWordSpace );  ///  effective wpm with lengthened spaces = Farnsworth speed
}

// --- Speed/volume value-core vs. classic wrapper (Phase F / L6) ------------
// changeSpeedValue / changeVolumeValue carry the *value* logic only: mutate the
// setting, update derived timings / the codec, and report over the serial
// protocol. They draw nothing. The classic wrappers changeSpeed / changeVolume
// add the classic status-line update (and, for speed, the charCounter NVS-write
// debounce reset). Interactive modes that own their own HUD — the games (H3) —
// call the *Value cores directly, so they render speed/volume themselves
// instead of scribbling over the classic status line. loop(), the echo trainer
// and the QSO Bot keep calling the wrappers, so their behavior is unchanged.

void changeSpeedValue( int t) {
  MorsePreferences::wpm += t;
  MorsePreferences::wpm = constrain(MorsePreferences::wpm, MorsePreferences::wpmMin, MorsePreferences::wpmMax);
  updateTimings();
  if (protocolActive())
      MorseJSON::jsonControl("speed", MorsePreferences::wpm, MorsePreferences::wpmMin, MorsePreferences::wpmMax, false);
}

void changeSpeed( int t) {
  changeSpeedValue(t);
  charCounter = 0;                                    // reset character counter (NVS-write debounce)
  if (m32state != menu_loop) {
      if (MorseOutput::statusLineHasFullLineMessage())   // status line currently shows something else
          updateTopLine();                              // (e.g. a paused-mode message) - full repaint,
      else                                               // not just the narrow WPM field, or its fragments
          displayCWspeed();                     // update display of CW speed
  }
#ifdef CONFIG_AUDIO_A11Y
  // Announce the new speed. announceOverriding() also cuts any clip that is already
  // playing so a fast encoder sweep speaks only the settled value - without it the first
  // detent's clip plays fully (~800 ms) and swallows every detent that fires during
  // playback, and the user hears the initial value AND the final one with nothing in
  // between. Same path serves the echo trainer's speed-adapt step, which fires once per
  // word - exactly the case a blind user wants to hear.
  MorseVoice::announceOverriding(String(MorsePreferences::wpm));
  MorseVoice::announceMore("words per minute");
#endif
}


void changeVolumeValue( int t) {
    MorsePreferences::sidetoneVolume += t+1;
    MorsePreferences::sidetoneVolume = constrain(MorsePreferences::sidetoneVolume, 1, 20) -1;
    //DEBUG(String(MorsePreferences::sidetoneVolume));
    #ifdef CONFIG_TLV320AIC3100
      MorseOutput::soundSetVolume(MorsePreferences::sidetoneVolume);
    #endif
    if (protocolActive())
      MorseJSON::jsonControl("volume", MorsePreferences::sidetoneVolume, MorsePreferences::volumeMin, MorsePreferences::volumeMax, false);
}

void changeVolume( int t) {
    changeVolumeValue(t);
    if (m32state != menu_loop) {
        if (MorseOutput::statusLineHasFullLineMessage())
            updateTopLine();
        else
            MorseOutput::displayVolume((encoderState == volumeSettingMode ? false : true), MorsePreferences::sidetoneVolume);      // sidetone volume;
    }
}

// Koch Preview Char's live "browse while it plays" role: step the picked character and
// restart playback on it immediately, in place - no picker overlay, no mode restart. Mirrors
// cleanStartSettings()'s recipe for "abandon whatever CWword is mid-flight, fetch a fresh one
// on the very next generateCW() tick": CWword must be emptied, not just CWwordPos rewound to 0 -
// generateCW()'s KEY_UP case only calls fetchNewWord() when CWword.length()-CWwordPos <= 0, so
// leaving the old (still non-empty) CWword in place just replays the character being left,
// once per encoder tick, instead of ever reaching the newly picked one.
// How long the encoder has to sit still before the newly selected character is sent.
#define PREVIEW_CHAR_SETTLE_MS 200

void changePreviewChar( int t) {
    uint8_t count = MorsePreferences::kochMaximum;
    int16_t idx = (int16_t) MorsePreferences::previewCharIndex + t;
    if (idx < 0) idx = 0;
    if (idx >= count) idx = count - 1;
    MorsePreferences::previewCharIndex = (uint8_t) idx;

    keyOut(false, true, 0, 0);           // silence whatever element of the previous character
    keyOut(false, false, 0, 0);          // was still sounding, so the new one starts cleanly
    clearText = "";
    CWword = "";
    CWwordPos = 0;
    generatorState = KEY_UP;
    echoTrainerState = SEND_WORD;
    // Wait for the encoder to sit still before sending. Every detent pushes this out again,
    // so spinning through the course is silent and only the character actually landed on is
    // played - rather than each detent starting a character the next one cuts off.
    genTimer = millis() + PREVIEW_CHAR_SETTLE_MS;
    // Full repaint (not the narrow displayPreviewChar() patch): if the top line currently
    // holds a full-width message (e.g. paused - continueMsg4Disp, "Continue with paddle"),
    // updateTopLine() is what actually clears it instead of drawing the character glyph into
    // the middle of it - see updateTopLine()'s own comment.
    if (m32state != menu_loop)
        updateTopLine();
}

void keyTransmitter(boolean noTx) {
#ifdef CONFIG_USB_HOSTIO
   // before the Key Ext Tx gate - whatever CW Keyer keys (paddles, straight key, a memory) always
   // goes out over USB for the selected USB Keying, whatever Key Ext Tx says about the transmitter jack.
   if (morseState == morseKeyer)
      MorseUsbIO::keyed(true, playCW);                               // VBand: Left Ctrl; MIDI Keyer: notes 0 + 30
#endif
  if (noTx )
      return;
   digitalWrite(keyerPin, HIGH);           // turn the LED on, key transmitter, or whatever
#ifdef CONFIG_BLUETOOTH_KEYBOARD
   if ((MorseBluetooth::keyboardMode() & 0x1) == 0x1)
      MorseBluetooth::bluetoothTypeLCTRL(true);
#endif
}


String cleanUpProSigns( const String &input ) {
    /// Expand single-char prosign codes to their display forms.
    /// S→<as>, A→<ka>, N→<kn>, K→<sk>, E→<ve>, B→<bk>, H→ch, R→<err>, U→*
    /// Uses a static char buffer internally — no heap allocations in the loop.
 
    static const struct { char code; const char* expansion; uint8_t expLen; } table[] = {
        { 'S', "<as>",  4 },
        { 'A', "<ka>",  4 },
        { 'N', "<kn>",  4 },
        { 'K', "<sk>",  4 },
        { 'E', "<ve>",  4 },
        { 'B', "<bk>",  4 },
        { 'H', "ch",    2 },
        { 'R', "<err>", 5 },
        { 'U', "*",     1 },
    };
    static const int tableSize = sizeof(table) / sizeof(table[0]);
 
    // Worst case: every char is 'R' expanding to 5 chars = 5× input length.
    // Input is at most ~14 chars (one CW word), so 128 bytes is more than enough.
    static char buf[128];
    int out = 0;
    int len = input.length();
    const char* src = input.c_str();
 
    for (int i = 0; i < len && out < (int)sizeof(buf) - 6; ++i) {
        bool found = false;
        for (int t = 0; t < tableSize; ++t) {
            if (src[i] == table[t].code) {
                memcpy(&buf[out], table[t].expansion, table[t].expLen);
                out += table[t].expLen;
                found = true;
                break;
            }
        }
        if (!found && (uint8_t) src[i] >= 0xC0) {        // national letter code -> UTF-8 (see CWchars[])
            buf[out++] = (char) 0xC3;
            buf[out++] = (char) ((uint8_t) src[i] - 0x40);
            found = true;
        }
        if (!found) {
            buf[out++] = src[i];
        }
    }
    buf[out] = '\0';
 
    return String(buf);          // one allocation, no chained replaces - and the caller's
}                                // string is left alone, see the header for why
 
// WHY THIS IS BETTER:
//   Old code: 9× String::replace(), each scanning the full string and
//   potentially reallocating the heap buffer when expansion is longer
//   than the search term (which it is for 8 of 9 entries).
//   New code: one linear scan, one static stack buffer, one final String
//   assignment. The String assignment at the end still touches the heap,
//   but it's ONE allocation instead of up to 9.
 


//// measure battery voltage in mV

int16_t batteryVoltage() {      /// measure battery voltage and return result in milliVolts
#ifndef CONFIG_MCP73871
#ifdef PIN_ADC_CTRL
  #define	ADC_Ctrl  PIN_ADC_CTRL
  pinMode(ADC_Ctrl,OUTPUT);
#endif
#ifdef PIN_VEXT
//DEBUG("Board version: " + String(MorsePreferences::boardVersion));
      // board version 3 requires Vext being on for reading the battery voltage
      if (MorsePreferences::boardVersion == 3)
         digitalWrite(PIN_VEXT,LOW);
      // board version 4 requires Vext being off for reading the battery voltage
      else if (MorsePreferences::boardVersion == 4)
         digitalWrite(PIN_VEXT, HIGH);
#endif
//DEBUG("Battery Pin: " + String(batteryPin));
#ifdef ARDUINO_heltec_wifi_kit_32_V3
      digitalWrite(ADC_Ctrl,LOW);
        delay(100);
#endif
      double v= 0; int counts = 4;
      for (int i=0; i<counts   ; ++i) {
         v+= ReadVoltage(batteryPin);
         delay(8);
      }
#ifdef ARDUINO_heltec_wifi_kit_32_V3
        digitalWrite(ADC_Ctrl,HIGH);
#endif
      v /= counts;
      //DEBUG("ReadVoltage:" + String(v));
  #ifndef ARDUINO_heltec_wifi_kit_32_V3
      if (MorsePreferences::boardVersion == 4)      // adjust measurement for board version 4
        v *= 1.1;
  #endif

      voltage_raw = v;
  #ifndef ARDUINO_heltec_wifi_kit_32_V3
      v *= (MorsePreferences::vAdjust * VOLT_CALIBRATE);      // adjust measurement and convert to millivolts
  #else
      v = v - 200 + MorsePreferences::vAdjust;
      v *= VOLT_CALIBRATE;
  #endif
  //DEBUG("Battery Voltage Raw mV: " + String((int16_t)v) );
      return (int16_t) v;


#else
// CONFIG_MCP73871  OLD VERSION!
#ifdef CONFIG_BATMEAS_PIN
/*
//delay(1000);
//DEBUG("Measuring battery voltage...");
    //pinMode(CONFIG_BATMEAS_PIN, OUTPUT);
    //digitalWrite(CONFIG_BATMEAS_PIN, LOW); // 
    //delay(10);
//delay(200);
  //pinMode(CONFIG_BATMEAS_PIN, INPUT);
  adcAttachPin(CONFIG_BATMEAS_PIN);
  analogReadResolution(12);
  //analogSetAttenuation(ADC_11db);
  analogSetPinAttenuation(CONFIG_BATMEAS_PIN,ADC_6db); // 6db is a good fit with the used voltage divider, ~1.3V for a full 4.2V battery
  double reading = 0.0;
  
  for (int i = 0; i<10; i++) {
    reading += (1750.0 * (analogRead(CONFIG_BATMEAS_PIN) / 4095.0)) ; // 6 db atten = 1750mV max
     //DEBUG("Reading " + String(i) + ": " + String(reading) );
    delay(5);
  }
  reading /= 10.0;
  int16_t mvolt = ((reading  * MorsePreferences::vAdjust * 1.0) / DEFAULT_VADJUST) * 3.5; // 470k/1000k voltage divider was 3.43
  voltage_raw = reading; // store raw voltage reading for later use
  delay(1000);
  //DEBUG("Reading average: " + String(voltage_raw) );
  //DEBUG("vAdjust: " + String(MorsePreferences::vAdjust) );
  //DEBUG("ReadVoltage mv:" + String(mvolt));
  
  return mvolt;
  */
  fadcInit(1, CONFIG_BATMEAS_PIN);
  int16_t mvolt = 0;
  for (int i = 0; i < 4; ++i) { // 4 measurements to achieve higher quality
      mvolt += analogReadMilliVoltsFast(CONFIG_BATMEAS_PIN-1); //channels start at 0, pins at 1
//delay(5);
    }
    //    DEBUG("ReadVoltage mvolt:" + String(mvolt));
    //  int16_t mvolt = analogReadMilliVoltsFast(CONFIG_BATMEAS_PIN-1); 
  return ((int) (mvolt * 3.275) / 4); // adjust for voltage divider, divide by four for averaging
#else
  return 0; // no battery measurement in pocketwroom PCB < 4.1
#endif
///// CONFIG_MCP73871  
#endif
///// #ifndef CONFIG_MCP73871
}



double ReadVoltage(byte pin){
  adcAttachPin(pin);
  analogSetClockDiv(128);           //  this value was found by experimenting - no clue what it really does :-(
  analogSetPinAttenuation(pin,ADC_11db);
  double reading = analogRead(pin); // Reference voltage is 3v3 so maximum reading is 3v3 = 4095 in range 0 to 4095
  analogSetClockDiv(1); // 5ms

  //DEBUG("ReadVoltage:" + String(reading));
  if(reading < 4 || reading > 4092)     /// invalid measurement
    return 0;

#ifndef ARDUINO_heltec_wifi_kit_32_V3
  //return -0.000000000009824 * pow(reading,3) + 0.000000016557283 * pow(reading,2) + 0.000854596860691 * reading + 0.065440348345433;
  return (-0.000000000000016 * pow(reading,4) + 0.000000000118171 * pow(reading,3)- 0.000000301211691 * pow(reading,2)+ 0.001109019271794 * reading + 0.034143524634089);
  // Added an improved polynomial, use either, comment out as required
#else
//DEBUG("V raw:" + String(reading));
  if (reading < 0.838)
    reading = reading - (reading-616)/4.5;
  else
    reading = reading - (1006 - reading)/4.5;
// DEBUG("V corrected:" + String(reading));
  return reading;
  //return -0.000000000009824 * pow(reading,3) + 0.000000016557283 * pow(reading,2) + 0.000854596860691 * reading + 0.065440348345433;
#endif
}



void checkShutDown(boolean enforce) {       /// if enforce == true, we shut donw even if there was no time-out
  unsigned long timeOut;

  if (protocolActive() && !enforce) {     /// no time-out while a protocol session (USB or BLE) holds the device, unless forced;
    MorseOutput::resetTOT();              /// keep the clock fresh, so that the full time-out starts only when the session ends
    return;
  }
  if (MorsePreferences::pliste[posTimeOut].value || enforce) {
      timeOut = 300000UL * MorsePreferences::pliste[posTimeOut].value;
    if ((millis() - MorseOutput::TOTcounter) > timeOut || enforce == true )  {
          MorseOutput::clearDisplay();
          MorseOutput::printOnScroll(1, INVERSE_BOLD, 0,  "Power OFF...");
          MorseOutput::printOnScroll(2, REGULAR, 0, "FN to turn ON");
          if (protocolActive())
                  MorseJSON::jsonCreate("message", "Power off", "");
          MorseOutput::refreshDisplay();
          delay (1500);
          shutMeDown();
      }
  }
}

void shutMeDown() {
  MorsePreferences::writeVolume();   // volume may have been changed without returning to the menu
#ifdef CONFIG_PRACTICE_STATS
  MorsePracticeStats::endSegment();  // flush any open segment so it isn't lost across deep sleep
#endif
  MorseOutput::sleep();     /// shut down Heltec display
  if (protocolActive())
    MorseJSON::jsonError("M32 SLEEP SHUTDOWN BY USER");
#ifdef CONFIG_BLE_SERIAL
  MorseBleSerial::txFlush(300);       // best-effort: let the shutdown notice reach a live BLE client
#endif

  esp_sleep_enable_ext0_wakeup(GPIO_NUM_0, 0); //1 = High, 0 = Low
#ifdef LORA_RADIOLIB
  radio.sleep();
#endif
  
WiFi.disconnect(true, false);
  delay(100);
  WiFi.mode(WIFI_OFF);
  MorseOutput::soundSuspend();
#ifdef PIN_VEXT
  digitalWrite(PIN_VEXT, ! VEXT_ON_VALUE);
  delay(100);
#endif
  /*esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH,   ESP_PD_OPTION_ON);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_SLOW_MEM, ESP_PD_OPTION_ON);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_FAST_MEM, ESP_PD_OPTION_ON);
    esp_sleep_pd_config(ESP_PD_DOMAIN_XTAL,         ESP_PD_OPTION_ON);*/

  esp_deep_sleep_start();         // go to deep sleep
  //esp_restart();
  //return;
}



/// cwForTx packs element info (dit, dah, interelement space) into a String that can be sent via LoRA
///  element can be:
///  0: inter-element space
///  1: dit
///  2: dah
///  3: end of word -: cwForTx returns a string that is ready for sending to the LoRa transceiver

void cwForTx (int element) {
  static int pairCounter = 0;
  uint8_t temp;
  uint8_t header;
  uint8_t wpm;

  if (pairCounter == 0) {    // we start a brand new word for LoRA/Wifi - clear buffer and set speed first
      for (int i=0; i<sizeof(cwTxBuffer); ++i)
          cwTxBuffer[i] = (char) 0;
      /// 1st byte: version + serial number
      header = ++cwTxSerial % 64;
      //DEBUG("cwTxSerial: " + String(cwTxSerial));
      header += CW_TRX_PROTO_VERSION * 64;        //// shift VERSION left 6 bits and add to the serial number
      cwTxBuffer[0] = header;
      wpm = (MorsePreferences::pliste[posCurtisMode].value == STRAIGHTKEY && morseState != morseGenerator) ? keyDecoder.getWpm() : MorsePreferences::wpm;
      temp = wpm * 4;                   /// shift left 2 bits
      cwTxBuffer[1] |= temp;
      pairCounter = 7;                    /// so far we have used 7 bit pairs: 4 in the first byte (protocol version+serial); 3 in the 2nd byte (wpm)
      }
      else if (pairCounter > sizeof(cwTxBuffer)*4 -4) { // prevent buffer overflow
          return;
      }

  temp = element & B011;      /// take the two right bits

  if (temp && (temp != 3)) {                 /// no need to do the operation with 0, nor with B11
      temp = temp << (2*(3-(pairCounter % 4)));
      cwTxBuffer[pairCounter/4] |= temp;
  }

  /// now increment, unless we got end of word
  /// have we get end of word, we got end of character (0) before

  if (temp != 3)
      ++pairCounter;
  else {
      --pairCounter; /// we are at end of word and step back to end of character
      if (pairCounter % 4 != 0)      {           // do nothing if we have a zero in the topmost two bits already, as this was end of character
          temp = temp << (2*(3-(pairCounter % 4)));
          cwTxBuffer[pairCounter/4] |= temp;
      }
      pairCounter = 0;
  }
}


void sendWithLora() {           // hand this string over as payload to the LoRA transceiver
#ifdef LORA_RADIOLIB
  int state = radio.transmit(cwTxBuffer);
  if (state != RADIOLIB_ERR_NONE) {
    DEBUG(F("Lora TX ERROR!"));
  }
  if (morseState == loraTrx)
    loraReceived=false; // hack as receive interrupt is also triggered on transmit
    radio.startReceive();
#endif
}

void sendWithWifi() {           // hand this string over as payload to the WiFi transceiver
  // send packet
  //      const char* peerHost = MorsePreferences::wlanTRXPeer.c_str();
  //      IPAddress peerIP;
  //      if (MorsePreferences::wlanTRXPeer.length() == 0) {
  //          peerHost = "255.255.255.255"; // send to local broadcast IP if not set
  //      }
  //      if (!peerIP.fromString(peerHost)) {    // try to interpret the peer as an ip address...
  //          WiFi.hostByName(peerHost, peerIP); // ...and resolve peer into ip address if that fails
  //      }
  //DEBUG("Send with WiFi! " + String(cwTxBuffer));

  if (!MorsePreferences::useEspNow) {
    MorseWiFi::audp.writeTo((uint8_t*)cwTxBuffer, strlen(cwTxBuffer), peerIP, MORSERINOPORT);
      //MorseWiFi::udp.beginPacket(peerIP, MORSERINOPORT);
      //MorseWiFi::udp.print(cwTxBuffer);
      //MorseWiFi::udp.endPacket();
  }
  else {
      quickEspNow.send (ESPNOW_BROADCAST_ADDRESS, (uint8_t*)cwTxBuffer, strlen(cwTxBuffer));
  }
}

void onLoraReceive(){
#ifdef LORA_RADIOLIB
  int packetSize = radio.getPacketLength();
  u_int maxl = sizeof(cwTxBuffer) < packetSize ? sizeof(cwTxBuffer) : packetSize;
  String result;
  String reason = "";
  reason.reserve(9);
  result.reserve(sizeof(cwTxBuffer));   // we should never receive a packet longer than the sender is allowed to send!
  result = "";

  // received a packet
  int state = radio.readData(result, maxl);
  if (state == RADIOLIB_ERR_NONE) {
    //DEBUG(F("[SX12xx] Received packet!"));
    //DEBUG("@2162: 0st byte: " + String(int(result.charAt(0)), BIN ));
    //DEBUG("@2162: 1st byte: " + String(int(result.charAt(1)), BIN ));
    //DEBUG("@2162: 2nd byte: " + String(int(result.charAt(2)), BIN ));
    if (sizeof(cwTxBuffer) < packetSize)
      reason = "LENGTH";
    if ((result.charAt(0) & 0b11000000) != 0b01000000)  {     // check protocol version #
      reason = "PROT.VER";
      goto error;
    }
    if ((result.charAt(1) & 0b00000011) && packetSize <= sizeof(cwTxBuffer)) {    // 1st actual morse element must not be 0b00
      //DEBUG("@2170: packetSize: " + String(packetSize));
        storePacket(radio.getRSSI(), result);
        return;
    }
    if (reason == "")
      reason = "EOFC";
    error:    DEBUG("Invalid LoRa Packet: " + reason + "! Discarded...");
  } else {
    DEBUG(F("[SX12xx] INVALID PACKET!"));
  }
#endif
}

void onWifiReceive(AsyncUDPPacket packet) {
  u_int maxl = sizeof(cwTxBuffer) < packet.length() ? sizeof(cwTxBuffer) : packet.length();
  String result;

  result.reserve(sizeof(cwTxBuffer));   // we should never receive a packet longer than the sender is allowed to send!
  result = "";
    //DEBUG("@2172: onWiFiReceive: packetSize = " + String(packet.length()));

  if (packet.length() == 0)             // empty (= keepalive) packet
    return;
  for (int i = 0; i < maxl; i++) {
    result += (char)packet.data()[i];
  }
  //DEBUG("WifiReceive! " + String(result));
    //DEBUG("@2178: protocol version = " + String((result.charAt(1) & 0b11000000)));


  if (packet.length() <= sizeof(cwTxBuffer))
      storePacket(WiFi.RSSI(), result);
  else
      DEBUG("UDP Packet longer than sizeof(cwTxBuffer) bytes! Discarded...");
}

void onEspnowRecv(const uint8_t* mac, const uint8_t* data, uint8_t len, signed int rssi, bool broadcast)
{
    // Morsel multiplayer: intercept its own protocol packets (magic "MSL").
    #ifdef CONFIG_CW_GAME
    if (MorseMorsel::morselNetMode && broadcast && len >= 5 &&
        data[0] == 'M' && data[1] == 'S' && data[2] == 'L') {
        MorseMorsel::mslNetOnRecv(mac, data, len);
        return;
    }
    #endif

    // Grid-maze games (Trailblazer / Fox Hunt) multiplayer: same model,
    // protocol magic "GRD".
    #ifdef CONFIG_CW_GAME
    if (MorseGridNet::gridNetMode && broadcast && len >= 5 &&
        data[0] == 'G' && data[1] == 'R' && data[2] == 'D') {
        MorseGridNet::onRecv(mac, data, len);
        return;
    }
    #endif

    // Fight the Pileup multiplayer: intercept its plain-text /ftp/ packets
    // (beacons, attacks, ...). Must run BEFORE the MOPP branch below, or a
    // /ftp/ packet would be mis-decoded as CW elements. Callback context:
    // hand off to a copy-and-return ring filler, do not parse here.
    #ifdef CONFIG_CW_GAME
    if (pileupMode && broadcast && len >= FTP_MAGIC_LEN &&
        memcmp(data, FTP_MAGIC, FTP_MAGIC_LEN) == 0) {
        MorsePileup::ftpNetOnRecv(mac, data, len);
        return;
    }
    #endif

    // Pileup game: intercept and decode MOPP packet to text
    #ifdef CONFIG_CW_GAME
    if (pileupMode && len > 2 && broadcast) {
        // Decode MOPP elements from packet
        String elements = "";
        for (int i = 2; i < len; i++) {
            uint8_t c = data[i];
            int startBit = (i == 2) ? 2 : 0;  // byte 2 has 2 bits used by WPM
            for (int j = startBit; j < 4; j++) {
                uint8_t elem = (c >> (2 * (3 - j))) & 0x03;
                if (elem == 3) goto pileup_eow;  // end of word
                elements += (char)(elem + '0');
            }
        }
        pileup_eow:
        pileupRxText = CWwordToClearText(elements);
        pileupRxReady = true;
        return;
    }
    #endif
    if (morseState != wifiTrx)
    return;
  u_int maxl = sizeof(cwTxBuffer) < len ? sizeof(cwTxBuffer) : len;
  String result;

  result.reserve(sizeof(cwTxBuffer));   // we should never receive a packet longer than the sender is allowed to send!
  result = "";

  if (len == 0 || !broadcast)             // empty (= keepalive) packet, or not broadcast
    return;
  for (int i = 0; i < maxl; i++) {
    result += (char)data[i];
  }
  //DEBUG("@2178: protocol version = " + String((result.charAt(1) & 0b11000000)));

  if (len <= sizeof(cwTxBuffer))
      storePacket(rssi, result);
  else
      DEBUG("ESPNOW Packet longer than sizeof(cwTxBuffer) bytes! Discarded...");
}

String CWwordToClearText(String cwword) {             // decode the Morse code character in cwword to clear text
  int ptr = 0;
  String result;
  result.reserve(40);
  String symbol;
  symbol.reserve(5);

  result = "";
  for (int i = 0; i < cwword.length(); ++i) {
      char c = cwword[i];
      switch (c) {
          case '1': ptr = CWtree[ptr].dit;
                    break;
          case '2': ptr = CWtree[ptr].dah;
                    break;
          case '0': symbol = decodedSymbol(ptr);
                    ptr = 0;
                    result += symbol;
                    break;
      }
  }
  symbol = decodedSymbol(ptr);
  result += symbol;
  return encodeProSigns(result);
}

// The Decoder Chars set in force right now (decodedSymbol(), MorseDecoder.cpp): CW Keyer, Decoder, the
// transceivers, and the Echo/Koch trainers - there decodedSymbol() first prefers the letter the target
// word contains, so a correctly keyed <kn> is never shown (and judged) as ITU's "(". The games and the
// QSO Bot match single characters against ASCII text of their own and always decode Standard.
// The letters of the Decoder Chars set chosen in the preferences, as generator codes: what the Practice
// Set picker offers beyond the plain characters (CWchars[0..50]). Standard (and the Accessibility
// Edition, which has no such preference) is ä ö ü ch - already voiced there.
const char* decoderSetLetters() {
#ifdef CONFIG_AUDIO_A11Y
  uint8_t set = DEC_CHARS_STANDARD;
#else
  uint8_t set = MorsePreferences::pliste[posDecoderChars].value;
#endif
  switch (set) {
    case DEC_CHARS_ITU:      return "\xE4\xF6\xFC" "H" "()" "\xE9";
    case DEC_CHARS_FR_ES_PT: return "\xE4\xF6\xFC" "H" "\xE0\xE9\xE8\xE7\xF1";
    case DEC_CHARS_SV_FI:    return "\xE5\xE4\xF6\xFC" "H";
    case DEC_CHARS_DA_NO:    return "\xE5\xE6\xF8\xFC" "H";
    default:                 return "\xE4\xF6\xFC" "H";
  }
}

uint8_t decoderCharSet() {
#ifdef CONFIG_AUDIO_A11Y
  return DEC_CHARS_STANDARD;                    // the preference is not in the Accessibility Edition
#else
  if (gameMode)
    return DEC_CHARS_STANDARD;
#ifdef CONFIG_QSO_BOT
  if (qsoBotMode)
    return DEC_CHARS_STANDARD;
#endif
  switch (morseState) {
    case morseKeyer: case loraTrx: case wifiTrx: case morseTrx: case morseDecoder: case echoTrainer:
    case kipKeyer:                              // Remote Keyer = the CW Keyer's body, decodes the operator's keying
    case kipRig:                                // decodes nothing today (status lines only) - listed so it follows suit if it ever does
      return MorsePreferences::pliste[posDecoderChars].value;
    default:
      return DEC_CHARS_STANDARD;
  }
#endif
}



///// National letters as one-byte codes (see CWchars[]) /////

// The second byte of a UTF-8 0xC3 pair (a Latin-1 letter, either case) as generator text: the one-byte
// code for the letters Morse has a code for, the plain letter for the accented ones it has not
// (á í ó ú â ê ô ã õ ... are sent without the accent, as operators do), "ss" for ß, "" for the rest.
static const char* foldLatin1(uint8_t b) {
    uint8_t l = b + 0x40;                                          // C3 xx is U+00xx+0x40: the Latin-1 value
    if (l >= 0xC0 && l <= 0xDE && l != 0xD7) l += 0x20;            // capital -> small (not ×, not ß)
    switch (l) {
        case 0xE4: return "\xE4";  case 0xF6: return "\xF6";  case 0xFC: return "\xFC";   // ä ö ü
        case 0xE9: return "\xE9";  case 0xE8: return "\xE8";  case 0xE0: return "\xE0";   // é è à
        case 0xE7: return "\xE7";  case 0xF1: return "\xF1";                              // ç ñ
        case 0xE5: return "\xE5";  case 0xE6: return "\xE6";  case 0xF8: return "\xF8";   // å æ ø
        case 0xE1: case 0xE2: case 0xE3:            return "a";
        case 0xEA: case 0xEB:                       return "e";
        case 0xEC: case 0xED: case 0xEE: case 0xEF: return "i";
        case 0xF2: case 0xF3: case 0xF4: case 0xF5: return "o";
        case 0xF9: case 0xFA: case 0xFB:            return "u";
        case 0xFD: case 0xFF:                       return "y";
        case 0xDF:                                  return "ss";       // ß
        default:                                    return "";
    }
}

// UTF-8 -> generator codes: every 0xC3 pair through foldLatin1(), everything else (ASCII, and the
// uppercase prosign codes) unchanged. For text arriving from outside - the serial protocol.
String utf8ToCodes(const String& s) {
    String out;
    out.reserve(s.length());
    for (unsigned int i = 0; i < s.length(); ++i) {
        uint8_t c = (uint8_t) s.charAt(i);
        if (c == 0xC3 && i + 1 < s.length())
            out += foldLatin1((uint8_t) s.charAt(++i));
        else if (c < 0x80)
            out += (char) c;                                       // other non-ASCII: no Morse code, dropped
    }
    return out;
}

// Generator codes -> UTF-8: the one-byte national letters become their two-byte form, everything else
// (prosign codes included) is left alone. For raw sets sent on as they are - the protocol's
// customchars/practicechars, the practice statistics; anything shown goes through cleanUpProSigns().
String codesToUtf8(const String& s) {
    String out;
    out.reserve(s.length() + 4);
    for (unsigned int i = 0; i < s.length(); ++i) {
        uint8_t c = (uint8_t) s.charAt(i);
        if (c >= 0xC0) { out += (char) 0xC3; out += (char) (c - 0x40); }
        else out += (char) c;
    }
    return out;
}

String encodeProSigns( String &input ) {
    /// Compress prosign display forms to single-char codes.
    /// <as>→S, <ka>→A, <kn>→N, <sk>→K, <ve>→E, <bk>→B, <ch>→H, <err>→R, *→U
 
    static const struct { const char* seq; uint8_t seqLen; char code; } table[] = {
        { "<as>",  4, 'S' },
        { "<ka>",  4, 'A' },
        { "<kn>",  4, 'N' },
        { "<sk>",  4, 'K' },
        { "<ve>",  4, 'E' },
        { "<bk>",  4, 'B' },
        { "<ch>",  4, 'H' },
        { "<err>", 5, 'R' },
        { "*",     1, 'U' },
    };
    static const int tableSize = sizeof(table) / sizeof(table[0]);
 
    static char buf[64];
    int out = 0;
    int len = input.length();
    const char* src = input.c_str();
 
    for (int i = 0; i < len && out < (int)sizeof(buf) - 2; ) {
        bool found = false;
        for (int t = 0; t < tableSize; ++t) {
            if (i + table[t].seqLen <= len &&
                memcmp(&src[i], table[t].seq, table[t].seqLen) == 0) {
                buf[out++] = table[t].code;
                i += table[t].seqLen;
                found = true;
                break;
            }
        }
        if (!found && (uint8_t) src[i] == 0xC3 && i + 1 < len) {   // decoded national letter -> its code
            for (const char* f = foldLatin1((uint8_t) src[i + 1]); *f && out < (int)sizeof(buf) - 2; ++f)
                buf[out++] = *f;
            i += 2;
            found = true;
        }
        if (!found) {
            buf[out++] = src[i++];
        }
    }
    buf[out] = '\0';
 
    input = buf;
    return input;
}
 
//// new buffer code: unpack when needed, to save buffer space. We just use 1024 bytes of buffer, instead of 32k!
//// in addition to the received packet, we need to store the RSSI as 8 bit positive number
//// (it is always between -20 and -150, so an 8bit integer is fine as long as we store it without sign as an unsigned number)
//// the buffer is a 1024 byte ring buffer with two pointers:
////   nextBuRead where the next packet starts for reading it out; is incremented by l to get the next buffer read position
////      you can read a packet as long as the buffer is not empty, so we need to check bytesBuFree before we read! if it is 1024, the buffer is empty!
////      with a read, the bytesBuFree has to be increased by the number of bytes read
////   nextBuWrite where the next packet should be written; @write:
////       increment nextBuWrite by l to get new pointer; and decrement bytesBuFree by l to get new free space
//// we also need a variable that shows how many bytes are free (not in use): bytesBuFree
//// if the next packet to be stored is larger than bytesBuFree, it is discarded
//// structure of each packet:
////    l:  1 uint8_t length of packet
////    r:  1 uint8_t rssi as a positive number
////    d:  (var. length) data packet as received by LoRa
//// functions:
////    int cwBuWrite(int rssi, String packet): returns length of buffer if successful. otherwise 0
////    uint8_t cwBuRead(uint8_t* buIndex): returns length of packet, and index where to read in buffer by reference
////    boolean cwBuReady():  true if there is something in the buffer, false otherwise
////      example:
////        (somewhere else as global var: ourBuffer[256]
////        uint8_t myIndex;
////        uint8_t mylength;
////        foo() {
////          myLength = cwBuRead(&myIndex);
////          if (myLength != 0)
////            doSomethingWith(ourBuffer[myIndex], myLength);
////        }


uint8_t cwBuWrite(int rssi, String packet) {
////   int cwBuWrite(int rssi, String packet): returns length of buffer if successful. otherwise 0
////   nextBuWrite where the next packet should be written; @write:
////       increment nextBuWrite by l to get new pointer; and decrement bytesBuFree by l to get new free space
  uint8_t l, posRssi;

  posRssi = (uint8_t) abs(rssi);
  l = 2 + packet.length();
  if (byteBuFree < l)                               // buffer full - discard packet
      return 0;
  cwRxBuffer[nextBuWrite++] = l;
  cwRxBuffer[nextBuWrite++] = posRssi;
  for (int i = 0; i < packet.length(); ++i) {       // do this for all chars in the packet
    cwRxBuffer [nextBuWrite++] = packet[i];       // at end nextBuWrite is alread where it should be
  }
  byteBuFree -= l;
  return l;
}

boolean cwBuReady() {
  if (byteBuFree == sizeof(cwRxBuffer))
    return (false);
  else {
    return true;
  }
}


uint8_t cwBuRead(uint8_t* buIndex) {
////    uint8_t cwBuRead(uint8_t* buIndex): returns length of packet, and index where to read in buffer by reference
  uint8_t l;
  if (byteBuFree == sizeof(cwRxBuffer))
    return 0;
  else {
    l = cwRxBuffer[nextBuRead++];
    *buIndex = nextBuRead;
    byteBuFree += l;
    --l;
    //DEBUG("@2887: cwBuRead: length: " + String(l) + " bytes, free buffer: " + String(byteBuFree));
    nextBuRead += l;
    return l;
  }
}



void storePacket(int rssi, String packet) {             // whenever we receive something, we just store it in our buffer
  if (cwBuWrite(rssi, packet) == 0)
    DEBUG("cw Buffer full");
}


/// decodePacket analyzes packet as received and stored in buffer
/// returns the header byte (protocol version*64 + 6bit packet serial number
//// byte 0 (added by receiver): RSSI
//// byte 1: header; first two bits are the protocol version (curently 01), plus 6 bit packet serial number (starting from random)
//// byte 2: first 6 bits are wpm (must be between 5 and 60; values 00 - 04 and 61 to 63 are invalid), the remaining 2 bits are already data payload!


uint8_t decodePacket(int* rssi, int* wpm, String* cwword) {
  uint8_t l, c, header=0;
  uint8_t index = 0;
  int i;

  l = cwBuRead(&index);           // where are we in  the buffer, and how long is the total packet inkl. rssi byte?
  for (i = 0; i < l; ++i) {     // decoding loop
    c = cwRxBuffer[index+i];

    switch (i) {
      case  0:  * rssi = (int) (-1 * c);    // the rssi byte
                break;
      case  1:  header = c;
                break;
      case  2:  *wpm = (uint8_t) (c >> 2);  // the first data byte contains the wpm info in the first six bits, and actual morse in the remaining two bits
                                            // now take remaining two bits and store them in CWword as ASCII
                *cwword = (char) ((c & B011) +48);
                break;
      default:                              // decode the rest of the packet; we do this for all but the first byte  /// we need to handle end of word!!! therefore the break
                for (int j = 0; j < 4; ++j) {
                    char cc = ((c >> 2*(3-j)) & B011) ;                // we store them as ASCII characters 0,1,2,3 !
                    if (cc != 3) {
                        *cwword  += (char) (cc + 48);
                    }
                    else goto endloop;                                       // EOW
                }
                break;
    } // end switch
  }   // end for
  endloop:
    if (i < (l-1)) {             // we found EOW, but the packet continues! must be a spurious packet!
      *cwword = "";
      return 0;
    }

  return header;
}      // end decodePacket


///// side tone and external trx key function

void keyOut(boolean on,  boolean fromHere, int f, int volume) {
  //// generate a side-tone with frequency f when on==true, or turn it off
  //// differentiate external (decoder, sometimes cw_generate) and internal (keyer, sometimes Cw-generate) side tones - parameter fromHere
  //// key transmitter (and line-out audio if we are in a suitable mode) - parameter noTx true: do not key transmitter

  static boolean intTone = false;
  static boolean extTone = false;

  static int intPitch, extPitch;

  boolean noTx = true;
  switch (MorsePreferences::pliste[posKeyExternalTx].value) {
      case 0: //noTx = true;                            // par "Key Ext Tx" = NEVER //true has already been set
              break;
      case 1: if ((morseState == morseKeyer || morseState ==  morseTrx) && fromHere)           //  CW Keyer Only (also CW Trx)
                noTx = false;
              break;
      case 2: if ((morseState == morseKeyer || morseState == morseGenerator) && fromHere)   // CW Keyer && generator
                noTx = false;
              break;
      case 3: if ( ((morseState == morseKeyer || morseState == morseGenerator || morseState ==  morseTrx) && fromHere) ||
                   ((morseState == loraTrx || morseState == wifiTrx) && !fromHere) )
                noTx = false;
      default:  break;
  }
  if (practiceMode())
      noTx = true;          // practice is local: neither the prompts nor the answers key a transmitter
  boolean sidetone = true;
#ifdef CONFIG_WINKEYER
  // WinKeyer is a keyer: every "Key Ext Tx" value but Never includes it. The host's pin config
  // (key outputs, sidetone), paddle-only sidetone, paddle watchdog and paddle mute decide the rest.
  if (morseState == morseWinKeyer) {
      noTx = !(fromHere && MorsePreferences::pliste[posKeyExternalTx].value != 0 && MorseWinKeyer::txWanted());
      sidetone = MorseWinKeyer::sidetoneWanted();
  }
#endif
#ifdef REMOTE_WINKEYER
  // Remote WinKeyer keys the remote rig, never the local jack (D12d): noTx stays true, as it does for Remote Keyer,
  // whatever Key ext TX says. The host's pin config and the paddle watchdog/mute gate the remote line instead
  // (kipEdge below), and the sidetone follows the host as in WinKeyer.
  boolean kipEdge = true;
  if (morseState == morseRemoteWinKeyer) {
      sidetone = MorseWinKeyer::sidetoneWanted();
      kipEdge = fromHere && MorseWinKeyer::txWanted();
  }
#endif

//DEBUG("keyOut: " + String(on) + String(fromHere) + String(noTx));
  if (on) {
      if (fromHere) {
        intPitch = f;
        intTone = true;
        if (sidetone)
          MorseOutput::pwmTone(intPitch, volume, true);
        else
          delay(KEYOUT_EDGE_MS);              // muted (WinKeyer): the key line keeps the sidetone path's timing
      } else {                    // not from here
        extTone = true;
        extPitch = f;
        if (!intTone)
          MorseOutput::pwmTone(extPitch, volume, MorsePreferences::pliste[posExtAudioOnDecode].value);      // set to true if you want external audio out!
        }
#ifdef CONFIG_M32KIP
#ifdef REMOTE_WINKEYER
      if (kipEdge)                      // a key-up always passes (below), so a gate that closes mid-mark cannot hold the rig
#endif
      MorseKipKeyer::noteEdge(true);    // Remote Keyer: the edge is timestamped exactly where the local
#endif                                  // TX line would move, which is what spec §10.1 asks for source 0
      keyTransmitter(noTx);

  } else {                      // key off
        if (fromHere) {
          intTone = false;
          if (extTone)
            MorseOutput::pwmTone(extPitch, volume, MorsePreferences::pliste[posExtAudioOnDecode].value);
          else
            MorseOutput::pwmNoTone(volume);
        } else {                 // not from here
          extTone = false;
          if (!intTone)
            MorseOutput::pwmNoTone(volume);
        }
#ifdef CONFIG_M32KIP
        MorseKipKeyer::noteEdge(false);
#endif
        digitalWrite(keyerPin, LOW);      // stop keying Tx
#ifdef CONFIG_BLUETOOTH_KEYBOARD
        if ((MorseBluetooth::keyboardMode() & 0x1) == 0x1)
          MorseBluetooth::bluetoothTypeLCTRL(false);
#endif
#ifdef CONFIG_USB_HOSTIO
        MorseUsbIO::keyed(false);         // always release, whatever the mode or preference
#endif
  }   // end key off
}

///////////////// a test function for adjusting audio levels

void audioLevelAdjust() {
    uint16_t i, maxi, mini;
    uint16_t dataSize = 1216;
    uint16_t testData[dataSize];

     MorseOutput::clearDisplay();

  #ifdef CONFIG_SOUND_I2S
    MorseOutput::printOnScroll(0, BOLD, 0, "Key ON");
    MorseOutput::printOnScroll(1, REGULAR, 0, "End with FN");
    //keyTx = true;
    keyOut(true,  true, 698, MorsePreferences::sidetoneVolume);                                  /// we generate a side tone, f=698 Hz, also on line-out, but with vol down on speaker
    while (true) {                                                       // we also key the transmitter (can be used for tuning the Tx...)
        Buttons::volButton.Update();
        if (Buttons::volButton.clicks)
            break; 
    } // end while
    keyOut(false,  true, 698, 0);      
  #else

    MorseOutput::printOnScroll(0, BOLD, 0, "Audio In Adj.");
    MorseOutput::printOnScroll(1, REGULAR, 0, "End with FN");
    //keyTx = true;
    keyOut(true,  true, 698, 0);                                  /// we generate a side tone, f=698 Hz, also on line-out, but with vol down on speaker
    boolean fnPressed = false;
    while (true) {                                                       // we also key the transmitter (can be used for tuning the Tx...)
        Buttons::volButton.Update();
        if (fnPressed || Buttons::volButton.clicks)
            break;                                                /// pressing the red button gets you out of this mode!
        // One round - 1216 samples plus a full OLED redraw - takes long enough for a quick tap on FN
        // to fall between two polls and be missed, so FN is polled while sampling too. ClickButton
        // shows a click for one Update() only, hence the latch.
        for (i = 0; i < dataSize ; ++i) {
            testData[i] = analogRead(audioInPin);                 /// read analog input
            if ((i & 63) == 0) {
                Buttons::volButton.Update();
                if (Buttons::volButton.clicks)
                    fnPressed = true;
            }
        }
        maxi = mini = testData[0];
        for (i = 1; i< dataSize ; ++i) {
            if (testData[i] < mini)
              mini = testData[i];
            if (testData[i] > maxi)
              maxi = testData[i];
        }
        //DEBUG("From " + String(mini) + " to " + String(maxi));
        MorseOutput::showVolumeScope(mini, maxi);
    } // end while
    keyOut(false,  true, 698, 0);                                  /// stop keying
    //keyTx = true;
  #endif
}

////////////////////////// memoryKeyer /////////////////

void memoryKeyer() {

    // fill the list variables
    memList[0] = maxMemCount = 0;
    for (int i = 0; i<8; ++i) {
      if (MorsePreferences::cwMemMask & 1 << i) {
        memList[maxMemCount+1] = i+1;
        ++maxMemCount;
      }
    } // end for

    // display memories, change by rotating encoder, until one or "exit" is selected
    // if no memories are non-empty, show error message and return
    // if a memory is selected, play it
    MorseOutput::clearStatusLine();
    if (maxMemCount == 0) {                   // no memories have been set
      MorseOutput::printOnStatusLine(true, 0, "No memories stored");
      if (protocolActive())
          MorseJSON::jsonCreate("message", "No memories stored!", "");
      delay(500);
      updateTopLine();
      return;
    } else {                        // let user choose
      dispMem(memList[ptr]);
      encoderState = memSelMode;
      return;
    }
}


void dispMem(int8_t memNo) {
  MorseOutput::clearStatusLine();
  if (memNo == 0)   {    // exit
    MorseOutput::printOnStatusLine(true, 0, "EXIT");
    if (protocolActive()) MorseJSON::jsonCreate("message", "Click to Exit", "");
  }
  else {
    String Number = (memNo < 3 ? "R" : "_") + String(memNo) + ": " ;
    String Value = Number + String(MorsePreferences::cwMem[memNo-1]);
    Value = Value.substring(0,18);
    MorseOutput::printOnStatusLine(false, 0, Value);
    if (protocolActive()) MorseJSON::jsonCreate("message", "Memory " + Value, "");
    }
}


void preparePlay(int8_t memNo) {
    cwPlayDone(true);                       // the operator's memory replaces a client's cw/play that was still running
    playCWBuffer = String(MorsePreferences::cwMem[memNo-1]);
    playCWIndex = 0;
    playCWMaxIndex = playCWBuffer.length();
    startFirst = false;
    playCW = true;
    if ((memNo < 3))
            repeatPlayCW = true;
}

////////////////////////// getM32PWord() ///////////////   for cw play command in M32protocol

String getM32PWord() {
  String result = "";
  result.reserve(128);
  byte c;

  if (playCWIndex >= playCWMaxIndex)
    if (repeatPlayCW)
      playCWIndex = 0;
    else
      return "";
  while (playCWIndex < playCWMaxIndex) {
    c = playCWBuffer.charAt(playCWIndex);
    ++playCWIndex;
    if (isSpace(c))
      break;
    else
      result += (char) c;
  }
  result = cleanUpText(result);
  return result;
}

// protocol 1.6: will the cw/play buffer still sound anything? Reads ahead the way getM32PWord() and fetchNewWord()
// would, without consuming: a word that cleans up to nothing, or a pause (\p), does not count. Called once per
// played word, at its end - never while an element is sounding.
boolean playCWHasMore() {
  if (repeatPlayCW)
    return playCWMaxIndex > 0;              // repeats until stopped
  String word;
  word.reserve(32);
  for (int i = playCWIndex; i <= playCWMaxIndex; ++i) {     // int: one past a 255 maximum must not wrap
    char c = (i < playCWMaxIndex) ? playCWBuffer.charAt(i) : ' ';
    if (!isSpace(c)) {
      word += c;
      continue;
    }
    if (word.length() == 0)
      continue;
    word = cleanUpText(word);
    word.replace("T", "");
    if (word.indexOf('P') == -1 && generateCWword(word).length() > 0)
      return true;
    word = "";
  }
  return false;
}

// protocol 1.6: PUT cw/practice is on, and it only ever applies in the CW Keyer of a live session
boolean practiceMode() {
    return practiceWordGap != 0 && morseState == morseKeyer && protocolActive();
}

void endPractice() {
    practiceWordGap = practiceCharSpace = practiceWordSpace = 0;
    practiceHidePlayed = false;
}

// PUT cw/display/off: the program's copy practice would be pointless with the answer on the screen. What is keyed still shows.
boolean practicePlayedHidden() {
    return practiceHidePlayed && practiceMode();
}

// The word space of what is sounded: PUT cw/spacing during practice, the formula of updateTimings() for the same
// reason (a word space is never shorter than a character space + 4), and computed here rather than there, so it ends with
// practice and cannot outlive the CW Keyer in the global timings.
unsigned int soundedWordSpace() {
    if (practiceMode() && practiceWordSpace != 0)
      return _max(practiceWordSpace, practiceCharSpace + 4) * ditLength;
    if (keyerPlayback())                    // standard character space (or PUT cw/spacing's) + 4, InterWord Spc if longer
      return _max(MorsePreferences::pliste[posInterWordSpace].value,
                  ((practiceMode() && practiceCharSpace != 0) ? practiceCharSpace : 3) + 4) * ditLength;
    return interWordSpace;
}

// What a keyer mode plays - a recalled keyer memory, or a program's cw/play - goes on the air like the operator's own
// keying, so it uses the standard 3-dit character space, not Interchar Spc. That preference is for the training
// modes (Farnsworth), is not in these modes' preferences, and the keyer shows no effective speed: a value of 4 set
// for practice silently made memories at 20 WpM go out at 18 (found 2026-11-08). InterWord Spc stays - it is a
// keyer preference too. PUT cw/spacing during practice still overrides both (wordDoublerICS(), soundedWordSpace()).
boolean keyerPlayback() {
    return playCW && (morseState == morseKeyer || morseState == morseTrx || morseState == kipKeyer);
}

// protocol 1.6: settle what a client's cw/play is owed - one {"cw":{"event":"done"}}, "end" when it has finished
// sounding, "stopped" when cw/stop, a paddle or a memory recalled on the device cut it short. A cw/play that
// replaces one still running inherits the debt, so the client hears of the replacement only once.
void cwPlayDone(boolean stopped) {
  if (!playCWDoneOwed)
    return;
  playCWDoneOwed = false;
  if (protocolActive())
    MorseJSON::jsonCwDone(stopped);
}


//////////////////////// getWord()  //////// from file. will also do necessary cleanups!
// getWord() used to wrap at EOF by reopening the file.
// For multipart, it must wrap at the part's endOffset back to startOffset.

// File-scope (not a local static inside getWord()) so getCustomChars() can reset it before
// its own scan: getWord() is shared by three unrelated readers of player.txt (the running
// File Player, skipWords() fast-forwarding to a saved resume position on File Player entry,
// and getCustomChars() scanning the whole file for its Custom Chars set) via this one
// "did we just wrap past EOF" flag. If either of the first two happens to wrap exactly at the
// point they stop reading - e.g. entering File Player with a saved position that lands on the
// last word - the flag is left true, and the next getCustomChars() call sees it on its very
// first read and bails out immediately with an empty set, even though the file is fine.
static boolean wordReaderAtEof = false;

String getWord() {
    String result = "";
    result.reserve(250);
    byte c;

    if (wordReaderAtEof) {
        wordReaderAtEof = false;
        return result;
    }
 
    // Determine boundaries for current part
    uint32_t partStart = 0;
    uint32_t partEnd = 0;   // 0 = no limit (single file mode)
    
    if (MorsePreferences::filePartCount >= 2) {
        uint8_t p = MorsePreferences::filePartSelected;
        partStart = MorsePreferences::fileParts[p].startOffset;
        partEnd   = MorsePreferences::fileParts[p].endOffset;
    }
 
    while (file.available()) {
        // Check if we've reached the end of the current part
        if (partEnd > 0 && file.position() >= partEnd) {
            break;   // treat as EOF for this part
        }
        
        c = file.read();
        if (!isSpace(c))
            result += (char) c;
        else if (result.length() > 0) {
            ++MorsePreferences::fileWordPointer;
            result = cleanUpText(result);
            if (result.indexOf('C') != -1) {
                // Comment — skip rest of line
                result = "";
                while (file.available()) {
                    char c = file.read();
                    if (c == '\n') break;
                }
            }
            else return result;
        }
    }
    
    // A last word with no space or newline after it still has to be cleaned up (and a comment
    // dropped): returned raw, "\sk" at the very end of player.txt put a "\" into the Custom Chars
    // set (a character with no Morse code) and was played as \ s k instead of <sk>.
    if (result.length() > 0) {
        result = cleanUpText(result);
        if (result.indexOf('C') != -1)
            result = "";
    }

    // End of part (or end of file): wrap around
    wordReaderAtEof = true;
    
    if (MorsePreferences::filePartCount >= 2) {
        // Multipart: seek back to start of current part
        uint8_t p = MorsePreferences::filePartSelected;
        file.seek(MorsePreferences::fileParts[p].startOffset);
        MorsePreferences::fileParts[p].wordPointer = 0;
        MorsePreferences::fileWordPointer = 0;
    } else {
        // Single file: reopen from beginning (as before)
        file.close();
        file = SPIFFS.open("/player.txt");
        MorsePreferences::fileWordPointer = 0;
    }
    
    while (!file.available())
        ;
    return result;
}
 
//// get a string containing all different characters found in a file; used for training with custiomized character set

String getCustomChars() {
  String usedChars = "";
  usedChars.reserve(64);
  String w;
  char c;

  // This is an independent full-file scan through the same shared player.txt reader state
  // the running File Player and skipWords() use (see wordReaderAtEof in getWord()) - it must
  // borrow that state and put it back exactly as found, not just as far as its own scan needs.
  // fileWordPointer in particular gets persisted to NVS by writeWordPointer() on the way out
  // of the preferences menu, so leaving it at the 0 this scan starts from would silently and
  // permanently lose the File Player's saved reading position, not just for this session.
  uint32_t savedWordPointer = MorsePreferences::fileWordPointer;

  file.close(); file = SPIFFS.open("/player.txt");
  MorsePreferences::fileWordPointer = 0;
  wordReaderAtEof = false;   // don't let a wrap left over from the running File Player or
                             // skipWords() cut this scan short
  while (file.available()) {
      w = getWord();
      if (w == "")
        break;
      //w = cleanUpText(w); // now in getWord
      for (unsigned int i = 0; i<w.length(); ++i) {
        if ( usedChars.indexOf(c = w.charAt(i)) == -1 )
          usedChars += c;
      }
  }
  file.close(); file = SPIFFS.open("/player.txt");
  wordReaderAtEof = false;   // the scan above always runs to EOF, which leaves this true on
                             // exit (see getWord()) - reset it again so the next reader of
                             // player.txt (e.g. entering File Player right after) doesn't see
                             // it on its first call and lose its first word
  MorsePreferences::fileWordPointer = savedWordPointer;   // restore - see comment above
  //DEBUG("usedChars: " + usedChars);
  return usedChars;
}



String cleanUpText(String text) {
    static char buf[128];
    int out = 0;
 
    text.toLowerCase();
    text = utf8umlaut(text);    // uses our optimised version from Phase 2D
 
    const char* src = text.c_str();
    int len = text.length();
    // Get a C-string pointer to the Koch chars for fast lookup via strchr
    const char* kochChars = koch.morserinoKochChars; 
 
    for (int i = 0; i < len && out < (int)sizeof(buf) - 1; ++i) {
        char c = src[i];
        if (strchr(kochChars, c) != NULL || c == 'P' || c == 'T' || c == 'C' ||
            (strchr(CWchars + 51, c) != NULL && c != '\0')) {   // ä ö ü ( ) and the other national letters (CWchars[51..]; text is lower case, so no H)
            buf[out++] = c;
        }
    }
    buf[out] = '\0';
 
    return String(buf);    // one allocation for the return
}
 
// IMPROVEMENT: old code did result += c per character (up to ~100 reallocs
// for long file player text). New code: zero heap work in the loop, one
// allocation at return. Also replaced indexOf() with strchr() which is faster.
 

// Uppercase for the "Output Case" preference. Arduino's String::toUpperCase() is
// byte-wise ASCII, so the CW decoder's German umlauts - ä ö ü, two bytes each in
// UTF-8 - came through untouched while everything around them was uppercased.
// Their capitals share the same 0xC3 lead byte and sit 0x20 below the lower-case
// second byte (ä = C3 A4 -> Ä = C3 84), so one pass over the pairs fixes it.
// ß is deliberately left alone: its capital is "SS", which would change the
// string's length, and the decoder never produces it in the first place.
void toUpperCaseM32(String &s) {
    s.toUpperCase();
    for (unsigned int i = 0; i + 1 < s.length(); ++i) {
        if ((uint8_t) s.charAt(i) == 0xC3) {
            uint8_t c = (uint8_t) s.charAt(i + 1);
            if (c >= 0xA0 && c <= 0xBE && c != 0xB7)      // Latin-1 small letters: ä ö ü, and the
                s.setCharAt(i + 1, (char) (c - 0x20));    // Decoder Chars letters -> capitals (not ÷)
            ++i;                                          // skip the pair's second byte
        }
    }
}

String utf8umlaut(const String& s) {    // Replacement table: pattern → replacement.
    // Ordered so that longer patterns are checked first where ambiguity
    // could arise (e.g. "<bk>" before "<b").
    static const struct { const char* pat; uint8_t patLen; const char* rep; uint8_t repLen; } table[] = {
        // UTF-8 letters (0xC3 pairs) are not in this table: they go through foldLatin1() below - ä ö ü
        // and the other letters with a Morse code become their one-byte code (until 2026-10 ä ö ü were
        // sent as ae oe ue), accented letters without one their plain letter, ß "ss".
        // Angle-bracket prosigns (longer sequences first)
        { "<err>", 5, "R", 1 },         // not in original but harmless safety
        { "<ar>",  4, "+", 1 },
        { "<bk>",  4, "B", 1 },
        { "<bt>",  4, "=", 1 },
        { "<as>",  4, "S", 1 },
        { "<ka>",  4, "A", 1 },
        { "<kn>",  4, "N", 1 },
        { "<sk>",  4, "K", 1 },
        { "<ve>",  4, "E", 1 },
        { "<c>",   3, "C", 1 },
        { "<p>",   3, "P", 1 },
        { "<t>",   3, "T", 1 },
        // Backslash prosigns
        { "\\ar",  3, "+", 1 },
        { "\\bk",  3, "B", 1 },
        { "\\bt",  3, "=", 1 },
        { "\\as",  3, "S", 1 },
        { "\\ka",  3, "A", 1 },
        { "\\kn",  3, "N", 1 },
        { "\\sk",  3, "K", 1 },
        { "\\ve",  3, "E", 1 },
        { "\\c",   2, "C", 1 },
        { "\\p",   2, "P", 1 },
        { "\\t",   2, "T", 1 },
    };
    static const int tableSize = sizeof(table) / sizeof(table[0]);
 
    static char buf[512];       // player text can be up to ~250 chars
    int out = 0;
    const int bufMax = sizeof(buf) - 1;
    // [ka] is the same as <ka> (manual, File Player). Normalised BEFORE matching: until 2026-10 the
    // brackets were swapped only in the output, so the table below never saw "<ka>" - [ka] [p] [t]
    // came out as the plain letters "ka", "p", "t" (cleanUpText() drops the stray < >).
    String n = s;
    n.replace('[', '<');
    n.replace(']', '>');
    const char* src = n.c_str();
    int len = n.length();
 
    for (int i = 0; i < len && out < bufMax; ) {
 
        // Try each pattern at current position
        bool matched = false;
        for (int t = 0; t < tableSize; ++t) {
            if (i + table[t].patLen <= len &&
                memcmp(&src[i], table[t].pat, table[t].patLen) == 0) {
                // Copy replacement if it fits
                if (out + table[t].repLen <= bufMax) {
                    memcpy(&buf[out], table[t].rep, table[t].repLen);
                    out += table[t].repLen;
                }
                i += table[t].patLen;
                matched = true;
                break;
            }
        }
        if (!matched && (uint8_t) src[i] == 0xC3 && i + 1 < len) {   // UTF-8 letter -> code / plain letter
            for (const char* f = foldLatin1((uint8_t) src[i + 1]); *f && out < bufMax; ++f)
                buf[out++] = *f;
            i += 2;
            matched = true;
        }
        if (!matched) {
            buf[out++] = src[i++];
        }
    }
    buf[out] = '\0';
 
    return String(buf);    // one allocation for the return
}
 
// IMPROVEMENT: old code did 21 passes through the string, each with a
// potential heap reallocation. New code: one pass, one allocation at return.
 
void skipWords(uint32_t count) {             /// just skip count words in open file fn
  while (count > 0) {
    getWord();
    --count;
  }
}


/*
  SerialEvent occurs whenever a new data comes in the hardware serial RX. This
  routine is run between each time loop() runs, so using delay inside loop can
  delay response. Multiple bytes of data may be available.
*/

// Longest USB input line accepted (protocol audit C15). Nothing legitimate comes near it - the longest
// command the tools send is a 180-byte file/data chunk (240 base64 characters), and file/append lines are
// a text file's lines - but without a cap a runaway line would grow inputString until the heap gives out.
// BLE Serial has its own, tighter cap (400, "BLE LINE TOO LONG") in bleSerialEvent().
static const uint16_t USB_LINE_MAX = 1024;
// When something last arrived on USB that cannot be M32 protocol text: a byte that is NUL, a control
// character other than line ends and tab, or 8-bit - or, on a UART (classic), a framing/break/parity
// error: a WinKeyer logger at 1200 baud talking to a classic still at 115200 arrives as framing errors,
// which the driver drops, so no byte ever shows up (bench, 2026-10-17). The classic's main menu uses it
// to tell a logger's DTR/RTS holding FN (GPIO0) from a finger.
volatile unsigned long lastForeignUsbRxMs = 0;

// Arm the UART receive-error hook. Called after every Serial.begin() on a UART build (setup(), and
// WinKeyer mode's baud changes). A no-op on the Pocket's native USB, which has no line coding to violate.
void armForeignUsbRxDetect() {
#if !ARDUINO_USB_CDC_ON_BOOT      // a native-USB serial has no UART line coding
  Serial.onReceiveError([](hardwareSerial_error_t e) {
    if (e == UART_FRAME_ERROR || e == UART_BREAK_ERROR || e == UART_PARITY_ERROR)
      lastForeignUsbRxMs = millis();
  });
#endif
}
static bool usbDiscardLine = false;          // swallowing the tail of an over-long line, up to its \n

static void serialLines();

void serialEvent() {
#ifdef CONFIG_WINKEYER
      if (MorseWinKeyer::ownsSerial()) {       // the WinKeyer mode owns USB: binary WinKeyer bytes, no lines
        if (!MorseWinKeyer::takeTickServiced())   // loop() already had tick() poll it in this pass;
          MorseWinKeyer::serviceInput();          // busy-wait sites (preferences, pickers) have not
      } else
#endif
      serialLines();
#ifdef CONFIG_BLE_SERIAL
      bleSerialEvent();               // BLE is serviced everywhere USB is: serialEvent() is polled in
                                      // loop(), the menu wait-loop and every busy-wait site
#endif
}

// USB: assemble M32 protocol lines and dispatch them.
static void serialLines() {
      while (Serial.available()) {
        // get the new byte:
        char inChar = (char)Serial.read();
        if ((uint8_t) inChar >= 0x80 || ((uint8_t) inChar < 0x20 && inChar != '\n' && inChar != '\r' && inChar != '\t'))
          lastForeignUsbRxMs = millis();
#ifdef WK_NATIVE_USB
        // D1a (Pocket): at the top menu a WinKeyer host may knock - nulls, Echo Test, Host Open.
        // Those bytes never reach the line buffer; after Host Open the rest stays in the RX
        // buffer for the WinKeyer mode, which the menu enters next (takeAutoOpen()).
        if (MorseWinKeyer::topMenuArmed && MorseWinKeyer::topMenuByte((uint8_t) inChar)) {
          if (MorseWinKeyer::isOpen()) {
            inputString = "";
            return;
          }
          continue;
        }
#endif
        if (usbDiscardLine) {                  // tail of a runaway line: execute nothing of it
          if (inChar == '\n')
            usbDiscardLine = false;
          continue;
        }
        // add it to the inputString:
        inputString += inChar;
        if (inputString.length() > USB_LINE_MAX) {
          inputString = "";
          usbDiscardLine = true;
          if (m32protocol) {                   // a USB port that never handshook stays byte-silent
            M32TargetScope usbOnly(M32Target::UsbOnly);
            MorseJSON::jsonError("LINE TOO LONG");
            m32out.flushReply();
          }
          continue;
        }
        // if the incoming character is a newline, set a flag so the main loop can
        // do something about it:
        if (inChar == '\n') {
          stringComplete = true;
          break;
        }
      }
      if (stringComplete) {
              inputString.trim();

              if (m32protocol)
                serialDecode(inputString);
              else {
                inputString.toLowerCase();
                if (inputString  == "put device/protocol/on")  {  /// client wants to switch m32 Protocol on
                  m32protocol = true;
                  endPractice();
                  M32TargetScope usbOnly(M32Target::UsbOnly);     // handshake reply: a live BLE session must not see it
                  MorseJSON::jsonDevice(brd,vsn);
                }
              }
          // A client is waiting on the reply we just composed, so push it out
          // rather than leaving it for the next command to shake loose — see
          // M32Tee::flushReply(). Cheap when there is nothing pending, which is
          // the case for any line that produced no output.
          m32out.flushReply();
          // clear the string:
          inputString = "";
          stringComplete = false;
      }
}

#ifdef CONFIG_BLE_SERIAL

/////////////////////
// BLE Serial access control — devdocs/ble-serial/ACCESS_CONTROL.md.
//
// A BLE client can reach us from anywhere in range, so admitting one is gated
// on PRESENCE: the operator confirms on the device itself. Over BLE, range and
// physical presence are the same thing, so this costs the legitimate operator
// one button press and costs a remote attacker everything — with no secret to
// store, no NVS entry, and no recovery path.
//
// Consent is asked ONLY at the top menu (decision D2). The prompt blocks, which
// would freeze CW generation mid-mode, and in a running mode the black-knob
// click already means start/stop — a modal borrowing it would put approval one
// careless click away. Requests seen from any other polling site are refused
// outright, which also means a device in use cannot be taken over at all.
//
// USB is deliberately exempt: a cable is itself proof of presence, and this
// whole path lives in the BLE-only branch of bleSerialEvent().
/////////////////////

static const uint32_t BLE_CONSENT_TIMEOUT_MS = 20000;  // unanswered = refused (fail closed)
static const uint32_t BLE_CONSENT_GRACE_MS   = 60000;  // see the grace note below

static boolean  bleAtTopMenu      = false;   // true only during the top menu's own serialEvent() poll
static boolean  bleConsentPending = false;   // a request is waiting for the prompt to be raised
static boolean  bleConsentAsking  = false;   // the prompt is on screen right now
static boolean  bleConsentGranted = false;   // ever granted (guards the grace window at boot)
static uint32_t bleConsentAt      = 0;       // millis() of the last grant

// Ask the operator. Blocking, and safe to block only because the caller is the
// top-menu wait loop. Modelled on MorsePreferences::resetGameScores(), the one
// existing yes/no confirmation in this firmware — same layout, same mapping
// (FN = yes, encoder click = no), so the gesture is already learned.
static void bleConsentPrompt() {
  bleConsentPending = false;
  bleConsentAsking  = true;

  MorseOutput::clearScrollLines();
  MorseOutput::printOnScroll(0, BOLD,    0, "Allow connect?");
  MorseOutput::printOnScroll(1, REGULAR, 0, "FN = yes");
  MorseOutput::printOnScroll(2, REGULAR, 0, "click = no");
  MorseOutput::refreshDisplay();
  // NOT the protocol text stream that CLAUDE.md §8 case 2 prescribes: the
  // protocol session is precisely what is being authorized and does not exist
  // yet. A pre-rendered clip is the only way this reaches a blind operator, and
  // it names the button because they cannot read lines 2 and 3.
  MorseVoice::announce("Allow Bluetooth connection? F N for yes, click for no.");

  Buttons::modeButton.clicks = 0;
  Buttons::volButton.clicks  = 0;
  boolean allowed = false;
  uint32_t started = millis();

  while (millis() - started < BLE_CONSENT_TIMEOUT_MS) {
    Buttons::modeButton.Update();
    if (Buttons::modeButton.clicks != 0) break;                       // encoder click = refuse
    Buttons::volButton.Update();
    if (Buttons::volButton.clicks != 0) { allowed = true; break; }    // FN = allow
    // NOT abandoned when the link drops. A client that does not understand the
    // CONFIRM ON DEVICE pre-reply treats it as a failed handshake and
    // disconnects within a second — tearing the prompt off the screen before
    // the operator can even read it. The operator is standing here being asked,
    // so the question stays up and their answer still counts: granting opens
    // the grace window, and the client's next attempt is admitted without
    // asking again. That is decision D3 doing its job.
    serialEvent();                    // USB must keep working through the wait; a BLE line
                                      // still cannot execute (bleProtocol is false) and a
                                      // repeat handshake is swallowed by bleConsentAsking
    checkShutDown(false);
    delay(20);
  }
  Buttons::modeButton.clicks = 0;
  Buttons::volButton.clicks  = 0;
  bleConsentAsking = false;

  M32TargetScope bleOnly(M32Target::BleOnly);   // concerns this client alone
  if (allowed) {
    bleConsentGranted = true;
    bleConsentAt      = millis();
    if (MorseBleSerial::linkUp()) {             // still here: hand the session over now
      bleProtocol = true;
      MorseJSON::jsonDevice(brd, vsn);          // the normal handshake reply, just later
    }
    // Otherwise the client gave up before the operator answered, and there is
    // nothing to reply to. Do NOT set bleProtocol here: onDisconnect cleared it
    // with the link, and re-raising it for a session that no longer exists
    // would hand the next central to connect a handshaken session it never
    // asked for. The grace window admits the returning client instead.
    MorseVoice::announce("Connection allowed.");
  }
  else {
    if (MorseBleSerial::linkUp())
      MorseJSON::jsonError("CONNECTION DECLINED");
    MorseVoice::announce("Connection refused.");
  }
}

// Called from THE top-menu wait loop in place of serialEvent(). Returns true
// when the prompt took over the screen, so the caller repaints the menu.
boolean bleTopMenuService() {
  bleAtTopMenu = true;
  serialEvent();
  bleAtTopMenu = false;
  if (!bleConsentPending)
    return false;
  bleConsentPrompt();
  return true;
}

/////////////////////
// the BLE twin of serialEvent() above: assemble bytes from the BLE RX ring
// into lines and dispatch them through the same protocol engine. Deliberate
// mirror of serialEvent()'s line assembly — keep the two in sync.
// EXACTLY ONE completed line per poll (like serialEvent's break at \n), so
// loop() consumes dispatch flags (goToMenu/executeMenu/executeNow) between
// lines and batched BLE writes behave identically to batched USB input.
/////////////////////

void bleSerialEvent() {
  uint8_t b;
  MorseBleSerial::pump();                                   // session resets, advertising restart, flow-gated TX drain
  if (MorseBleSerial::takeLineReset()) {                    // new central: our partial line belongs to the old session
    bleInputString = "";
    bleDiscardLine = false;
  }
  while (MorseBleSerial::readByte(b)) {                     // returns false immediately after stop()
    if (bleDiscardLine) {                                   // tail of a runaway line: swallow up to \n, execute nothing
      if (b == '\n')
        bleDiscardLine = false;
      continue;
    }
    bleInputString += (char) b;
    if (bleInputString.length() > 400) {                    // no legitimate command is this long; USB accepts such
      bleInputString = "";                                  // lines, so at least say why BLE did not
      bleDiscardLine = true;
      M32TargetScope bleOnly(M32Target::BleOnly);           // this client's problem — never inject it into USB
      MorseJSON::jsonError("BLE LINE TOO LONG");
      continue;
    }
    if (b != '\n')
      continue;
    bleInputString.trim();
    if (!bleProtocol) {                                     // pre-handshake: only the protocol/on probe is recognized
      if (bleInputString.equalsIgnoreCase("put device/protocol/on")) {
        M32TargetScope bleOnly(M32Target::BleOnly);         // every answer here concerns this client alone
        if (bleConsentAsking) {
          // The operator is being asked right now. A client that gave up and
          // retried must not stack a second prompt or restart the clock —
          // checked FIRST, because this poll can come from inside the prompt.
        }
        else if (bleConsentGranted && (millis() - bleConsentAt < BLE_CONSENT_GRACE_MS)) {
          // Consent was just given. A client that dropped and came straight
          // back — an app that backgrounded, or an older one that gave up
          // waiting and was tapped again — is not made to ask twice for the
          // same session (decision D3).
          bleProtocol = true;
          MorseJSON::jsonDevice(brd, vsn);
        }
        else if (!bleAtTopMenu) {
          MorseJSON::jsonError("DEVICE BUSY");              // D2: no prompt while a mode runs
        }
        else {
          bleConsentPending = true;                         // the top-menu loop raises the prompt
          MorseJSON::jsonCreate("message", "CONFIRM ON DEVICE", "");
        }
      }
    }
    else if (bleInputString.equalsIgnoreCase("put device/protocol/off")) {
      // intercepted per transport (whole-line compare, fully case-insensitive):
      // ends only the BLE session — the USB handler in m32Put stays USB-only
      M32TargetScope bleOnly(M32Target::BleOnly);
      MorseJSON::jsonCreate("end m32protocol", "Goodbye!", "");
      bleProtocol = false;
    }
    else if (bleInputString.equalsIgnoreCase("put device/protocol/on")) {
      // already-on re-ack, mirroring m32Put's behavior for USB — intercepted
      // here so BOTH protocol on and off stay per-transport (m32Put's device/
      // protocol branch is USB-only and answers with a UsbOnly target)
      M32TargetScope bleOnly(M32Target::BleOnly);
      MorseJSON::jsonDevice(brd, vsn);
    }
    else if (bleInputString.length() >= 20 &&
             bleInputString.substring(0, 20).equalsIgnoreCase("put device/protocol/")) {
      // bogus protocol value: answer HERE, per transport — falling through to
      // serialDecode would route m32Put's UsbOnly-targeted error to USB
      M32TargetScope bleOnly(M32Target::BleOnly);
      MorseJSON::jsonError("INVALID Value " + bleInputString.substring(20));
    }
    else
      serialDecode(bleInputString);                         // one shared protocol engine, no duplication
    bleInputString = "";
    return;                                                 // one completed line per poll — see header comment
  }
  // Only reached with the RX ring drained. RX overflow: the ring poisons
  // itself on a dropped write (no new bytes admitted until drained), so
  // everything consumed above was intact pre-drop data — dispatched normally.
  // At ring-empty the assembling line's tail is known lost: discard the dead
  // prefix and report once.
  if (MorseBleSerial::takeRxOverflow()) {
    bleInputString = "";
    bleDiscardLine = false;
    M32TargetScope bleOnly(M32Target::BleOnly);             // this client's problem — never inject it into USB
    MorseJSON::jsonError("BLE RX OVERFLOW");
  }
}
#endif // CONFIG_BLE_SERIAL


/////////////////////
// decode and execute commands coming in from serial port
/////////////////////

void serialDecode(String input) {
  String command;
  String firstArg, secondArg, thirdArg;

command.reserve(12);
firstArg.reserve(20);
secondArg.reserve(20);
thirdArg.reserve(20);

  if (!protocolActive())                    // any handshaken transport may dispatch; delivery is per-transport in m32out
    return;
  input.trim();
  int blank = input.indexOf(" ");
  /// parse the input string into command (ended by blank) and arguments (separated by slash)
  if (blank != -1) {                                        // at least 1 arg
    command = input.substring(0,blank);
    command.toLowerCase();
    String argument = input.substring(blank+1);
    int slash = argument.indexOf("/");
    if (slash != -1) {                                      // at least 2 args
      firstArg = argument.substring(0,slash);
      firstArg.toLowerCase();
      secondArg = argument.substring(slash+1);

      slash = secondArg.indexOf("/");
          if (slash != -1) {                                    // 3 args
            thirdArg = secondArg.substring(slash+1);
            secondArg = secondArg.substring(0,slash);
            secondArg.toLowerCase();
          }
          else {
            secondArg.toLowerCase();
            thirdArg = "";
          }

      }   /// end of 2 args
      else {
        firstArg = argument;
        firstArg.toLowerCase();
        secondArg = "";
      }
  /// end of 1 arg
  //DEBUG("command: " + command + " arg1: " + firstArg + " arg2: " + secondArg + " arg3: " + thirdArg);
  }                                                         // no args
  else {     /// we have no arguments!
    MorseJSON::jsonError("MISSING ARGUMENT");
    return;
  }
  ////////////// evaluate commands, call appropriate subroutine

  if (command == "get")
    m32Get(firstArg, secondArg, thirdArg);
  else if (command == "put")
    m32Put(firstArg, secondArg, thirdArg);
  else
    MorseJSON::jsonError("COMMAND NOT RECOGNIZED");
}


void m32Get(String type, String token, String value) {                    /// GET command
    // the external party wants some data from us
    //check if we have at least 1 agument
    if (type == "") {
        MorseJSON::jsonError("ARGUMENT(S) MISSING");
        return;
    }
    if (type == "control") {
        if (token == "speed")
          MorseJSON::jsonControl("speed", MorsePreferences::wpm, MorsePreferences::wpmMin, MorsePreferences::wpmMax, true);
        else if (token == "volume")
          MorseJSON::jsonControl("volume", MorsePreferences::sidetoneVolume, MorsePreferences::volumeMin, MorsePreferences::volumeMax, true);
        else /// invalid argument {
          MorseJSON::jsonError("INVALID ARGUMENT");
    }
    else if (type == "controls")
        MorseJSON::jsonControls();
    else if (type == "device")
        MorseJSON::jsonDevice(brd,vsn);
    else if (type == "menu")
        //jsonCreate("menu", MorseMenu::cmdPath, state);
        MorseJSON::jsonMenu(MorseMenu::getMenuPath(MorsePreferences::newMenuPtr), (int)MorsePreferences::newMenuPtr,
              (m32state == menu_loop ? false : true), MorseMenu::isRemotelyExecutable(MorsePreferences::newMenuPtr));
    else if (type == "menus")
        MorseJSON::jsonMenuList();
    else if (type == "config")
        MorseJSON::jsonParameter(token);
    else if (type == "configs") {
        // GET configs            -> names + values only (unchanged)
        // GET configs/details    -> first page of the full descriptions (1.4)
        // GET configs/details/<n>-> the page starting at parameter index <n>
        if (token == "")
            MorseJSON::jsonParameterList();
        else if (token == "details") {
            boolean numeric = true;                  // an explicit non-numeric start is a client bug, not page 0
            for (unsigned int k = 0; k < value.length(); ++k)
                if (!isDigit(value.charAt(k))) { numeric = false; break; }
            if (numeric)
                MorseJSON::jsonParameterDetails((uint8_t)value.toInt());   // "" -> 0, the first page
            else
                MorseJSON::jsonError("INVALID PARAMETER");
        }
        else
            MorseJSON::jsonError("INVALID ARGUMENT");
    }
    else if (type == "capabilities")
        MorseJSON::jsonCapabilities();
    else if (type == "resets")                  // protocol 1.5: why the last boots happened
        MorseJSON::jsonResets();
#ifdef CONFIG_M32KIP
    else if (type == "kip")                     // protocol 1.5: pskSet + port, never the key
        MorseJSON::jsonKip();
#endif
#ifdef CONFIG_CW_GAME
    else if (type == "game") {
        if (token == "scores")
            MorseJSON::jsonGameScores();
        else
            MorseJSON::jsonError("INVALID ARGUMENT");
    }
#endif
    else if (type == "snapshots")
        MorseJSON::jsonSnapshots();
    else if (type == "snapshot") {
        // GET snapshot/<n> — read snapshot contents without recall (v1.3)
        int n = token.toInt() - 1;  // convert 1-based to 0-based
        if (n >= 0 && n <= 7 && (MorsePreferences::snapShots & (1 << n)))
            MorseJSON::jsonGetSnapshot(n);
        else
            MorseJSON::jsonError("NO SUCH SNAPSHOT");
    }
    else if (type == "player") {
        MorseJSON::jsonGetPlayer();
    }
    else if (type == "customchars") {
        MorseJSON::jsonGetCustomChars();
    }
    else if (type == "practicechars") {
        MorseJSON::jsonGetPracticeChars();
    }
    else if (type == "hardware") {
        MorseJSON::jsonGetHardware();
    }
    else if (type == "battery") {
        MorseJSON::jsonGetBattery();
    }
    else if (type == "file") {
            if (token == "size")
                MorseJSON::jsonFileStats();
            else if (token == "text")
                MorseJSON::jsonFileText();
            else if (token == "first line" || token == "")
                MorseJSON::jsonFileFirstLine();
            else if (token == "list")
                MorseJSON::jsonFileList();                               /// end file manager
            else if (token == "parts") {
          // List all file parts
          if (MorsePreferences::filePartCount < 2) {
              MorseJSON::jsonCreate("fileparts", "Single file (not multipart)", "");
          } else {
              StaticJsonDocument<512> doc;
              JsonObject obj = doc.createNestedObject("fileparts");
              obj["count"] = MorsePreferences::filePartCount;
              obj["selected"] = MorsePreferences::filePartSelected + 1;
              JsonArray arr = obj.createNestedArray("parts");
              for (int i = 0; i < MorsePreferences::filePartCount; i++) {
                  arr.add(MorsePreferences::fileParts[i].name);
              }
              MorseJSON::jsonSend(doc);
          }
      }    }
    else if (type == "wifi") {
      MorseJSON::jsonGetWifi();
    }
    else if (type == "kochlesson") {
      MorseJSON::jsonGetKoch();
    }
#ifdef CONFIG_PRACTICE_STATS
    else if (type == "stats") {
      if (token == "log" || token == "")
        MorseJSON::jsonStatsLog();
      else
        MorseJSON::jsonError("INVALID ARGUMENT");
    }
#endif
    else if (type == "cw") {
      if (token == "memories") {
        MorseJSON::jsonGetCwStores();
      }
      else if (token == "memory") {
        MorseJSON::jsonGetCwStore(value);
      }
      else
        MorseJSON::jsonError("GET CW " + token + ": INVALID ARGUMENT");
    }
    else
    /// no recognizable type for the get command
        MorseJSON::jsonError("GET " + type + ": UNKNOWN COMMAND");
}


void m32Put(String type, String token, String value) {                    /// PUT command
    // the external party wants us to receive some data
    // check if we have three args
    uint8_t number;
    if (token == "" || type == "") {
          MorseJSON::jsonError("NOT ENOUGH ARGUMENTS");
          return;
    }
    /////////////////// CONTROL /////////////////////
    if (type == "control") {
         if (token == "speed") {
            int i = value.toInt() - MorsePreferences::wpm;  // changeSpeed() expects an increment/decrement value
            changeSpeed(i);
         } else if (token == "volume") {
            int i = value.toInt() - MorsePreferences::sidetoneVolume;  // changeVolume() expects an increment/decrement value
            changeVolume(i);
         } else     /// invalid argument for type == control
            MorseJSON::jsonError("INVALID NAME " + token);
    }
    ////////////////// DEVICE ///////////////////////
    else if (type == "device") {
      if (token == "protocol") {
        // reachable from USB only: bleSerialEvent intercepts both protocol
        // on and off before serialDecode. Session control is single-transport:
        // a handshaken BLE client must not see this session end (or re-ack).
        M32TargetScope usbOnly(M32Target::UsbOnly);
        if (value.equalsIgnoreCase("off")) {            // value arg is not lowercased by serialDecode
            MorseJSON::jsonCreate("end m32protocol", "Goodbye!", "");
            m32protocol = false;
            endPractice();
        }
        else if (value.equalsIgnoreCase("on")) {
            endPractice();                              // a new client must not inherit an abandoned session's practice mode
            MorseJSON::jsonDevice(brd,vsn);             // even when we are on, we send the device info, so that the client is getting some positive feedback
        }
        else
            MorseJSON::jsonError("INVALID Value " + value);
      }
      else if (token == "reset" && value == "defaults") {
        // resetDefaults() only restores the compile-time defaults when it runs
        // *before* readPreferences() has overwritten pliste[] with the stored
        // values — i.e. early in setup(). At full runtime pliste[] already holds
        // the current values, so a direct call would merely re-persist them. So
        // we set a boot-surviving NVS flag and reboot; setup() performs the real
        // reset before readPreferences() (see the "factoryReset" check there).
        Preferences resetPref;
        resetPref.begin("morserino", false);
        resetPref.putUChar("factoryReset", 1);
        resetPref.end();
        MorseJSON::jsonOK();
        Serial.flush();          // ensure the OK reaches the host before we reboot
#ifdef CONFIG_BLE_SERIAL
        MorseBleSerial::txFlush(500);  // same courtesy for a BLE client; the link drops with the reboot
#endif
        delay(100);
        ESP.restart();
      }
      else MorseJSON::jsonError("INVALID NAME " + token);
    }
    ////////////////// M32KIP (Remote Keying) //////////
    // Write-only, like the WiFi password: the pre-shared key is never returned by any GET, so it cannot be
    // read back off a device or captured in a backup. serialDecode() lowercases the type and the token but
    // hands the rest of the line over untouched, so a pass phrase keeps its case and may contain spaces and
    // slashes. Ratified in D3; the web form on the WiFi configuration page is the other way in.
    else if (type == "kip") {
      if (token == "psk") {
        if (value.length() < 12)
          MorseJSON::jsonError("PSK TOO SHORT - 12 CHARACTERS MINIMUM");
        else {
          MorsePreferences::writeKipPsk(value);
          MorseJSON::jsonOK();
        }
      }
      else if (token == "port") {
        // Protocol-only override (D3): nothing on the device shows it, and both ends must agree. 0 restores 7374.
        bool digits = value.length() > 0 && value.length() <= 5;
        for (unsigned i = 0; digits && i < value.length(); i++)
          if (!isDigit(value[i])) digits = false;
        long p = digits ? value.toInt() : -1;
        if (p < 0 || p > 65535 || (p != 0 && p < 1024))
          MorseJSON::jsonError("INVALID PORT - 1024 TO 65535, OR 0 FOR 7374");
        else {
          MorsePreferences::writeKipPort((uint16_t)p);
          MorseJSON::jsonOK();
        }
      }
      else MorseJSON::jsonError("INVALID NAME " + token);
    }
    ////////////////// PLAYER (v1.3) /////////////////
    else if (type == "player") {
      if (token == "call") {
        value = value.substring(0, 8);  // max 8 chars (FTP_MAX_IDENT_LEN)
        value.toUpperCase();
        Preferences playerPref;
        playerPref.begin("morserino", false);
        playerPref.putString("playerCall", value);
        playerPref.end();
        MorseJSON::jsonOK();
      }
      else if (token == "name") {
        value = value.substring(0, 8);  // max 8 chars
        value.toUpperCase();
        Preferences playerPref;
        playerPref.begin("morserino", false);
        playerPref.putString("playerName", value);
        playerPref.end();
        MorseJSON::jsonOK();
      }
      else
        MorseJSON::jsonError("INVALID PROPERTY player " + token);
    }
    ////////////////// CUSTOMCHARS (v1.3) ////////////
    else if (type == "customchars") {
      if (token == "set") {
        // PUT customchars/set/<character string>   — value is case-sensitive
        if (value.length() == 0) {
          MorsePreferences::useCustomChars = false;
          MorsePreferences::customCharSet = "";
        } else {
          MorsePreferences::useCustomChars = true;
          MorsePreferences::customCharSet = utf8ToCodes(value);   // é etc. arrive as UTF-8
        }
        koch.setup();                                  // clamps kochFilter/bounds before we persist them
        MorsePreferences::writePreferences("morserino");
        MorseJSON::jsonOK();
      }
      else if (token == "clear") {
        MorsePreferences::useCustomChars = false;
        MorsePreferences::customCharSet = "";
        koch.setup();
        MorsePreferences::writePreferences("morserino");
        MorseJSON::jsonOK();
      }
      else
        MorseJSON::jsonError("INVALID ACTION customchars " + token);
    }
    ////////////////// PRACTICECHARS //////////////////
    else if (type == "practicechars") {
      if (token == "set") {
        // PUT practicechars/set/<character string>   — value is case-sensitive;
        // MorsePreferences::setPracticeChars() caps length + persists to its own
        // NVS key (unrelated to customchars above - see CLAUDE.md).
        MorsePreferences::setPracticeChars(utf8ToCodes(value));   // é etc. arrive as UTF-8
        MorseJSON::jsonOK();
      }
      else if (token == "clear") {
        MorsePreferences::setPracticeChars("");
        MorseJSON::jsonOK();
      }
      else
        MorseJSON::jsonError("INVALID ACTION practicechars " + token);
    }
    ////////////////// CONFIG //////////////////////////
    else if (type == "config") {
      if (setParameter(token, value))   // true: error setting the paramter!
        MorseJSON::jsonError("ERROR setting parameter " + token);
      else
        MorseJSON::jsonOK();
    }
#ifdef CONFIG_CW_GAME
    ////////////////// GAME SCORES /////////////////////
    // PUT game/scores/clear — the protocol twin of Reset Scores in the
    // preferences menu, and the same wipe (MorsePreferences::clearGameScores),
    // so the two can never disagree about which keys go. There is deliberately
    // no way to WRITE a score back: nothing over the wire should be able to
    // forge a high score.
    else if (type == "game") {
      if (token == "scores" && value.equalsIgnoreCase("clear")) {
        // Not while a game is running: the games hold their table in RAM and
        // save it on the next qualifying result, so a wipe now would simply be
        // written back a moment later and look as if it had not worked.
        if (morseState == morseGame)
          MorseJSON::jsonError("GAME IN PROGRESS");
        else {
          MorsePreferences::clearGameScores();
          MorseJSON::jsonOK();
        }
      }
      else
        MorseJSON::jsonError("INVALID ACTION game/" + token);
    }
#endif
    ////////////////// SNAPSHOT ///////////////////////
    else if (type == "snapshot") {
      if (token == "store") {
        int i = value.toInt() -1;
        if (i >= 0 && i <= 7 )  {
            if (MorsePreferences::doWriteSnapshot(i, MorsePreferences::menuPtr))  /// has to be a value 0 .. 7, therefore i-1
                MorseJSON::jsonOK();
            else
                MorseJSON::jsonError("SNAPSHOT STORE FAILED - NVS FULL?");
        }
        else {
            MorseJSON::jsonError("INVALID SNAPSHOT NUMBER");
            // return;
        }
      }
      else if (token == "clear" || token == "recall") {
         int i = value.toInt() - 1;                                                   // i must be == 0..7 (input was 1..8)
         if (i >= 0 && i <= 7 && MorsePreferences::memCounter > 0) {                  /// and memCounter must be > 0
            for (uint8_t y = 0; y < MorsePreferences::memCounter; ++y) {              // we look if snapshot number i does exist within existing snapshot
              if (MorsePreferences::memories[y] == i)  {                              // we found the correct snapshot
                if (token == "clear")                                                 // so we either clear
                    MorsePreferences::doClearMemory(y);
                else {
                    MorsePreferences::doReadSnapshot(y);                              // or recall the snapshot, and
                    MorsePreferences::newMenuPtr = MorsePreferences::menuPtr;
                }
                MorseJSON::jsonOK();
                // Persist and APPLY the recall, as the menu's recall does
                // (setupPreferences). doReadSnapshot() only fills pliste[]:
                // without this a recalled Theme stayed invisible (setTheme(),
                // and with it the repaint request, lives in writePreferences),
                // Font Size kept the old geometry, and the whole recall was
                // lost at the next reboot. After the OK, so the NVS writes do
                // not delay the reply; writePreferences() emits no JSON.
                if (token == "recall")
                    MorsePreferences::writePreferences("morserino");
#ifdef CONFIG_BLE_SERIAL
                // writePreferences() above only stops BLE Serial when the stored
                // selector value CHANGED; this belt-and-braces stop (selector
                // away from BLT Serial Prot.) predates it — otherwise BLE Serial keeps
                // running while the selector reads 0-4, and the next keyer entry
                // starts the HID keyboard on top of the live NUS stack. The OK
                // above still reaches a BLE client: stopWithNotice flushes first.
                // (Selector recalled TO value 5: the top-menu backstop starts us.)
                if (token == "recall" &&
                    MorsePreferences::pliste[posBluetoothOut].value != BLT_USE_SERIAL_PROT)
                    MorseBleSerial::stopWithNotice("BLE serial off", 300);
#endif
                return;                                                               // we are done here, and return
              }                                                                       // otherwise:
            }                                                                         /// not found
            MorseJSON::jsonError("NO SUCH SNAPSHOT");
         } else
            MorseJSON::jsonError("NO SUCH SNAPSHOT");
      }
      else
        MorseJSON::jsonError("INVALID ACTION snapshot " + token);
    } // end type == ""snapshot
    //////////////////// FILE //////////////////////
    else if (type == "file") {
      if (token == "new") {
        // Create/overwrite player.txt with text (existing command)
        File f = SPIFFS.open("/player.txt", "w");
        f.println(value);
        f.close();
        MorsePreferences::fileWordPointer = 0;
        MorsePreferences::writeWordPointer();
        // DON'T scan here — wait for explicit scan or file/end
        MorseJSON::jsonOK();
      }
      else if (token == "append") {
        File f = SPIFFS.open("/player.txt", "a");
        f.println(value);
        f.close();
        // DON'T scan here — called many times during upload
        MorseJSON::jsonOK();
      }
      else if (token == "begin") {
        // Begin chunked upload — value is the filename
        if (uploadActive) {
          uploadFile.close();   // close any previous incomplete upload
        }
        String filename = value;
        if (!filename.startsWith("/"))
            filename = "/" + filename;
        uploadFile = SPIFFS.open(filename, "w");
        if (!uploadFile) {
          MorseJSON::jsonError("Cannot open file: " + filename);
          uploadActive = false;
        } else {
          uploadActive = true;
          uploadBytesWritten = 0;
          MorseJSON::jsonOK();
        }
      }
      else if (token == "data") {
        // Receive a base64-encoded chunk and write decoded bytes to file
        if (!uploadActive) {
          MorseJSON::jsonError("No upload in progress");
        } else {
          // Decode base64
          size_t inputLen = value.length();
          size_t outputLen = 0;
          // First call to get required output size
          mbedtls_base64_decode(NULL, 0, &outputLen, 
                                (const unsigned char*)value.c_str(), inputLen);
          // Allocate buffer on stack (max ~172 bytes for 230 chars of base64)
          unsigned char decoded[256];
          int ret = mbedtls_base64_decode(decoded, sizeof(decoded), &outputLen,
                                (const unsigned char*)value.c_str(), inputLen);
          if (ret == 0 && outputLen > 0) {
            uploadFile.write(decoded, outputLen);
            uploadBytesWritten += outputLen;
            MorseJSON::jsonOK();
          } else {
            MorseJSON::jsonError("Base64 decode error");
          }
        }
      }
      else if (token == "end") {
        // Finish chunked upload
        if (uploadActive) {
          String name = String(uploadFile.path());   // ← was uploadFile.name()
          uploadFile.close();
          // If we uploaded player.txt, reset all per-part word pointers
          // before scanning — a fresh file invalidates prior progress.
          if (name == "/player.txt" || name == "player.txt") {
            for (int i = 0; i < MAX_FILE_PARTS; i++)
              MorsePreferences::fileParts[i].wordPointer = 0;
          }
          MorsePreferences::scanFileParts();
          MorsePreferences::writeFilePartData();
          uploadActive = false;
          if (name == "/player.txt" || name == "player.txt") {
            MorsePreferences::fileWordPointer = 0;
            MorsePreferences::writeWordPointer();
          }
          // Report success with size
          MorseJSON::jsonUploadComplete(name, uploadBytesWritten);
        } else {
          MorseJSON::jsonError("No upload in progress");
        }
      }
      else if (token == "delete") {
        // Delete a file from SPIFFS
        String filename = value;
        if (!filename.startsWith("/"))
            filename = "/" + filename;
        if (SPIFFS.exists(filename)) {
          SPIFFS.remove(filename);
          MorseJSON::jsonOK();
        } else {
          MorseJSON::jsonError("File not found: " + filename);
        }
      }
      else if (token == "part") {
        uint8_t nr = value.toInt();
        if (nr >= 1 && nr <= MorsePreferences::filePartCount) {
            MorsePreferences::filePartSelected = nr - 1;
            MorsePreferences::writeFilePartData();
            remoteFilePartSelect = nr - 1;   // signal the selection loop
            MorseJSON::jsonFilePart(
                String(MorsePreferences::fileParts[nr - 1].name),
                nr - 1,
                MorsePreferences::filePartCount);
        } else if (MorsePreferences::filePartCount == 0) {
            MorseJSON::jsonError("File is not multipart");
        } else {
            MorseJSON::jsonError("Part number out of range (1-" +
                String(MorsePreferences::filePartCount) + ")");
        }
      }
      else
        MorseJSON::jsonError("INVALID ACTION file " + token);
    }  // end type == "file"
    //////////////////////// WIFI ///////////////////
    else if (type == "wifi") {
      String n = value.substring(0,1);
      int nr = n.toInt();

      if (nr < 0 || nr > 3)
        return (MorseJSON::jsonError("INVALID WIFI NUMBER"));
      if (nr == 0 && token != "select")
        return (MorseJSON::jsonError("INVALID WIFI NUMBER"));

      if (value.indexOf("/") == 1)
        value = value.substring(2);
      else value = "";

      if (token == "select") 
        selectWifi(nr);
      else if (token == "ssid")
        setSsid(nr, value);
      else if (token == "password")
        setPassword(nr, value); 
      else if (token == "trxpeer")
        setTrxPeer(nr, value);
      else
        MorseJSON::jsonError("INVALID PROPERTY " + token);
    } // end type == "wifi"
    ////////////////////////// MENU /////////////////////
    else if (type == "menu") {
      if (token == "stop") {
        goToMenu = true;
        MorseJSON::jsonOK();
      }
      else if (token == "start" || token == "start now") {
        // A start is only taken at the menu. It used to be dropped WITHOUT a reply when a mode was running or
        // still unwinding, and the numbered form had already moved newMenuPtr - so a client saw silence and the
        // device's menu selection changed behind the user's back. That silence posed as a firmware fault in
        // two separate bench campaigns (TODO B3). Now: refuse it, say so, change nothing.
        uint8_t nr = 0;
        if (value != "") {
          nr = (char) value.toInt();
          if (!(nr > 0 && nr < menuN && MorseMenu::isRemotelyExecutable(nr))) {
            MorseJSON::jsonError("NOT EXECUTABLE - Menu No " + value);
            return;
          }
        }
        if (m32state != menu_loop) {
          MorseJSON::jsonError("NOT AT MENU - stop the running mode first");
          return;
        }
        goToMenu = false;
        if (nr) {
          MorsePreferences::newMenuPtr = nr;
          executeMenu = true;
          if (token == "start now")
            executeNow = true;
        }
        else {
          executeMenu = true;
          if (token == "start now" && MorseMenu::isRemotelyExecutable(MorsePreferences::menuPtr))
            executeNow = true;
        }
        MorseJSON::jsonOK();
      }
      else if (token == "set") {
        uint8_t nr = (char) value.toInt();
        if (nr > 0 && nr < menuN) {
            goToMenu = true;
            MorsePreferences::menuPtr = nr;
            MorsePreferences::newMenuPtr = MorsePreferences::menuPtr;
            MorseJSON::jsonOK();
        }
        else
            MorseJSON::jsonError("INVALID argument " + value);
      }
      else
         MorseJSON::jsonError("INVALID ACTION menu " + token);
    }
#ifdef CONFIG_PRACTICE_STATS
    /////////////////////// TIME //////////////////////////////
    // Serial/USB wall-clock sync — same offset MorseWiFi's Practice Stats
    // page sets via /api/time, just reachable without WiFi. See
    // MorsePracticeStats.h and devdocs/practice-stats/README.md.
    else if (type == "time") {
      if (token == "set") {
        time_t epoch = (time_t) value.toInt();
        if (epoch > 0) {
          MorsePracticeStats::setWallClock(epoch);
          MorseJSON::jsonOK();
        }
        else
          MorseJSON::jsonError("INVALID EPOCH " + value);
      }
      else
        MorseJSON::jsonError("INVALID ACTION time " + token);
    }
    /////////////////////// STATS /////////////////////////////
    else if (type == "stats") {
      if (token == "clear") {
        MorsePracticeStats::clearLog();
        MorseJSON::jsonOK();
      }
      else if (token == "enabled") {
        MorsePracticeStats::setEnabled(value == "1" || value == "true");
        MorseJSON::jsonOK();
      }
      else
        MorseJSON::jsonError("INVALID ACTION stats " + token);
    }
#endif
    /////////////////////// KOCHLESSON //////////////////////////
    else if (type == "kochlesson") {
        uint8_t nr = (char) token.toInt();
        if (nr >= MorsePreferences::kochMinimum && nr <= MorsePreferences::kochMaximum) {
          MorsePreferences::kochFilter = nr;
          koch.setup();                                  // the lesson is the Koch filter: rebuild the word/abbrev
                                                         // tables and the adaptive probabilities for it, or the
                                                         // trainer keeps serving the previous lesson's pool
          MorsePreferences::writePreferences("morserino");   // and persist, as setParameter() does for every other PUT
          MorseJSON::jsonOK();
        }
        else
          MorseJSON::jsonError("INVALID KOCH LESSON " + token);
    }
    ////////////////////// CW/PLAY/CWMEMORY /////////////////////////////
    else if (type == "cw") {
      if (token == "play" || token == "repeat" || token == "recall") {
        if (m32state != menu_loop && (morseState == morseKeyer || morseState == morseTrx || morseState == kipKeyer)) {
          if (token == "recall") {
            /// value must be 1..8
            number = value.toInt();
;
            if (number < 1 || number > 8 || (MorsePreferences::cwMemMask & 1 << (number-1)) == 0)
              return (MorseJSON::jsonError("INVALID CW MEMORY NUMBER"));

            playCWBuffer = String(MorsePreferences::cwMem[number-1]);
            //DEBUG("@2968: playCWBuffer: " + playCWBuffer);
          }
          else {
              playCWBuffer = value;
          }
          playCWIndex = 0;
          playCWMaxIndex = playCWBuffer.length();
          startFirst = false;
          playCW = true;
          // assigned, not only set: a cw/play sent over a running cw/repeat used to inherit the repeat, and a
          // repeat never ends by itself - its client would wait for {"cw":{"event":"done"}} forever
          repeatPlayCW = (token == "repeat") || (token == "recall" && number < 3);
          MorseJSON::jsonOK();
          playCWDoneOwed = true;              // protocol 1.6: settled by cwPlayDone()

        }
        else
          MorseJSON::jsonError("CW/PLAY: Keyer not active");
      }
      else if (token == "stop")
        stopPlayCw(true);

      else if (token == "practice") {
          int dits = value.toInt();
          if (value.equalsIgnoreCase("off"))
            endPractice();
          else if (dits >= 2 && dits <= 104)
            practiceWordGap = dits;
          else
            return (MorseJSON::jsonError("INVALID CW PRACTICE VALUE " + value));
          MorseJSON::jsonOK();
      }

      else if (token == "display") {
          if (value.equalsIgnoreCase("on"))
            practiceHidePlayed = false;
          else if (value.equalsIgnoreCase("off"))
            practiceHidePlayed = true;
          else
            return (MorseJSON::jsonError("INVALID CW DISPLAY VALUE " + value));
          MorseJSON::jsonOK();
      }

      else if (token == "spacing") {                    // value = <char>/<word> or off, the ranges of the two preferences
          int slash = value.indexOf('/');
          int chars = value.toInt();
          int words = slash < 0 ? 0 : value.substring(slash + 1).toInt();
          if (value.equalsIgnoreCase("off"))
            practiceCharSpace = practiceWordSpace = 0;
          else if (chars >= MorsePreferences::pliste[posInterCharSpace].minimum && chars <= MorsePreferences::pliste[posInterCharSpace].maximum
                   && words >= MorsePreferences::pliste[posInterWordSpace].minimum && words <= MorsePreferences::pliste[posInterWordSpace].maximum) {
            practiceCharSpace = chars;
            practiceWordSpace = words;
          }
          else
            return (MorseJSON::jsonError("INVALID CW SPACING VALUE " + value));
          MorseJSON::jsonOK();
      }

      else if (token == "store") {
          // extract mem # from value
          //DEBUG("value: " + value);
          int number = value.toInt();
          if (number < 1 || number > 8)
            return (MorseJSON::jsonError("INVALID CW MEMORY NUMBER"));
          //DEBUG("indexOf: " + String(value.indexOf("/")) );
          if (value.indexOf("/") == 1)
            value = value.substring(2);
          else if (value.length() != 0)
            return (MorseJSON::jsonError("INVALID CW MEMORY ARGUMENT"));
          else value = "";

          // store it, or erase it if empty
          value = value.substring(0,47);
          value.toCharArray(MorsePreferences::cwMem[number-1],48);
          if (value == "")
            MorsePreferences::cwMemMask &= ~(1 << (number-1));
          else
            MorsePreferences::cwMemMask |= 1 << (number-1);
          // make it permanent
          MorsePreferences::setCwMem(number, value);
          MorseJSON::jsonOK();
        }
        else
        MorseJSON::jsonError("CW: INVALID ARGUMENT " + token);
    }
    else
       MorseJSON::jsonError("COMMAND " + type + " NOT YET IMPLEMENTED");
}


boolean setParameter(String token, String value) {      // change a parameter, return true if error, false if successful
    String pname; pname.reserve(20);
    bool found = false;
    int v = (int) value.toInt();

    // first find the right parameter ....
    for (uint8_t i = 0; i <= posSerialOut; ++i) {
      pname = MorsePreferences::pliste[i].parName;
      pname.toLowerCase();
      if (token != pname)
        continue;
      // if found, change its value
      if (v < MorsePreferences::pliste[i].minimum || v > MorsePreferences::pliste[i].maximum)     // error: value out of range!
        return true;
      MorsePreferences::pliste[i].value = v;

      if (v != 0) {     // wordDoubler and Autostop are mutually exclusive!
                        if (i == posWordDoubler) {
                            MorsePreferences::pliste[posAutoStop].value = 0;
                            MorsePreferences::displayValueLine(posAutoStop, MorsePreferences::pliste[posAutoStop].parName, true);
                        }
                        else if (i == posAutoStop) {
                            MorsePreferences::pliste[posWordDoubler].value = 0;
                            MorsePreferences::displayValueLine(posWordDoubler, MorsePreferences::pliste[posWordDoubler].parName,  true);
                        }
                      }


      if (i == posKochSeq)
            MorsePreferences::handleKochSequence(true);    // explicit serial (re-)selection: force a file reload
      else if (i == posCarouselStart)
            MorsePreferences::handleCarouselChange();
      else if (i == posInterCharSpace || i == posInterWordSpace)
            updateTimings();                               // live, as a speed change is - not only from the next mode start
#ifdef CONFIG_SOUND_I2S
      else if (i == posSidetoneShape)
            MorseOutput::setSidetoneEnvelope(MorsePreferences::pliste[i].value);
#endif
      found = true;
      break;
    }

    
    if (found) {
      MorsePreferences::writePreferences("morserino");    // store the new value
      return false;
    }
    else // not found
      return true;
}


void setSsid(int i, String str) {                                       // parse str first to get 1, 2 or 3 as argument
  switch (i) {
    case 1:
        MorsePreferences::wlanSSID1 = str;
        break;
    case 2:
        MorsePreferences::wlanSSID2 = str;
        break;
    case 3:
        MorsePreferences::wlanSSID3 = str;
        break;
    default:
        return;
        break;
  }
  MorsePreferences::writePreferences("morserino");
  MorseJSON::jsonOK();
}


void setPassword(int i, String str) {                                       // parse str first to get 1, 2 or 3 as argument
  switch (i) {
    case 1:
        MorsePreferences::wlanPassword1 = str;
        break;
    case 2:
        MorsePreferences::wlanPassword2 = str;
        break;
    case 3:
        MorsePreferences::wlanPassword3 = str;
        break;
    default:
        return;
        break;
  }
  MorsePreferences::writePreferences("morserino");
  MorseJSON::jsonOK();

}


void setTrxPeer(int i, String str) {                                       // parse str first to get 1, 2 or 3 as argument
  switch (i) {
    case 1:
        MorsePreferences::wlanTRXPeer1 = str;
        break;
    case 2:
        MorsePreferences::wlanTRXPeer2 = str;
        break;
    case 3:
        MorsePreferences::wlanTRXPeer3 = str;
        break;
    default:
        return;
        break;
  }
  MorsePreferences::writePreferences("morserino");
  MorseJSON::jsonOK();
}


void selectWifi(int i) {
    switch(i) {
      case 0: MorsePreferences::useEspNow = true;
        break;
      case 1: MorsePreferences::writeWifiInfo(MorsePreferences::wlanSSID1, MorsePreferences::wlanPassword1, MorsePreferences::wlanTRXPeer1);
              MorsePreferences::useEspNow = false;
        break;
      case 2: MorsePreferences::writeWifiInfo(MorsePreferences::wlanSSID2, MorsePreferences::wlanPassword2, MorsePreferences::wlanTRXPeer2);
              MorsePreferences::useEspNow = false;
      break;
      case 3: MorsePreferences::writeWifiInfo(MorsePreferences::wlanSSID3, MorsePreferences::wlanPassword3, MorsePreferences::wlanTRXPeer3);
               MorsePreferences::useEspNow = false;
        break;
  }
  MorsePreferences::wlanChoice = i;
  MorsePreferences::writePreferences("morserino");
  MorseJSON::jsonOK();
}


// fromCommand: PUT cw/stop, which is answered "ok" like every command. A paddle touch is not a command and gets
// no "ok" (until protocol 1.6 it did - an unsolicited reply that a client with a command in flight would take for
// its own); since 1.6 the client hears of it from {"cw":{"event":"done","reason":"stopped"}}, sent after the "ok".
void stopPlayCw(boolean fromCommand) {     /// sort of emergency stop for M32p cw/play
            keyOut(false,true,0,0);
            playCW = false;
            repeatPlayCW = false;
            playCWBuffer = clearText = CWword = ""; CWwordPos = 0;
            playCWMaxIndex = 0;
            startFirst = true;
            if (fromCommand)
                MorseJSON::jsonOK();
            cwPlayDone(true);
}
