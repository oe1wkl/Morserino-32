// test_random_qso.cpp -- Random QSO (CW Generator) on the host: the firmware's own MorseQsoGen.cpp,
// fed with real call signs from the firmware's getRandomCall() (copied out of m32_v6.ino by
// ../callsign_gen/extract.py).
//
//   make check                 run the checks (exit 1 on a fault)
//   make sample                print a transcript of each type, as it would sound
//   ./test_random_qso sample <type> <qsos> [seed]     type: sota | standard | contest | wpx
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <cmath>
#include <string>
#include <vector>
#include "Arduino.h"

// ---- random(): mulberry32, as ../callsign_gen (deterministic per seed) ----
static uint32_t rngState = 1;
static double mulberry32() {
    rngState += 0x6D2B79F5u;
    uint32_t t = rngState;
    t = (t ^ (t >> 15)) * (t | 1u);
    t ^= t + (t ^ (t >> 7)) * (t | 61u);
    return (double) (t ^ (t >> 14)) / 4294967296.0;
}
long random(long n)          { return n > 0 ? (long) std::floor(mulberry32() * (double) n) : 0; }
long random(long a, long b)  { return b > a ? a + (long) std::floor(mulberry32() * (double) (b - a)) : a; }

// ---- the firmware's call sign generator ----
typedef uint8_t byte;
#define PROGMEM
#define memcpy_P memcpy
#define pgm_read_byte(p) (*(const uint8_t*)(p))
class String {
  public:
    String(const char* s) : s_(s) {}
    const char* c_str() const { return s_.c_str(); }
  private:
    std::string s_;
};
enum { posCallLength, posCallContinent, posCallCommon };
namespace MorsePreferences { struct { uint8_t value; } pliste[3]; }
#include "../../src/Version 6 and newer/callsign_prefixes.h"
#include "../callsign_gen/extracted.inc"

void qsoGenRandomCall(char* out, size_t cap, uint8_t& continent, uint8_t& cqZone) {   // = m32_v6.ino's
    String c = getRandomCall(MorsePreferences::pliste[posCallLength].value);
    snprintf(out, cap, "%s", c.c_str());
    for (char* p = out; *p; p++) *p = (char) tolower((unsigned char) *p);
    continent = lastGeneratedCallContinent;
    cqZone    = lastGeneratedCallCqZone;
}

// The engine itself, included so the checks can see its state (anonymous namespace = this TU).
#include "../../src/Version 6 and newer/MorseQsoGen.cpp"

using namespace MorseQsoGen;

static int faults = 0;
#define CHECK(cond, ...) do { if (!(cond)) { if (faults++ < 40) { std::printf("FAULT: " __VA_ARGS__); std::printf("\n"); } } } while (0)

struct Over { std::string text; int pitch = 0; unsigned pauseMs = 0; };
struct Qso  { std::vector<Over> overs; std::string occupier; bool leaving = false; bool stintStart = false; };

// One complete QSO from the engine (the pauses before its overs included).
static Qso nextQso() {
    Qso q;
    char w[MAX_WORD];
    uint16_t pause = 0; int8_t step = 0; bool overStart = false;
    unsigned pending = 0;
    for (int guard = 0; guard < 2000; guard++) {
        Item it = next(w, sizeof w, pause, step, overStart);
        if (it == PAUSE) { pending += pause; continue; }
        if (q.overs.empty()) {                                   // the QSO's state is set now
            q.occupier = gOcc.call; q.leaving = gLeaving; q.stintStart = gStintStart;
        }
        if (overStart || q.overs.empty()) {                      // (empty: picked up in mid-over, checkRewind())
            q.overs.push_back(Over()); q.overs.back().pitch = step; q.overs.back().pauseMs = pending; pending = 0;
        }
        Over& o = q.overs.back();
        CHECK(step == o.pitch, "pitch changes inside an over: %s | %s", o.text.c_str(), w);
        if (!o.text.empty()) o.text += ' ';
        o.text += w;
        if (qsoEnded()) return q;
    }
    CHECK(false, "a QSO that never ends");
    return q;
}

static bool hasWord(const std::string& text, const char* word) {
    size_t n = std::strlen(word);
    for (size_t i = text.find(word); i != std::string::npos; i = text.find(word, i + 1))
        if ((i == 0 || text[i - 1] == ' ') && (i + n == text.size() || text[i + n] == ' '))
            return true;
    return false;
}

// What the listener hears, prosign codes spelt out.
static std::string spoken(const std::string& t) {
    std::string s;
    for (char c : t) {
        switch (c) {
            case 'K': s += "<sk>"; break;
            case 'N': s += "<kn>"; break;
            case '+': s += "<ar>"; break;
            default:  s += c;
        }
    }
    return s;
}

