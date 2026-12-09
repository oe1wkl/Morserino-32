// MorseQsoGen.h — Random QSO: the CW Generator lets you listen in on a band.
//
// Two stations work each other; one of them holds the frequency for a while
// (the "occupier"), so it is the same station QSO after QSO while the callers
// change, until it says it is leaving (qsy / qrt) and someone else takes over.
// Three kinds of traffic, chosen in the menu: SOTA/POTA, Standard, Contest.
//
// The engine knows nothing about CW timing or the display. fetchNewWord()
// (m32_v6.ino) asks it for the next item, one at a time: a word, or the
// silence before the next over. Words carry the station that sends them as a
// pitch step: 0 for the occupier (you are tuned to it), +1 or -1 for its
// partner. Text is lower case; prosigns travel as their one-character codes
// (K = <sk>, N = <kn>), and = is <bt>, as everywhere in the generator.
//
// Design and Willi's decisions: devdocs/random-qso/DESIGN.md.

#ifndef MORSEQSOGEN_H_
#define MORSEQSOGEN_H_

#include <stdint.h>
#include <stddef.h>

namespace MorseQsoGen {

enum Type : uint8_t { SOTA_POTA, STANDARD, CONTEST };   // the menu's order, as in the QSO Bot
enum Item : uint8_t { WORD, PAUSE };

constexpr size_t MAX_WORD = 24;     // the longest word handed out, terminator included

// A fresh band: the first item is the silence before a new occupier's first over.
void begin(Type type);

// Contest exchange, as the Contest Type preference: 0 = CQ WW (RST + CQ zone),
// 1 = WPX/Sprint (RST + serial number). Read when a station starts its run.
void setContestType(uint8_t contestType);

// The next item. WORD: `word` holds it, `pitchStep` is its station (0 = the
// occupier, +1/-1 = its partner), `overStart` is true for the first word of an
// over. PAUSE: wait `pauseMs` before asking again.
Item next(char* word, size_t cap, uint16_t& pauseMs, int8_t& pitchStep, bool& overStart);

// The last word handed out ended a QSO (Max # of Words ends a run only there).
bool qsoEnded();

// Resuming after a pause: the over that was being sent starts again from its
// first word. Nothing to do if the pause fell between two overs.
void rewindOver();

// The run has ended (the closing "+" went out): a later start goes on with the
// next QSO, not with a repeat of the last over.
void settle();

}  // namespace MorseQsoGen

// Supplied by the firmware (m32_v6.ino, from getRandomCall()) or by the host test:
// a random call sign in lower case, with the continent mask and CQ zone of its prefix.
void qsoGenRandomCall(char* out, size_t cap, uint8_t& continent, uint8_t& cqZone);

#endif  // MORSEQSOGEN_H_
