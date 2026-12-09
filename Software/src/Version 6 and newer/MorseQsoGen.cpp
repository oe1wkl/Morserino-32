// MorseQsoGen.cpp — Random QSO for the CW Generator. See MorseQsoGen.h and
// devdocs/random-qso/DESIGN.md.
//
// A QSO is a list of steps (CQ, answer, report, ...), chosen when it starts;
// each step becomes one over, built from a template when its turn comes and
// then handed out word by word. Templates name their fields relative to the
// station sending the over ("%mc" = my call, "%yn" = your name), so one
// template serves both sides of a QSO:
//
//   %mc %yc  call            %mn %yn  name         %mq %yq  QTH
//   %mr %yr  rig             %ma %ya  antenna      %mw %yw  weather
//   %mg %yg  age             %mf %yf  SOTA/POTA reference
//   %mt %yt  US state / Canadian province, else the QTH (SOTA/POTA: "ur 5nn mo bk")
//   %mx %yx  contest exchange (CQ zone, or serial number)
//   %R  the sender's signal report, the same all QSO      %5  5nn, or 599
//   %G  the QSO's greeting (gm, ga, ...)   %A  sota / pota   %S  s2s / p2p
//   %P  the receiver's call up to its call-area digit (a contest partial)
//   %Q  why the sender asks for a repeat (qsb, hvy qrn, ...), one per station and QSO
//
// Anything after the code in the same word is kept ("%P?" -> "dl2?").
// Prosigns are their one-character codes: K = <sk>, N = <kn>, + = <ar>.

#include "MorseQsoGen.h"
#include "qso_content.h"
#include <string.h>
#include <stdio.h>
#include <ctype.h>