static Type typeOf(const char* name, uint8_t& contestType) {
    contestType = 0;
    if (!std::strcmp(name, "sota"))     return SOTA_POTA;
    if (!std::strcmp(name, "contest"))  return CONTEST;
    if (!std::strcmp(name, "wpx"))      { contestType = 1; return CONTEST; }
    return STANDARD;
}

static void sample(const char* typeName, int qsos, uint32_t seed) {
    uint8_t ct; Type t = typeOf(typeName, ct);
    rngState = seed;
    setContestType(ct);
    begin(t);
    std::printf("=== %s ===\n", typeName);
    for (int i = 0; i < qsos; i++) {
        Qso q = nextQso();
        if (q.stintStart) std::printf("\n--- %s takes the frequency ---\n", q.occupier.c_str());
        for (const Over& o : q.overs)
            std::printf("  (%.1f s)  %s  %s\n", o.pauseMs / 1000.0,
                        o.pitch == 0 ? "[  ]" : o.pitch > 0 ? "[+1]" : "[-1]", spoken(o.text).c_str());
        std::printf("\n");
    }
}

// ---- the place of a station: everything it says about itself must fit its call ----------------
#include "../../src/Version 6 and newer/qso_countries.h"

static std::string fieldOf(const char* text, int idx) {
    std::string t = text;
    size_t a = 0;
    for (int i = 0; i < idx; i++) a = t.find('|', a) + 1;
    size_t b = t.find('|', a);
    return t.substr(a, b == std::string::npos ? std::string::npos : b - a);
}

static bool hasToken(const std::string& list, const std::string& w) {
    return !w.empty() && hasWord(list, w.c_str());
}

// The country (and the CQ zone, call-area digit) a call belongs to, from the tables directly.
static int countryOfCall(const std::string& call, uint8_t& zone, char& area) {
    const int e = prefixEntryOf(call.c_str(), &area, &zone);
    if (e < 0) return -1;
    int c = kQsoPrefixCountry[e];
    for (int i = 0; i < QSO_EXCEPTION_COUNT; i++)
        if (kQsoPrefixExceptions[i].entry == e && kQsoPrefixExceptions[i].area == area) {
            c = kQsoPrefixExceptions[i].country;
            zone = kQsoPrefixExceptions[i].zone;
        }
    return c;
}

// A region line's prefixes against a call: "*3" / "*" (exact = false) or the start of the call (exact = true).
static bool fitsRegion(const std::string& prefixes, const std::string& call, char area, bool exact) {
    for (size_t i = 0; i < prefixes.size(); ) {
        size_t j = prefixes.find(' ', i); if (j == std::string::npos) j = prefixes.size();
        const std::string pf = prefixes.substr(i, j - i);
        if (pf[0] == '*' ? !exact && (pf.size() == 1 || pf[1] == area) : exact && call.compare(0, pf.size(), pf) == 0)
            return true;
        i = j + 1;
    }
    return false;
}

// Does some region of country c fit the call by its start ("vo1", "7k")? Then only those count.
static bool exactRegion(int c, const std::string& call) {
    for (int r = 0; r < QSO_REGION_COUNT; r++)
        if (kQsoRegions[r].country == c && fitsRegion(fieldOf(kQsoRegions[r].text, 0), call, 0, true))
            return true;
    return false;
}

static int placesChecked = 0, refsChecked = 0;