namespace MorseQsoGen {
namespace {

// ---- helpers ------------------------------------------------------------------------------

inline bool chance(int percent)            { return random(100) < percent; }
inline long between(long lo, long hi)      { return random(lo, hi + 1); }      // both ends included
template <size_t N> inline const char* pick(const char* const (&a)[N]) { return a[random((long) N)]; }

// ---- the stations -------------------------------------------------------------------------

struct Station {
    char        call[18];
    char        name[12];       // name, QTH, weather and reference: lower case, from qso_content (placeOf the call)
    char        qth[16];
    const char* rig;            // the rig, antenna and age pools are upper case: lowered as they are said
    const char* ant;
    char        wx[10];
    const char* age;
    char        ref[16];        // SOTA summit / POTA park: the activator's, or a chaser's who is out too (S2S/P2P)
    char        region[3];      // US state / Canadian province, from the call area; "" elsewhere
    QsoContent::Place place;    // country, call-area region and CQ zone of the call
    uint8_t     continent;
    uint8_t     zone;           // CQ zone, the CQ WW exchange
    uint16_t    serial;         // this QSO's serial number, the WPX/Sprint exchange
};

// Ends the call at its first '/' and appends "/p" - an activator signs portable.
void makePortable(char* call, size_t cap) {
    char* slash = strchr(call, '/');
    if (slash) *slash = '\0';
    strncat(call, "/p", cap - strlen(call) - 1);
}

// `other` is the occupier when `s` is to be its caller, else nullptr. wantSota: where the call
// area has several regions (US states), take one with summits - for a SOTA activator.
void newStation(Station& s, const Station* other, bool wantSota = false) {
    for (int tries = 0; tries < 4; tries++) {
        qsoGenRandomCall(s.call, sizeof s.call, s.continent, s.zone);
        if (!other || strcmp(s.call, other->call) != 0)
            break;
    }
    // getRandomCall() makes every 8th call /p or /m. A station that holds a frequency for a
    // ragchew or a contest run is hardly ever mobile (an activator gets its /p in newOccupier()),
    // and among callers half as many is plenty.
    char* slash = strchr(s.call, '/');
    if (slash && (!other || chance(50)))
        *slash = '\0';
    // Name, QTH, weather, state and zone follow the call: an OE6 is in Graz, a W6 in zone 3.
    s.place = QsoContent::placeOf(s.call, wantSota);
    if (s.place.zone)
        s.zone = s.place.zone;
    if (s.zone == 0 || s.zone > 40)
        s.zone = between(1, 40);
    QsoContent::pickName(s.place, s.name, sizeof s.name);
    if (other && strcmp(s.name, other->name) == 0)                 // two HANSes would make a confusing QSO
        QsoContent::pickName(s.place, s.name, sizeof s.name);
    QsoContent::pickQth(s.place, s.qth, sizeof s.qth);
    s.rig  = QsoContent::kRigs[random(QsoContent::kRigsCount)];
    s.ant  = QsoContent::kAnts[random(QsoContent::kAntsCount)];
    QsoContent::pickWx(s.place, s.wx, sizeof s.wx);
    s.age  = QsoContent::kAges[random(QsoContent::kAgesCount)];
    s.ref[0] = '\0';
    QsoContent::stateOf(s.place, s.region, sizeof s.region);
    s.serial = 1;
}

// ---- the steps of a QSO -------------------------------------------------------------------

enum Step : uint8_t {
    QRL, CQ,                                                        // the occupier, every type
    ANSWER, REPORT_OCC, REPORT_CAL, INFO_OCC, INFO_CAL,             // Standard
    BYE_OCC, BYE_CAL, FINAL_OCC,
    EE_CAL,                                                         // the caller's "e e" back (Standard, SOTA/POTA)
    S_CALLQ, S_CALL_RPT,                                            // Standard repeats: a half-copied call ("dl2? de ..."),
    S_AGNQ_CAL, S_RPT_OCC, S_AGNQ_OCC, S_RPT_CAL,                   // a lost report ("sri qsb pse agn") and the report again
    C_CALL, C_AGN, C_CALL_AGN, C_EXCH_OCC, C_EXCH_CAL, C_TU,        // Contest
    C_NRQ_CAL, C_NR_OCC, C_NRQ_OCC, C_NR_CAL,                       // ... a lost exchange ("nr?") and the number again
    P_CALL, P_AGN, P_CALL_AGN, P_REPORT_OCC, P_RST_Q, P_RST_RPT,    // SOTA/POTA
    P_REPORT_CAL, P_FINAL_OCC,
};

bool sentByCaller(Step s) {
    switch (s) {
        case ANSWER: case REPORT_CAL: case INFO_CAL: case BYE_CAL:
        case S_CALL_RPT: case S_AGNQ_CAL: case S_RPT_CAL:
        case C_CALL: case C_CALL_AGN: case C_EXCH_CAL: case C_NRQ_CAL: case C_NR_CAL:
        case P_CALL: case P_CALL_AGN: case P_RST_Q: case P_REPORT_CAL: case EE_CAL:
            return true;
        default:
            return false;
    }
}

constexpr uint8_t MAX_STEPS = 24;

// Standard: what a station lost of its partner's report - all of it (asked for at once, in an over of
// its own), or one item (asked for inside its next over, and repeated in the partner's next).
enum Miss : uint8_t { MISS_NONE, MISS_ALL, MISS_NAME, MISS_QTH, MISS_RST };

// ---- state --------------------------------------------------------------------------------

Type     gType        = STANDARD;
uint8_t  gContestType = 0;              // as set; taken into gRunContestType when a run starts
uint8_t  gRunContestType = 0;           // the exchange of the current occupier's run

Station  gOcc;                          // holds the frequency
Station  gCal;                          // works it, one QSO
uint8_t  gStintLeft   = 0;              // QSOs the occupier still makes, the current one included
bool     gStintStart  = true;           // the current QSO is the occupier's first
bool     gLeaving     = false;          // ... or its last: it says so (qsy / qrt)
bool     gBandStart   = true;           // nothing handed out since begin()
bool     gSota        = true;           // SOTA/POTA: the occupier activates a summit (else a park)
bool     gBusy        = false;          // SOTA/POTA: a pileup - no greetings, short calls, "tu qrz?"
bool     gPrevQrz     = false;          // SOTA/POTA: the last QSO ended "qrz?" - the next caller is there
uint16_t gNextSerial  = 1;              // the occupier's next contest serial
int8_t   gCallerStep  = 1;              // the caller's pitch, in steps from the occupier's

// chosen once per QSO, so its overs agree with each other
const char* gGreeting = "gm";
bool     gChaserOut   = false;          // SOTA/POTA: the chaser is on a summit / in a park too
bool     gAckOut      = false;          // SOTA/POTA: ... and the activator acknowledges it ("r s2s")
bool     gFinalQrz    = false;          // SOTA/POTA: the activator closes with "tu qrz?", not "e e"
char     gRstOcc[4]   = "599";          // the reports the two stations give each other
char     gRstCal[4]   = "599";
Miss     gCalMiss     = MISS_NONE;      // Standard: what the caller lost of the occupier's report
Miss     gOccMiss     = MISS_NONE;      // ... and the occupier of the caller's
Miss     gOwedOcc     = MISS_NONE;      // an item the occupier was asked for and repeats in its next over
Miss     gOwedCal     = MISS_NONE;      // ... and the caller
const char* gWhyOcc   = "qsb";          // %Q: why a station asks for a repeat, the conditions at its end
const char* gWhyCal   = "qsb";
bool     gRefGiven    = false;          // SOTA/POTA: the activator's report named its summit / park
bool     gAskRef      = false;          // ... it did not, and the hunter asks for it ("ref?"), not for the report

Step     gSteps[MAX_STEPS];
uint8_t  gStepCount   = 0;
uint8_t  gStepIdx     = 0;              // the next step to build

char     gOver[256];                    // the over being handed out
size_t   gOverLen     = 0;
size_t   gOverPos     = 0;
bool     gOverByCaller = false;
const char* gOver5nn  = "5nn";          // %5 of the over being built
bool     gOverCut     = false;          // contest serial with cut zeros (t)

bool     gLastWasWord = false;          // the last item handed out was a word of gOver
bool     gQsoEnded    = false;
uint16_t gResumePause = 0;              // rewindOver(): a moment's silence before the over again

// ---- building an over ---------------------------------------------------------------------

void append(const char* s, size_t n, bool lower) {
    while (n-- && *s && gOverLen < sizeof gOver - 1) {
        char c = *s++;
        gOver[gOverLen++] = lower ? (char) tolower((unsigned char) c) : c;
    }
    gOver[gOverLen] = '\0';
}

void startWord() {
    if (gOverLen && gOver[gOverLen - 1] != ' ' && gOverLen < sizeof gOver - 1) {
        gOver[gOverLen++] = ' ';
        gOver[gOverLen] = '\0';
    }
}

void appendNumber(unsigned v, bool serial) {
    char b[8];
    snprintf(b, sizeof b, serial ? "%03u" : "%u", v);
    if (serial && gOverCut)                                     // cut numbers: leading zeros as t
        for (char* p = b; *p == '0' && p[1]; p++) *p = 't';
    append(b, sizeof b, false);
}

// The receiver's call up to and including its call-area digit: what a contest operator
// copied of a weak caller ("dl2?").
void appendPartial(const char* call) {
    size_t end = strcspn(call, "/"), cut = end;
    for (size_t i = 0; i < end; i++)
        if (isdigit((unsigned char) call[i]) && i > 0)
            cut = i + 1;
    append(call, cut, false);
}

// Expand one %-code; returns the number of code characters it used (after the %).
size_t expand(const char* code, const Station& me, const Station& you) {
    switch (code[0]) {
        case 'R': append(gOverByCaller ? gRstCal : gRstOcc, 4, false);   return 1;
        case '5': append(gOver5nn, 8, false);                       return 1;
        case 'G': append(gGreeting, 8, false);                      return 1;
        case 'A': append(gSota ? "sota" : "pota", 4, false);        return 1;
        case 'S': append(gSota ? "s2s" : "p2p", 3, false);          return 1;
        case 'P': appendPartial(you.call);                          return 1;
        case 'Q': append(gOverByCaller ? gWhyCal : gWhyOcc, 8, false); return 1;
        case 'm':
        case 'y': {
            const Station& st = code[0] == 'm' ? me : you;
            switch (code[1]) {
                case 'c': append(st.call, sizeof st.call, false);   break;
                case 'n': append(st.name, 16, true);                break;
                case 'q': append(st.qth,  16, true);                break;
                case 'r': append(st.rig,  16, true);                break;
                case 'a': append(st.ant,  16, true);                break;
                case 'w': append(st.wx,   16, true);                break;
                case 'g': append(st.age,  4,  false);               break;
                case 'f': append(st.ref,  16, true);                break;
                case 't': if (st.region[0]) append(st.region, 3, false);
                          else              append(st.qth, 16, true);
                          break;
                case 'x': if (gRunContestType == 0) appendNumber(st.zone, false);
                          else                      appendNumber(st.serial, true);
                          break;
            }
            return 2;
        }
    }
    return 0;
}

// Append a template (one or more words) to the over.
void say(const char* t) {
    const Station& me  = gOverByCaller ? gCal : gOcc;
    const Station& you = gOverByCaller ? gOcc : gCal;
    while (*t) {
        while (*t == ' ') t++;
        if (!*t) break;
        startWord();
        const char* end = t + strcspn(t, " ");
        if (*t == '%' && t + 1 < end) {
            size_t used = expand(t + 1, me, you);
            append(t + 1 + used, end - t - 1 - used, false);    // a tail such as the ? of "%P?"
        } else
            append(t, end - t, false);
        t = end;
    }
}

// ---- the overs ----------------------------------------------------------------------------
// Wording and mix reviewed by Willi, 2026-12-08 (devdocs/random-qso/DESIGN.md) - he is the authority on
// CW procedure (UX_CONVENTIONS §6).

// Repeat requests (Willi, 2026-12-09): a station that lost one item of its partner's report asks for
// it inside its next over, with its reason (%Q); the partner sends it again in the over after that.
inline Miss itemOf(Miss m) { return m >= MISS_NAME ? m : MISS_NONE; }

void askFor(Miss m) {
    static const char* const name[] = { "sri %Q pse rpt ur name =", "pse rpt ur name =",
                                        "sri %Q missed ur name pse rpt =", "ur name? =" };
    static const char* const qth[]  = { "sri %Q pse rpt ur qth =", "pse rpt ur qth =",
                                        "sri %Q missed ur qth pse rpt =", "ur qth? =" };
    static const char* const rst[]  = { "sri %Q pse rpt rst =", "pse rpt rst =",
                                        "sri %Q missed ur rprt pse rpt =", "rst? =" };
    switch (m) {
        case MISS_NAME: say(pick(name)); break;
        case MISS_QTH:  say(pick(qth));  break;
        case MISS_RST:  say(pick(rst));  break;
        default: break;
    }
}

void answerItem(Miss m) {
    static const char* const name[] = { "name %mn %mn =", "name %mn %mn %mn =", "ok name %mn %mn =", "name is %mn %mn =" };
    static const char* const qth[]  = { "qth %mq %mq =", "qth %mq %mq %mq =", "ok qth %mq %mq =", "qth is %mq %mq =" };
    static const char* const rst[]  = { "ur rst %R %R =", "ur rst %R %R %R =", "ok ur rst %R %R =", "ur %R %R =" };
    switch (m) {
        case MISS_NAME: say(pick(name)); break;
        case MISS_QTH:  say(pick(qth));  break;
        case MISS_RST:  say(pick(rst));  break;
        default: break;
    }
}

// The item the sender of this over owes its partner, sent now (and no longer owed).
void answerOwed(bool byCaller) {
    Miss& owed = byCaller ? gOwedCal : gOwedOcc;
    answerItem(owed);
    owed = MISS_NONE;
}

void overStandard(Step s) {
    switch (s) {
        case CQ: {
            static const char* const first[] = { "cq cq cq de %mc %mc %mc k", "cq cq cq de %mc %mc k",
                                                 "cq cq de %mc %mc %mc k",   "cq cq cq de %mc %mc pse k" };
            static const char* const again[] = { "cq cq de %mc %mc k", "cq de %mc %mc k",
                                                 "cq cq cq de %mc k",  "cq de %mc %mc %mc k" };
            say(gStintStart ? pick(first) : pick(again));
            break;
        }
        case ANSWER: {
            static const char* const t[] = { "%yc de %mc %mc", "%yc de %mc %mc %mc", "%yc %yc de %mc %mc" };
            say(pick(t));
            say(chance(20) ? "+ k" : "k");                     // usually k, rarely <ar> k (Willi: 4 in 5)
            break;
        }
        case REPORT_OCC:
        case REPORT_CAL: {
            static const char* const thanksOcc[] = { "%G dr om es tnx fer call =", "%G es tnx fer call =",
                                                     "tnx fer ur call =", "r %G om tnx fer call =" };
            static const char* const thanksCal[] = { "r %G %yn es tnx fer rprt =", "r r tnx %yn fer fb rprt =",
                                                     "fb %yn tnx fer rprt =", "%G dr %yn tnx fer rprt =" };
            static const char* const thanksNoName[] = { "r %G om es tnx fer rprt =", "r r tnx fer fb rprt =",  // the name was lost
                                                        "%G om tnx fer rprt =", "r %G es tnx fer rprt =" };
            static const char* const thanksNoRst[]  = { "r %G %yn =", "r r %G dr %yn =", "%G %yn es tnx =" }; // ... the report
            static const char* const rst[]  = { "ur rst %R %R =", "ur rst %R %R =", "ur %R %R =", "rst %R %R =" };
            static const char* const name[] = { "name %mn %mn =", "name %mn %mn =", "op %mn %mn =", "name hr %mn %mn =" };
            static const char* const qth[]  = { "qth %mq %mq =", "qth %mq %mq =", "qth hr %mq %mq =", "qth is %mq %mq =" };
            static const char* const end[]  = { "hw? %yc de %mc k", "hw cpy? %yc de %mc k",   // <kn> 2 in 4 (Willi)
                                                "hw cpy? %yc de %mc N", "hw? %yc de %mc N" };
            const Miss ask = s == REPORT_CAL ? itemOf(gCalMiss) : MISS_NONE;   // the caller lost a piece of the report
            const bool askFirst = chance(60);
            say("%yc de %mc =");
            if (s == REPORT_OCC)        say(pick(thanksOcc));
            else if (ask == MISS_NAME)  say(pick(thanksNoName));
            else if (ask == MISS_RST)   say(pick(thanksNoRst));
            else                        say(pick(thanksCal));
            if (askFirst) askFor(ask);
            say(pick(rst));
            if (chance(70)) { say(pick(name)); say(pick(qth)); }
            else            { say(pick(qth));  say(pick(name)); }
            if (!askFirst) askFor(ask);
            if (ask) gOwedOcc = ask;                                // the occupier repeats it in its next over
            say(pick(end));
            break;
        }
        case INFO_OCC:
        case INFO_CAL: {
            static const char* const ack[] = { "r fb %yn =", "r r %yn tnx fer info =", "r ok %yn =", "fb %yn =" };
            static const char* const ackNoName[] = { "r fb om =", "r r tnx fer info =", "r ok =", "fb om =" };
            static const char* const rig[] = { "rig %mr =", "rig hr %mr =", "rig hr is %mr =" };
            static const char* const ant[] = { "ant %ma =", "ant is %ma =", "ant hr %ma =" };
            static const char* const wx[]  = { "wx %mw =", "wx hr %mw =", "wx is %mw =" };
            static const char* const age[] = { "age %mg =", "age hr %mg =" };
            static const char* const end[] = { "hw? %yc de %mc k", "%yc de %mc k",            // <kn> 2 in 4 (Willi)
                                               "hw? %yc de %mc N", "%yc de %mc N" };
            const Miss ask = s == INFO_OCC ? itemOf(gOccMiss) : MISS_NONE;     // the occupier lost a piece of the report
            say("%yc de %mc =");
            say(ask == MISS_NAME ? pick(ackNoName) : pick(ack));
            answerOwed(s == INFO_CAL);                              // what the partner asked for in its last over
            askFor(ask);
            if (ask) gOwedCal = ask;
            say(pick(rig));
            if (chance(90)) say(pick(ant));
            if (chance(80)) say(pick(wx));
            if (chance(35)) say(pick(age));
            say(pick(end));
            break;
        }
        case BYE_OCC:
        case BYE_CAL: {
            static const char* const tnxOcc[] = { "r tnx fer fb qso %yn =", "tnx fer nice qso %yn =",
                                                  "r r %yn tnx fer qso =" };
            static const char* const tnxCal[] = { "r tnx %yn fer fb qso =", "tnx %yn fer qso =",
                                                  "r r tnx fer qso %yn =" };
            static const char* const bye[]    = { "73 es gl =", "vy 73 =", "73 es gd dx =", "73 73 =" };
            say("%yc de %mc =");
            answerOwed(s == BYE_CAL);                               // asked for in the report, and no info round between
            say(s == BYE_OCC ? pick(tnxOcc) : pick(tnxCal));
            if (chance(45)) say("hpe cuagn =");
            say(pick(bye));
            say("%yc de %mc K");
            break;
        }
        case FINAL_OCC: {
            static const char* const stay[]  = { "e e", "tu e e", "73 e e", "tu 73 e e" };
            static const char* const leave[] = { "73 %yc qsy e e", "tu 73 qsy e e", "tu 73 qrt e e", "73 es gl qsy e e" };
            say(gLeaving ? pick(leave) : pick(stay));
            break;
        }
        case S_CALLQ: {                                             // the occupier half copied the answer to its CQ
            static const char* const t[] = { "%P? %P? de %mc k", "%P? de %mc k", "qrz? de %mc k", "%P? pse rpt ur call k" };
            say(pick(t));
            break;
        }
        case S_CALL_RPT: {
            static const char* const t[] = { "%yc de %mc %mc %mc k", "%yc de %mc %mc k", "de %mc %mc %mc k" };
            say(pick(t));
            break;
        }
        case S_AGNQ_CAL:                                            // a whole report lost
        case S_AGNQ_OCC: {
            static const char* const t[] = { "sri %Q pse agn %yc de %mc k", "%yc de %mc sri %Q pse rpt k",
                                             "pse agn %yc de %mc k", "sri %Q pse agn k" };
            say(pick(t));
            break;
        }
        case S_RPT_OCC:                                             // ... and sent again, the essentials only
        case S_RPT_CAL: {
            static const char* const ok[]   = { "ok ok =", "r r ok =", "ok =" };
            static const char* const rst[]  = { "ur rst %R %R =", "ur rst %R %R %R =", "rst %R %R =" };
            static const char* const name[] = { "name %mn %mn =", "name %mn %mn %mn =", "op %mn %mn =" };
            static const char* const qth[]  = { "qth %mq %mq =", "qth %mq %mq %mq =" };
            static const char* const end[]  = { "hw cpy? %yc de %mc k", "hw now? %yc de %mc k",
                                                "hw? %yc de %mc N", "%yc de %mc k" };
            say("%yc de %mc =");
            say(pick(ok));
            say(pick(rst));
            say(pick(name));
            say(pick(qth));
            say(pick(end));
            break;
        }
        default: break;
    }
}

void overContest(Step s) {
    switch (s) {
        case CQ: {
            static const char* const t[] = { "cq test %mc %mc", "cq %mc test", "cq test %mc %mc test",
                                             "test %mc %mc", "cq test %mc" };
            say(pick(t));
            break;
        }
        case C_CALL:      say(chance(80) ? "%mc" : "%mc %mc");                break;
        case C_AGN:       say(chance(50) ? "agn?" : "%P?");                   break;
        case C_CALL_AGN:  say("%mc %mc");                                     break;
        case C_EXCH_OCC:  say("%yc %5 %mx");                                  break;
        case C_EXCH_CAL: {
            static const char* const t[] = { "tu %5 %mx", "tu %5 %mx", "%5 %mx", "r %5 %mx" };
            say(pick(t));
            break;
        }
        case C_TU: {
            static const char* const stay[]  = { "tu %mc", "tu %mc", "tu %mc test", "tu" };
            static const char* const leave[] = { "tu qrt", "tu %mc qsy", "tu 73 qrt" };
            say(gLeaving ? pick(leave) : pick(stay));
            break;
        }
        case C_NRQ_CAL:                                             // the exchange lost: ask for the number
        case C_NRQ_OCC: {
            static const char* const serial[] = { "nr?", "nr?", "agn?", "?" };
            static const char* const zone[]   = { "agn?", "agn?", "nr?", "?" };
            say(gRunContestType ? pick(serial) : pick(zone));
            break;
        }
        case C_NR_OCC:                                              // ... and get it again, twice, uncut (buildOver)
        case C_NR_CAL: {
            static const char* const t[] = { "%mx %mx", "%mx %mx", "%5 %mx %mx", "%mx %mx %mx" };
            say(pick(t));
            break;
        }
        default: break;
    }
}

// SOTA/POTA follows Willi's guidelines of 2026-12-08: CQ SOTA ... ON <ref>, the hunter's
// "<act> de <call> <call> k" (or just the call twice in a pileup), the activator's "tu ur 5nn 5nn"
// with its state, park or summit, the hunter's "tu ur 5nn 5nn mo bk", "tu 73 de <act> e e" (or
// "tu qrz?" when busy) and the hunter's "73 e e". Reports and locations go twice, against QSB.
void overSotaPota(Step s) {
    switch (s) {
        case CQ: {
            // SOTA activators give the summit every few CQs; POTA ones mostly leave the park to the spots
            static const char* const sotaRef[]   = { "cq sota de %mc on %mf k", "cq cq sota de %mc %mc on %mf k",
                                                     "cq sota cq sota de %mc on %mf %mf k" };
            static const char* const sota[]      = { "cq sota de %mc %mc k", "cq cq sota de %mc %mc k" };
            static const char* const potaRef[]   = { "cq cq pota de %mc %mc %mf k", "cq pota de %mc %mc %mf k" };
            static const char* const pota[]      = { "cq cq pota de %mc %mc k", "cq pota cq pota de %mc %mc k",
                                                     "cq pota de %mc %mc k" };
            static const char* const againRef[]  = { "cq %A de %mc on %mf k", "cq %A de %mc %mc on %mf k" };
            static const char* const againPRef[] = { "cq pota de %mc %mf k", "qrz? pota de %mc %mf k" };
            static const char* const again[]     = { "qrz? de %mc", "cq %A de %mc k", "qrz? %A de %mc k", "qrz?" };
            if (gStintStart) {
                if (gSota) say(chance(80) ? pick(sotaRef) : pick(sota));
                else       say(chance(30) ? pick(potaRef) : pick(pota));
            } else {
                if (gSota && chance(40))       say(pick(againRef));
                else if (!gSota && chance(20)) say(pick(againPRef));
                else                           say(pick(again));
            }
            break;
        }
        case P_CALL: {
            static const char* const busy[]    = { "%mc %mc", "%mc %mc", "%mc" };
            static const char* const relaxed[] = { "%yc de %mc %mc k", "%yc de %mc %mc k", "%yc de %mc k", "%mc %mc" };
            static const char* const out[]     = { "%yc de %mc %mc %S %mf k", "%mc %mc %S %mf", "de %mc %S %mf %mf k",
                                                   "%mc %S %mf" };
            if (gChaserOut)  say(pick(out));                        // S2S / P2P plus the hunter's own reference
            else             say(gBusy ? pick(busy) : pick(relaxed));
            break;
        }
        case P_AGN: {                                               // a call half copied: ask, don't guess
            static const char* const t[] = { "%P?", "%P?", "agn?", "?" };
            say(pick(t));
            break;
        }
        case P_CALL_AGN: {
            static const char* const t[] = { "%mc %mc", "%mc %mc %mc", "de %mc %mc k" };
            say(pick(t));
            break;
        }
        case P_REPORT_OCC: {
            static const char* const ack[]   = { "r %S", "fb %S", "%G %S tnx", "r r %S" };   // half the hunters who are out (Willi)
            static const char* const greet[] = { "%G", "%G tu", "%G om", "tnx" };
            static const char* const ref[]   = { "ref %mf %mf", "ref %mf", "%mf %mf", "%mf" };
            static const char* const where[] = { "%mt %mt", "%mt", "qth %mt %mt" };
            say("%yc");
            if (gAckOut)                      say(pick(ack));
            else if (!gBusy && chance(60))    say(pick(greet));
            else if (chance(60))              say("tu");
            say(chance(85) ? "ur %R %R" : "ur %R");
            gRefGiven = false;
            if (chance(55)) {                                       // often its summit, park or state as well
                gRefGiven = gSota || chance(50);
                say(gRefGiven ? pick(ref) : pick(where));
            }
            say("bk");
            break;
        }
        case P_RST_Q: {                                             // the hunter lost the report - or never got the reference
            static const char* const rst[] = { "rst?", "rst?", "agn?", "rpt rst?" };
            static const char* const ref[] = { "ref?", "ref?", "pse ref?" };
            gAskRef = !gRefGiven && chance(50);
            say(gAskRef ? pick(ref) : pick(rst));
            break;
        }
        case P_RST_RPT: {
            static const char* const rst[] = { "ur %R %R bk", "%R %R bk", "%R %R %R bk", "r ur %R %R bk" };
            static const char* const ref[] = { "ref %mf %mf bk", "%mf %mf bk", "r ref %mf %mf bk", "ref %mf %mf %mf bk" };
            say(gAskRef ? pick(ref) : pick(rst));
            break;
        }
        case P_REPORT_CAL: {
            static const char* const busy[]    = { "tu", "r tu", "r", "tu" };
            static const char* const relaxed[] = { "tu", "r tu", "%G tu", "r r", "tnx" };
            if (chance(30)) say("bk");
            say(gBusy ? pick(busy) : pick(relaxed));
            say(chance(85) ? "ur %R %R" : "ur %R");
            if (gChaserOut && chance(50))   say(chance(50) ? "%S %mf %mf" : "%S %mf");
            else if (chance(55))            say(chance(50) ? "%mt %mt" : "%mt");
            if (!gBusy && chance(15))       say("op %mn");
            if (chance(35))                 say("73");
            say("bk");
            break;
        }
        case P_FINAL_OCC: {
            static const char* const stay[]  = { "tu 73 de %mc e e", "tu 73 de %mc e e", "tu 73 e e", "r tu 73 e e",
                                                 "tnx 73 de %mc e e", "bk tu 73 e e" };
            static const char* const qrz[]   = { "tu 73 qrz?", "tu qrz?", "tu 73 de %mc qrz?", "tu %mc qrz?" };
            static const char* const leave[] = { "tu 73 tnx all qrt e e", "tnx all 73 qrt e e", "tu 73 de %mc qrt e e",
                                                 "tu 73 qsy e e", "bk tu 73 qrt e e" };
            say(gLeaving ? pick(leave) : gFinalQrz ? pick(qrz) : pick(stay));
            break;
        }
        default: break;
    }
}

// How hard a station copies its partner, judged by the report it gives: 1 for a strong signal,
// 2 for a fair one, 3 for a weak or hard to read one. It multiplies the chance of a repeat request.
int copyWeight(const char rst[4]) {
    const char s = rst[1] == 'n' ? '9' : rst[1];
    if (rst[0] < '5' || s <= '5') return 3;
    return s <= '7' ? 2 : 1;
}

// What a station lost of its partner's report: all of it with allPermille * weight, one item with
// itemPermille * weight (only when `items` - it can be asked for in a later over).
Miss pickMiss(int weight, int allPermille, int itemPermille, bool items) {
    static const Miss item[] = { MISS_NAME, MISS_NAME, MISS_QTH, MISS_QTH, MISS_RST };
    const long r = random(1000);
    if (r < allPermille * weight)                           return MISS_ALL;
    if (items && r < (allPermille + itemPermille) * weight) return item[random((long) (sizeof item / sizeof item[0]))];
    return MISS_NONE;
}

// %Q - QSB, QRM or QRN at the station's end; "hvy" only where it gives a fair or weak report.
const char* whyRepeat(int weight) {
    static const char* const t[] = { "qsb", "qrm", "qrn", "hvy qsb", "hvy qrm", "hvy qrn" };
    return t[random(weight > 1 ? 6 : 3)];
}

// A report, as one station gives it. SOTA/POTA: 599 almost always as 5nn, other 9s often cut too.
void pickRst(char out[4]) {
    static const char* const rstRagchew[] = { "599", "599", "599", "589", "579", "579", "569", "559", "549", "449", "479" };
    static const char* const rstSota[]    = { "599", "599", "599", "599", "579", "559", "559", "569", "449", "339" };
    memcpy(out, gType == SOTA_POTA ? pick(rstSota) : pick(rstRagchew), 4);
    if (gType != SOTA_POTA)
        return;
    const bool cut = strcmp(out, "599") == 0 ? chance(90) : chance(50);
    if (cut)
        for (char* c = out + 1; *c; c++)
            if (*c == '9') *c = 'n';
}

void buildOver(Step s) {
    gOverLen = gOverPos = 0;
    gOver[0] = '\0';
    gOverByCaller = sentByCaller(s);
    gOver5nn = chance(85) ? "5nn" : "599";
    gOverCut = chance(50) && s != C_NR_OCC && s != C_NR_CAL;    // a number asked for goes out in full

    if (s == QRL) {
        say(chance(35) ? "qrl? de %mc" : "qrl?");
        return;
    }
    if (s == EE_CAL) {                                          // SOTA/POTA hunters wave with "73 e e"
        say(gType == SOTA_POTA && chance(70) ? "73 e e" : "e e");
        return;
    }
    switch (gType) {
        case STANDARD:  overStandard(s); break;
        case CONTEST:   overContest(s);  break;
        case SOTA_POTA: overSotaPota(s); break;
    }
}

// ---- QSOs and runs ------------------------------------------------------------------------

void push(Step s) {
    if (gStepCount < MAX_STEPS)
        gSteps[gStepCount++] = s;
}

// A summit (gSota) or park reference for `s`, from its own country or region; false when it has none.
bool pickRef(Station& s) {
    return gSota ? QsoContent::pickSotaRef(s.place, s.ref, sizeof s.ref)
                 : QsoContent::pickPotaRef(s.place, s.ref, sizeof s.ref);
}

// Somebody new takes the frequency, for a run of QSOs.
void newOccupier() {
    if (gType == SOTA_POTA) {
        // An activator from a country with summits (or parks): the reference must fit its call.
        // Nearly every country has POTA parks; after a few draws without either, take a park.
        gSota = chance(50);
        for (int tries = 0; ; tries++) {
            newStation(gOcc, nullptr, gSota);
            if (pickRef(gOcc))
                break;
            if (tries == 8)
                gSota = false;
            if (tries == 40) {                                  // not reached with any Calls Region
                strcpy(gOcc.ref, "us-0001");
                break;
            }
        }
    } else
        newStation(gOcc, nullptr);
    gRunContestType = gContestType;
    switch (gType) {
        case STANDARD: {
            static const uint8_t runs[] = { 1, 2, 2, 3, 3, 4 };
            gStintLeft = runs[random((long) sizeof runs)];
            break;
        }
        case CONTEST:
            gStintLeft  = between(5, 15);
            gNextSerial = between(1, 400);                      // the contest has been going for a while
            break;
        case SOTA_POTA:
            gStintLeft = between(3, 8);
            gBusy = chance(50);
            gPrevQrz = false;
            if (gSota || chance(30))
                makePortable(gOcc.call, sizeof gOcc.call);
            break;
    }
    gStintStart = true;
}

void startQso() {
    if (gStintLeft == 0)
        newOccupier();
    else
        gStintStart = false;
    gLeaving = (gStintLeft == 1);
    gStintLeft--;

    if (gType == SOTA_POTA) {
        // A hunter who is out too (S2S/P2P) needs a summit / park of its own country.
        gChaserOut = chance(15);
        for (int tries = 0; ; tries++) {
            newStation(gCal, &gOcc, gChaserOut && gSota);
            if (!gChaserOut || pickRef(gCal))
                break;
            if (tries == 8) {
                gChaserOut = false;
                break;
            }
        }
    } else
        newStation(gCal, &gOcc);
    gCallerStep = chance(50) ? 1 : -1;
    static const char* const greetings[] = { "gm", "ga", "ge", "gd" };
    gGreeting = pick(greetings);
    gStepCount = gStepIdx = 0;
    pickRst(gRstOcc);
    pickRst(gRstCal);
    // Repeat requests come more often from the station that gives the weaker report (Willi, 2026-12-09).
    // gRstOcc is what the occupier makes of the caller's signal, gRstCal the other way round.
    const int copyOcc = copyWeight(gRstOcc), copyCal = copyWeight(gRstCal);
    gWhyOcc = whyRepeat(copyOcc);
    gWhyCal = whyRepeat(copyCal);
    gCalMiss = gOccMiss = gOwedOcc = gOwedCal = MISS_NONE;
    gRefGiven = gAskRef = false;

    switch (gType) {
        case STANDARD: {
            // Per QSO, with a 599 / 579 / 449 report (weight 1 / 2 / 3): the occupier asks for the caller's
            // call 4 / 8 / 12 %; the caller asks for the whole report 2.5 / 5 / 7.5 %, for one item of it
            // 5 / 10 / 15 %; the occupier for the caller's whole report 1.5 / 3 / 4.5 %, for one item
            // 4 / 8 / 12 % of the QSOs with an info round (it asks there).
            const bool info = chance(45);                       // a longer QSO
            gCalMiss = pickMiss(copyCal, 25, 50, true);
            gOccMiss = pickMiss(copyOcc, 15, 40, info);
            if (gOccMiss == MISS_ALL && itemOf(gCalMiss))       // a request inside a lost report is lost with it
                gCalMiss = MISS_NONE;
            if (gStintStart) { push(QRL); if (chance(30)) push(QRL); }
            push(CQ);
            if (chance(25)) push(CQ);                           // nobody answered the first one
            push(ANSWER);
            if (random(1000) < 40 * copyOcc) { push(S_CALLQ); push(S_CALL_RPT); }
            push(REPORT_OCC);
            if (gCalMiss == MISS_ALL) { push(S_AGNQ_CAL); push(S_RPT_OCC); }
            push(REPORT_CAL);
            if (gOccMiss == MISS_ALL) { push(S_AGNQ_OCC); push(S_RPT_CAL); }
            if (info) { push(INFO_OCC); push(INFO_CAL); }
            push(BYE_OCC); push(BYE_CAL); push(FINAL_OCC);
            if (chance(50)) push(EE_CAL);                       // the caller answers the occupier's e e (Willi)
            break;
        }
        case CONTEST:
            gOcc.serial = gNextSerial++;
            gCal.serial = between(1, 999);
            if (gStintStart) {
                if (chance(50)) push(QRL);
                push(CQ);
                if (chance(20)) push(CQ);
            } else if (chance(40))
                push(CQ);                                       // otherwise the next caller is already there
            push(C_CALL);
            if (chance(15)) { push(C_AGN); push(C_CALL_AGN); }
            push(C_EXCH_OCC);
            if (chance(6)) { push(C_NRQ_CAL); push(C_NR_OCC); } // the caller lost the number ...
            push(C_EXCH_CAL);
            if (chance(6)) { push(C_NRQ_OCC); push(C_NR_CAL); } // ... or the run station did
            push(C_TU);
            break;
        case SOTA_POTA:
            gAckOut    = gChaserOut && chance(50);
            gFinalQrz  = gBusy && !gLeaving && chance(70);
            if (gChaserOut)
                makePortable(gCal.call, sizeof gCal.call);
            if (gStintStart) { push(QRL); push(CQ); if (chance(25)) push(CQ); }
            else if (!gPrevQrz && chance(60)) push(CQ);         // after "tu qrz?" the next hunter is already there
            push(P_CALL);
            if (chance(gBusy ? 20 : 8)) { push(P_AGN); push(P_CALL_AGN); }
            push(P_REPORT_OCC);
            if (random(1000) < 50 * copyCal) { push(P_RST_Q); push(P_RST_RPT); }  // 5 / 10 / 15 % (was 8 %)
            push(P_REPORT_CAL); push(P_FINAL_OCC);
            if (!gFinalQrz && chance(50)) push(EE_CAL);         // the hunter's "73 e e" (Willi: half the time)
            gPrevQrz = gFinalQrz;
            break;
    }
}

// The silence before over `idx` of the current QSO, in ms - on top of the word space the
// generator keeps anyway.
uint16_t pauseBefore(uint8_t idx) {
    if (idx == 0) {
        if (gBandStart)  return between(500, 1000);
        if (gStintStart) return between(3000, 6000);            // the frequency was free for a moment
        switch (gType) {
            case CONTEST:   return between(150, 600);
            case SOTA_POTA: return between(500, 1500);
            default:        return between(1500, 3000);
        }
    }
    const Step prev = gSteps[idx - 1], cur = gSteps[idx];
    if (prev == QRL)               return between(1500, 3000);  // listening: is the frequency in use?
    if (prev == CQ && cur == CQ)   return between(2500, 4000);  // nobody came back
    switch (gType) {
        case CONTEST:   return between(150, 500);
        case SOTA_POTA: return between(300, 900);
        default:        return between(600, 1500);
    }
}

}  // namespace

// ---- interface ----------------------------------------------------------------------------

void begin(Type type) {
    gType = type;
    gStintLeft = 0;
    gStepCount = gStepIdx = 0;
    gOverLen = gOverPos = 0;
    gOver[0] = '\0';
    gBandStart = true;
    gLastWasWord = gQsoEnded = false;
    gResumePause = 0;
}

void setContestType(uint8_t contestType) {
    gContestType = contestType ? 1 : 0;
}

Item next(char* word, size_t cap, uint16_t& pauseMs, int8_t& pitchStep, bool& overStart) {
    overStart = false;
    pitchStep = 0;
    word[0] = '\0';
    if (gResumePause) {
        pauseMs = gResumePause;
        gResumePause = 0;
        return PAUSE;
    }
    if (gOverPos >= gOverLen) {                                 // on to the next over, after the silence before it
        if (gStepIdx >= gStepCount)
            startQso();
        pauseMs = pauseBefore(gStepIdx);
        buildOver(gSteps[gStepIdx++]);
        gBandStart = false;
        gLastWasWord = gQsoEnded = false;
        return PAUSE;
    }
    overStart = (gOverPos == 0);
    size_t end = gOverPos;
    while (end < gOverLen && gOver[end] != ' ')
        end++;
    size_t n = end - gOverPos;
    if (n >= cap) n = cap - 1;
    memcpy(word, gOver + gOverPos, n);
    word[n] = '\0';
    gOverPos = end < gOverLen ? end + 1 : gOverLen;
    pitchStep = gOverByCaller ? gCallerStep : 0;
    gLastWasWord = true;
    gQsoEnded = gOverPos >= gOverLen && gStepIdx >= gStepCount;
    return WORD;
}

bool qsoEnded() {
    return gQsoEnded;
}

void rewindOver() {
    if (!gLastWasWord)
        return;                                                 // paused between overs: nothing was cut off
    gOverPos = 0;
    gLastWasWord = gQsoEnded = false;
    gResumePause = 700;
}

void settle() {
    gLastWasWord = false;
}

}  // namespace MorseQsoGen