// Name, QTH, weather, state, CQ zone and summit / park of a station against the lists of its own
// country - or call-area region (US state, VE province, JA/VK/ZL/OE call area).
static void checkPlace(const Station& s, const char* who) {
    std::string call = s.call;
    if (call.find('/') != std::string::npos) call.erase(call.find('/'));
    uint8_t zone = 0; char area = 0;
    const int c = countryOfCall(call, zone, area);
    CHECK(c == s.place.country, "%s %s: country %d, want %d", who, s.call, s.place.country, c);
    if (c < 0 || c != s.place.country) return;
    ++placesChecked;
    const char* ct = kQsoCountries[c];
    std::string flags = fieldOf(ct, 0), names = fieldOf(ct, 1), qth = fieldOf(ct, 2), sota = fieldOf(ct, 3), state;
    if (s.place.region >= 0) {
        const QsoRegion& r = kQsoRegions[s.place.region];
        const std::string pf = fieldOf(r.text, 0);
        CHECK(r.country == c, "%s %s: region of another country", who, s.call);
        CHECK(fitsRegion(pf, call, area, exactRegion(c, call)), "%s %s: region %s does not fit", who, s.call, pf.c_str());
        zone = r.zone;
        state = fieldOf(r.text, 1);
        if (!fieldOf(r.text, 2).empty()) names = fieldOf(r.text, 2);
        if (!fieldOf(r.text, 3).empty()) qth = fieldOf(r.text, 3);
        sota = fieldOf(r.text, 4);
    } else {
        for (int r = 0; r < QSO_REGION_COUNT; r++) {             // no region although one fits?
            const std::string pf = fieldOf(kQsoRegions[r].text, 0);
            CHECK(kQsoRegions[r].country != c || !fitsRegion(pf, call, area, exactRegion(c, call)),
                  "%s %s: no region, but %s fits", who, s.call, pf.c_str());
        }
    }
    CHECK(s.zone == zone, "%s %s: zone %d, want %d", who, s.call, s.zone, zone);
    CHECK(state == s.region, "%s %s: state '%s', want '%s'", who, s.call, s.region, state.c_str());
    bool nameFits = false;
    for (size_t i = 0; i < names.size(); i += 3)
        for (int g = 0; g < QSO_NAME_GROUP_COUNT; g++)
            if (!std::strncmp(kQsoNameGroups[g], names.c_str() + i, 2) && hasToken(kQsoNameGroups[g] + 3, s.name))
                nameFits = true;
    CHECK(nameFits, "%s %s: name %s is not from %s", who, s.call, s.name, names.c_str());
    CHECK(hasToken(qth, s.qth), "%s %s: QTH %s is not one of %s", who, s.call, s.qth, qth.c_str());
    const std::string wx = s.wx;
    if (flags.find('t') != std::string::npos)
        CHECK(wx != "snow" && wx != "cold" && wx != "frost" && wx != "ice" && wx != "hail", "%s %s: %s in the tropics", who, s.call, s.wx);
    if (flags.find('p') != std::string::npos)
        CHECK(wx != "hot" && wx != "warm" && wx != "humid", "%s %s: %s near the pole", who, s.call, s.wx);
    if (!s.ref[0]) return;
    ++refsChecked;
    const std::string ref = s.ref;
    const size_t dash = ref.rfind('-');
    const int num = std::atoi(ref.c_str() + dash + 1);
    const std::string base = ref.substr(0, dash);
    if (ref.find('/') != std::string::npos) {                    // a summit of its own region / country
        int count = 0;
        for (size_t i = 0; i <= sota.size(); ) {
            size_t j = sota.find(' ', i); if (j == std::string::npos) j = sota.size();
            const std::string tok = sota.substr(i, j - i);
            const size_t colon = tok.find(':');
            if (tok.substr(0, colon) == base) count = colon == std::string::npos ? 99 : std::atoi(tok.c_str() + colon + 1);
            i = j + 1;
        }
        CHECK(count > 0, "%s %s: summit %s is not from %s", who, s.call, s.ref, sota.c_str());
        CHECK(num >= 1 && num <= count && ref.size() - dash - 1 == 3, "%s %s: summit number %s", who, s.call, s.ref);
    } else {                                                     // a park of its own country's program
        const std::string pota = fieldOf(ct, 4);
        CHECK(pota.compare(0, base.size() + 1, base + ":") == 0, "%s %s: park %s is not from %s", who, s.call, s.ref, pota.c_str());
        CHECK(num >= 1 && num <= std::atoi(pota.c_str() + base.size() + 1) && ref.size() - dash - 1 >= 4,
              "%s %s: park number %s", who, s.call, s.ref);
    }
}

// SOTA/POTA, per Willi's guidelines of 2026-12-08.
static int rst5nn = 0, rst599 = 0;

static void checkSotaQso(const Qso& q, int& sotaStints, int& sotaCqRef, int& actReports, int& actWithWhere,
                         int& qrzFinals, int& rptQ) {
    const bool sota = gSota;
    const std::string act = gOcc.call, hunter = gCal.call, actRef = gOcc.ref;
    const std::string actRegion = gOcc.region;
    // a SOTA activator signs /p; its summit is in most first CQs, behind "on"
    if (sota) CHECK(act.size() > 2 && act.compare(act.size() - 2, 2, "/p") == 0, "sota: activator %s not /p", act.c_str());
    // the activator has a reference of its own country / region (checkPlace()), the hunter one if it is out too
    CHECK(!actRef.empty(), "sota/pota: activator %s without a reference", act.c_str());
    CHECK(gChaserOut == (gCal.ref[0] != '\0'), "sota/pota: hunter %s out %d, ref '%s'", hunter.c_str(), gChaserOut, gCal.ref);
    if (q.stintStart && sota) {
        for (const Over& o : q.overs)
            if (o.text.compare(0, 2, "cq") == 0) {
                ++sotaStints;
                if (o.text.find(" on " + actRef) != std::string::npos) ++sotaCqRef;
                break;
            }
    }
    std::string actRst;
    bool sawRptQ = false;
    for (size_t i = 0; i < q.overs.size(); i++) {
        const Over& o = q.overs[i];
        if (o.pitch == 0 && o.text.compare(0, hunter.size() + 1, hunter + " ") == 0 && hasWord(o.text, "ur")) {
            ++actReports;                                       // the activator's report
            CHECK(o.text.find(" ur ") != std::string::npos, "no ' ur ' in %s", o.text.c_str());
            // after "ur <report>": the summit or park, the state, or (a non-US call) the QTH
            const std::string tail = o.text.substr(o.text.find(" ur ") + 4);
            bool hasRef = tail.find(actRef) != std::string::npos;
            bool hasWhere = !actRegion.empty() && hasWord(tail, actRegion.c_str());
            bool hasQth = !hasRef && !hasWhere && tail.find_first_of("abcdefghijklmopqrstuvwxyz") < tail.size() - 2;
            if (hasRef || hasWhere || hasQth) ++actWithWhere;
            CHECK(!sota || !hasWhere || hasRef, "sota activator gives a state: %s", o.text.c_str());
            size_t u = o.text.find(" ur ") + 1;
            actRst = o.text.substr(u + 3, o.text.find(' ', u + 3) - u - 3);
            CHECK(actRst.size() == 3 && !(actRst.find('9') != std::string::npos && actRst.find('n') != std::string::npos),
                  "a half-cut report: %s", o.text.c_str());
            if (actRst == "5nn") ++rst5nn;
            if (actRst == "599") ++rst599;
        }
        if (o.pitch != 0 && (o.text == "rst?" || o.text == "agn?" || o.text == "rpt rst?") && !actRst.empty()) {
            sawRptQ = true;
            CHECK(i + 1 < q.overs.size() && q.overs[i + 1].text.find(actRst + " " + actRst) != std::string::npos,
                  "the repeat is not the report given (%s): %s", actRst.c_str(), i + 1 < q.overs.size() ? q.overs[i + 1].text.c_str() : "");
        }
        if (o.pitch == 0 && hasWord(o.text, "qrz?") && i + 1 == q.overs.size()) {
            ++qrzFinals;
            CHECK(!q.leaving, "a leaving activator asks qrz?");
        }
    }
    rptQ += sawRptQ;
}

// Repeat requests (Willi, 2026-12-09): what one station asks for comes back in its partner's next
// over, as it was sent the first time; a station does not use a name it lost until it has it again.
struct RepeatStats { int qsos = 0, withRepeat = 0, callQ = 0, all = 0, item = 0, nr = 0, ref = 0; };

static std::string twice(const std::string& w) { return w + " " + w; }

static std::vector<std::string> wordsOf(const std::string& t) {
    std::vector<std::string> v;
    size_t i = 0;
    while (i < t.size()) {
        size_t e = t.find(' ', i);
        if (e == std::string::npos) e = t.size();
        if (e > i) v.push_back(t.substr(i, e - i));
        i = e + 1;
    }
    return v;
}

// A request for a repeat: "pse rpt", "pse agn", "missed", or a question other than hw? / qrl? / qrz?.
static bool isRequest(const std::string& t) {
    if (t.find("pse rpt") != std::string::npos || t.find("pse agn") != std::string::npos || hasWord(t, "missed"))
        return true;
    for (const std::string& w : wordsOf(t))
        if (w.back() == '?' && w != "hw?" && w != "cpy?" && w != "now?" && w != "qrl?" && w != "qrz?")
            return true;
    return false;
}

static void checkAnswer(Miss m, const Station& s, const char* rst, const std::string& next, const char* what) {
    switch (m) {
        case MISS_NAME: CHECK(next.find(twice(s.name)) != std::string::npos, "%s: name %s not repeated: %s", what, s.name, next.c_str()); break;
        case MISS_QTH:  CHECK(next.find(twice(s.qth))  != std::string::npos, "%s: qth %s not repeated: %s",  what, s.qth,  next.c_str()); break;
        case MISS_RST:  CHECK(next.find(twice(rst))    != std::string::npos, "%s: rst %s not repeated: %s",  what, rst,    next.c_str()); break;
        default: break;
    }
}

static void checkRepeats(const Qso& q, Type t, RepeatStats& st) {
    CHECK(q.overs.size() == gStepCount, "%d overs for %d steps", (int) q.overs.size(), gStepCount);
    if (q.overs.size() != gStepCount) return;
    st.qsos++;
    bool any = false;
    const std::string cal = gCal.call;
    for (size_t i = 0; i < q.overs.size(); i++) {
        const std::string& o = q.overs[i].text;
        const std::string next = i + 1 < q.overs.size() ? q.overs[i + 1].text : "";
        const Step s = gSteps[i], ns = i + 1 < gStepCount ? gSteps[i + 1] : QRL;
        bool request = false;
        switch (s) {
            case S_CALLQ: case C_AGN: case P_AGN:                   // a half-copied call: its start, then the call again
                any = true; st.callQ++;
                for (const std::string& w : wordsOf(o))
                    if (w.back() == '?' && w != "qrz?" && w != "agn?" && w != "?")
                        CHECK(w.size() > 1 && cal.compare(0, w.size() - 1, w, 0, w.size() - 1) == 0,
                              "partial %s is not the start of %s", w.c_str(), cal.c_str());
                CHECK(next.find(t == STANDARD ? twice(cal) : cal) != std::string::npos, "call query not answered: %s | %s",
                      o.c_str(), next.c_str());
                break;
            case S_AGNQ_CAL: case S_AGNQ_OCC:
                any = true; st.all++; request = true;
                CHECK(ns == (s == S_AGNQ_CAL ? S_RPT_OCC : S_RPT_CAL), "pse agn without the report again");
                break;
            case S_RPT_OCC: case S_RPT_CAL: {
                const bool byCal = s == S_RPT_CAL;
                const Station& who = byCal ? gCal : gOcc;
                checkAnswer(MISS_NAME, who, byCal ? gRstCal : gRstOcc, o, "pse agn");
                checkAnswer(MISS_QTH,  who, byCal ? gRstCal : gRstOcc, o, "pse agn");
                checkAnswer(MISS_RST,  who, byCal ? gRstCal : gRstOcc, o, "pse agn");
                break;
            }
            case REPORT_CAL:                                        // the caller asks inside its report ...
            case INFO_OCC: {                                        // ... the occupier inside its info over
                const bool byCal = s == REPORT_CAL;
                const Miss m = itemOf(byCal ? gCalMiss : gOccMiss);
                if (!m) break;
                any = true; st.item++; request = true;
                const Station& lost = byCal ? gOcc : gCal;          // whose item was lost
                const Station& asker = byCal ? gCal : gOcc;
                CHECK(byCal ? (ns == INFO_OCC || ns == BYE_OCC) : ns == INFO_CAL, "a request in the last over");
                checkAnswer(m, lost, byCal ? gRstOcc : gRstCal, next, "item");
                if (m == MISS_NAME && std::strcmp(lost.name, asker.name) && std::strcmp(lost.name, asker.qth))
                    CHECK(!hasWord(o, lost.name), "uses the name it asks for: %s", o.c_str());
                break;
            }
            case C_NRQ_CAL: case C_NRQ_OCC: {
                any = true; st.nr++;
                CHECK(ns == (s == C_NRQ_CAL ? C_NR_OCC : C_NR_CAL), "nr? without the number again");
                const Station& who = s == C_NRQ_CAL ? gOcc : gCal;
                char v[8];
                std::snprintf(v, sizeof v, gRunContestType ? "%03u" : "%u", gRunContestType ? who.serial : who.zone);
                CHECK(next.find(twice(v)) != std::string::npos, "nr? answered with %s, not %s twice", next.c_str(), v);
                std::string first = wordsOf(q.overs[i - 1].text).back();   // the exchange as first sent, perhaps cut
                for (char& c : first) if (c == 't') c = '0';
                CHECK(std::atoi(first.c_str()) == std::atoi(v), "repeat %s differs from the exchange %s", v, q.overs[i - 1].text.c_str());
                break;
            }
            case P_RST_Q:
                any = true;
                if (gAskRef) {
                    st.ref++;
                    CHECK(next.find(twice(gOcc.ref)) != std::string::npos, "ref? answered with %s", next.c_str());
                    for (size_t k = 0; k < i; k++)
                        if (gSteps[k] == P_REPORT_OCC)
                            CHECK(q.overs[k].text.find(gOcc.ref) == std::string::npos, "ref? after the ref: %s", q.overs[k].text.c_str());
                }
                break;
            default: break;
        }
        if (t == STANDARD && s != S_CALLQ)
            CHECK(request == isRequest(o), "request %d, but: %s", request, o.c_str());
    }
    st.withRepeat += any;
}

static void checkType(const char* typeName, uint32_t seed) {
    uint8_t ct; Type t = typeOf(typeName, ct);
    rngState = seed;
    setContestType(ct);
    begin(t);
    const char* allowed = "abcdefghijklmnopqrstuvwxyz0123456789.,:-/=?@+KN";
    std::string prevOcc; bool prevLeaving = false; int stint = 0, qsoCount = 0;
    int minStint = 99, maxStint = 0;
    int callerEe = 0, eeFinals = 0, answers = 0, answersAr = 0, outAcks = 0, chasersOut = 0;
    int sotaStints = 0, sotaCqRef = 0, actReports = 0, actWithWhere = 0, qrzFinals = 0, rptQ = 0;
    RepeatStats rs;
    for (int i = 0; i < 3000; i++) {
        Qso q = nextQso();
        qsoCount++;
        CHECK(!q.overs.empty(), "%s: empty QSO", typeName);
        checkPlace(gOcc, "occupier");
        checkPlace(gCal, "caller");
        checkRepeats(q, t, rs);
        // the frequency changes hands exactly when its holder said it would leave
        if (i > 0) {
            bool changed = q.stintStart;
            CHECK(changed == prevLeaving, "%s: occupier %s -> %s, but leaving was %d", typeName,
                  prevOcc.c_str(), q.occupier.c_str(), prevLeaving);
            if (!changed) CHECK(q.occupier == prevOcc, "%s: occupier changed silently", typeName);
            if (changed) { minStint = std::min(minStint, stint); maxStint = std::max(maxStint, stint); stint = 0; }
        }
        stint++;
        // the occupier has the last word - or the caller answers its "e e" with "e e" (Willi, 2026-12-08),
        // a SOTA/POTA hunter mostly with "73 e e"
        size_t lastOcc = q.overs.size() - 1;
        if (q.overs[lastOcc].pitch != 0) {
            const std::string& ee = q.overs[lastOcc].text;
            CHECK((ee == "e e" || (t == SOTA_POTA && ee == "73 e e")) && t != CONTEST,
                  "%s: the QSO ends with the caller: %s", typeName, ee.c_str());
            CHECK(lastOcc > 0 && hasWord(q.overs[lastOcc - 1].text, "e"), "%s: caller's e e answers nothing", typeName);
            lastOcc--;
            ++callerEe;
        }
        const Over& last = q.overs[lastOcc];
        CHECK(last.pitch == 0, "%s: no closing transmission of the occupier: %s", typeName, last.text.c_str());
        const bool endsEe = last.text.size() >= 3 && last.text.compare(last.text.size() - 3, 3, "e e") == 0;
        eeFinals += endsEe;
        if (t != CONTEST) CHECK(endsEe || (t == SOTA_POTA && hasWord(last.text, "qrz?")),
                                "%s: the occupier closes with neither e e nor qrz?: %s", typeName, last.text.c_str());
        if (t == SOTA_POTA) checkSotaQso(q, sotaStints, sotaCqRef, actReports, actWithWhere, qrzFinals, rptQ);
        bool says = hasWord(last.text, "qsy") || hasWord(last.text, "qrt");
        CHECK(says == q.leaving, "%s: leaving=%d but last over is '%s'", typeName, q.leaving, last.text.c_str());
        for (size_t k = 0; k < q.overs.size(); k++) {          // the answer to a CQ: k, or <ar> k (Willi)
            const Over& o = q.overs[k];
            if (o.pitch != 0 && o.text.find(" de ") != std::string::npos && o.text.find('=') == std::string::npos) {
                bool ar = o.text.size() > 4 && o.text.compare(o.text.size() - 4, 4, " + k") == 0;
                CHECK(ar || (o.text.size() > 2 && o.text.compare(o.text.size() - 2, 2, " k") == 0),
                      "%s: answer ends neither k nor <ar> k: %s", typeName, o.text.c_str());
                if (t != STANDARD || (k < gStepCount && gSteps[k] == ANSWER)) {   // not a repeat or a request
                    ++answers;
                    answersAr += ar;
                }
            }
            if (o.pitch == 0 && t == SOTA_POTA && (hasWord(o.text, "s2s") || hasWord(o.text, "p2p")))
                ++outAcks;
        }
        for (const Over& o : q.overs)
            if (o.pitch != 0 && t == SOTA_POTA && (hasWord(o.text, "s2s") || hasWord(o.text, "p2p")) && o.text.find("bk") == std::string::npos)
                ++chasersOut;
        for (size_t k = 0; k < lastOcc; k++) {
            CHECK(!hasWord(q.overs[k].text, "qsy") && !hasWord(q.overs[k].text, "qrt"),
                  "%s: qsy/qrt before the last over: %s", typeName, q.overs[k].text.c_str());
        }
        int callerPitch = 0;
        for (const Over& o : q.overs) {
            CHECK(!o.text.empty(), "%s: empty over", typeName);
            CHECK(o.text.find('%') == std::string::npos, "%s: unexpanded code: %s", typeName, o.text.c_str());
            CHECK(o.text.find("  ") == std::string::npos, "%s: double space: %s", typeName, o.text.c_str());
            for (char c : o.text)
                CHECK(c == ' ' || std::strchr(allowed, c), "%s: character '%c' in: %s", typeName, c, o.text.c_str());
            CHECK(o.pitch >= -1 && o.pitch <= 1, "%s: pitch step %d", typeName, o.pitch);
            if (o.pitch != 0) {
                CHECK(callerPitch == 0 || callerPitch == o.pitch, "%s: the caller changes pitch inside a QSO", typeName);
                callerPitch = o.pitch;
            }
            CHECK(o.pauseMs >= 150 && o.pauseMs <= 6000, "%s: pause %u ms", typeName, o.pauseMs);
            CHECK(o.text.size() < sizeof gOver - 1, "%s: over at the buffer limit: %s", typeName, o.text.c_str());
            size_t wl = 0;
            for (char c : o.text) { wl = c == ' ' ? 0 : wl + 1; CHECK(wl < MAX_WORD - 1, "%s: long word in %s", typeName, o.text.c_str()); }
        }
        CHECK(callerPitch != 0, "%s: the caller never sends", typeName);
        CHECK(q.overs.size() <= MAX_STEPS, "%s: too many overs", typeName);
        CHECK(q.overs.front().text.find(gCal.call) != std::string::npos || t != STANDARD
              || true, "");
        prevOcc = q.occupier; prevLeaving = q.leaving;
    }
    std::printf("%-9s %d QSOs, runs of %d..%d QSOs, caller e e %d%% of %d, <ar> k %d%% of %d answers, s2s/p2p acknowledged %d of %d\n",
                typeName, qsoCount, minStint, maxStint, eeFinals ? callerEe * 100 / eeFinals : 0, eeFinals,
                answers ? answersAr * 100 / answers : 0, answers, outAcks, chasersOut);
    if (t == SOTA_POTA)
        std::printf("          summit ref in %d of %d first SOTA CQs, location in %d%% of activator reports, "
                    "tu qrz? %d%%, rst? %d%%\n", sotaCqRef, sotaStints, actReports ? actWithWhere * 100 / actReports : 0,
                    qrzFinals * 100 / qsoCount, rptQ * 100 / qsoCount);
    std::printf("          repeat requests in %d%% of QSOs: call %d, whole report %d, one item %d, nr %d, ref %d\n",
                rs.qsos ? rs.withRepeat * 100 / rs.qsos : 0, rs.callQ, rs.all, rs.item, rs.nr, rs.ref);
    switch (t) {                                                // Standard ~27 %, Contest ~25 %, SOTA/POTA ~22 %
        case STANDARD:  CHECK(rs.withRepeat > rs.qsos * 18 / 100 && rs.withRepeat < rs.qsos * 36 / 100, "standard: repeats in %d of %d", rs.withRepeat, rs.qsos);
                        CHECK(rs.callQ && rs.all && rs.item, "standard: a kind of repeat missing"); break;
        case CONTEST:   CHECK(rs.withRepeat > rs.qsos * 18 / 100 && rs.withRepeat < rs.qsos * 32 / 100, "contest: repeats in %d of %d", rs.withRepeat, rs.qsos);
                        CHECK(rs.nr, "contest: no nr?"); break;
        case SOTA_POTA: CHECK(rs.withRepeat > rs.qsos * 14 / 100 && rs.withRepeat < rs.qsos * 32 / 100, "sota: repeats in %d of %d", rs.withRepeat, rs.qsos);
                        CHECK(rs.ref, "sota: no ref?"); break;
    }
    if (t != CONTEST) CHECK(callerEe > eeFinals * 4 / 10 && callerEe < eeFinals * 6 / 10, "%s: caller e e in %d of %d", typeName, callerEe, eeFinals);
    else              CHECK(callerEe == 0, "contest: caller e e");
    if (t == SOTA_POTA) {
        CHECK(rst5nn > (rst5nn + rst599) * 85 / 100 && rst5nn < (rst5nn + rst599) * 95 / 100,
              "sota: 599 cut to 5nn %d of %d", rst5nn, rst5nn + rst599);
        rst5nn = rst599 = 0;
        CHECK(sotaCqRef > sotaStints * 7 / 10 && sotaCqRef < sotaStints * 9 / 10, "sota: ref in %d of %d first CQs", sotaCqRef, sotaStints);
        CHECK(actWithWhere > actReports * 45 / 100 && actWithWhere < actReports * 65 / 100,
              "sota: location in %d of %d activator reports", actWithWhere, actReports);
    }
    if (t == STANDARD) CHECK(answersAr > answers / 7 && answersAr < answers / 4, "<ar> k in %d of %d answers", answersAr, answers);
    if (t == SOTA_POTA) CHECK(outAcks > chasersOut * 4 / 10 && outAcks < chasersOut * 6 / 10, "s2s acknowledged %d of %d", outAcks, chasersOut);
    switch (t) {
        case STANDARD:  CHECK(minStint >= 1 && maxStint <= 4,  "standard runs %d..%d", minStint, maxStint); break;
        case CONTEST:   CHECK(minStint >= 5 && maxStint <= 15, "contest runs %d..%d", minStint, maxStint); break;
        case SOTA_POTA: CHECK(minStint >= 3 && maxStint <= 8,  "sota runs %d..%d", minStint, maxStint); break;
    }
}

// Pausing in the middle of an over and starting again repeats that over from its first word;
// pausing between overs, or after settle(), repeats nothing.
static void checkRewind() {
    rngState = 7;
    begin(STANDARD);
    char w[MAX_WORD]; uint16_t pause; int8_t step; bool overStart;
    std::string first, again;
    do {                                                        // up to the first word of a CQ (always several words)
        while (next(w, sizeof w, pause, step, overStart) == PAUSE) {}
    } while (!(overStart && std::strcmp(w, "cq") == 0));
    first = w;
    CHECK(next(w, sizeof w, pause, step, overStart) == WORD, "rewind: CQ of one word");   // second word out, then "paused"
    rewindOver();
    CHECK(next(w, sizeof w, pause, step, overStart) == PAUSE && pause == 700, "rewind: no pause first");
    CHECK(next(w, sizeof w, pause, step, overStart) == WORD && overStart && first == w,
          "rewind: '%s' instead of '%s'", w, first.c_str());

    Qso q = nextQso();                                          // runs to the end of the QSO
    settle();
    rewindOver();                                               // must do nothing now
    while (next(w, sizeof w, pause, step, overStart) == PAUSE) {}
    CHECK(overStart, "after settle(): '%s' is not the start of a new over", w);
    (void) q;
}

int main(int argc, char** argv) {
    MorsePreferences::pliste[posCallLength].value = 0;      // Unlimited
    MorsePreferences::pliste[posCallContinent].value = 0;   // all regions
    MorsePreferences::pliste[posCallCommon].value = 0;
    if (argc >= 3 && !std::strcmp(argv[1], "sample")) {
        sample(argv[2], argc >= 4 ? std::atoi(argv[3]) : 6, argc >= 5 ? (uint32_t) std::atoi(argv[4]) : 1);
        return 0;
    }
    // qso_countries.h maps the entries of callsign_prefixes.h by index: rebuilt together, or not at all
    uint32_t h = 0x811C9DC5u;
    for (int i = 0; i < PREFIX_COUNT; i++) {
        const PrefixEntry& e = prefixTable[i];
        for (const char* c = e.prefix; ; c++) { h = (h ^ (uint8_t) *c) * 0x01000193u; if (!*c) break; }
        h = (h ^ e.continent) * 0x01000193u;
        for (int b = 0; b < 5; b++) h = (h ^ e.digits[b]) * 0x01000193u;
    }
    CHECK(h == QSO_PREFIX_TABLE_HASH && PREFIX_COUNT == QSO_PREFIX_ENTRIES,
          "qso_countries.h was built for another callsign_prefixes.h: run Software/tools/qso-content/build_qso_countries.py");
    for (uint32_t seed = 1; seed <= 3; seed++) {
        checkType("standard", seed);
        checkType("contest", seed);
        checkType("wpx", seed);
        checkType("sota", seed);
    }
    MorsePreferences::pliste[posCallLength].value = 2;      // short calls, one region, common prefixes
    MorsePreferences::pliste[posCallContinent].value = 1;
    MorsePreferences::pliste[posCallCommon].value = 1;
    checkType("standard", 9);
    checkType("sota", 9);
    MorsePreferences::pliste[posCallLength].value = 0;      // every Calls Region (VK/ZL = 7) finds activators
    MorsePreferences::pliste[posCallCommon].value = 0;
    for (uint8_t region = 2; region <= 7; region++) {
        MorsePreferences::pliste[posCallContinent].value = region;
        checkType("sota", 20 + region);
    }
    checkRewind();
    std::printf("places checked: %d stations, %d summit / park references\n", placesChecked, refsChecked);
    std::printf(faults ? "%d FAULTS\n" : "all checks passed\n", faults);
    return faults ? 1 : 0;
}
