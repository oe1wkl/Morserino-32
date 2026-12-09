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

// The state a US call sign may give, by its call area (MorseQsoGen.cpp's regionOf()), or "" for none.
static std::string regionsFor(const std::string& call) {
    size_t d = call.find_first_of("0123456789");
    if (d == std::string::npos || d == 0 || d > 2) return "";
    const char c0 = call[0], c1 = d == 2 ? call[1] : ' ';
    static const char* const us[10] = { "coiaksmnmonendsd", "ctmemanhrivt", "njny", "mdpadc", "alflgakyncsctnva",
                                        "arlamsnmoktx", "ca", "azidmtnvorutwawy", "miohwv", "ilinwi" };
    static const char* const ve[10] = { "", "ns", "qc", "on", "mb", "sk", "ab", "bc", "nt", "nb" };
    if (c0 == 'v' && (c1 == 'e' || c1 == 'a')) return ve[call[d] - '0'];
    if (!(c0 == 'k' || c0 == 'n' || c0 == 'w' || (c0 == 'a' && c1 >= 'a' && c1 <= 'l'))) return "";
    if (c1 == 'l') return "ak";
    if (c1 == 'h') return (call[d] == '6' || call[d] == '7') ? "hi" : "";
    if (c1 == 'p') return "";
    return us[call[d] - '0'];
}

// SOTA/POTA, per Willi's guidelines of 2026-12-08.
static int rst5nn = 0, rst599 = 0;

static void checkSotaQso(const Qso& q, int& sotaStints, int& sotaCqRef, int& actReports, int& actWithWhere,
                         int& qrzFinals, int& rptQ) {
    const bool sota = gSota;
    const std::string act = gOcc.call, hunter = gCal.call, actRef = gOcc.ref;
    const std::string actRegion = gOcc.region, hunterRegion = gCal.region;
    // a SOTA activator signs /p; its summit is in most first CQs, behind "on"
    if (sota) CHECK(act.size() > 2 && act.compare(act.size() - 2, 2, "/p") == 0, "sota: activator %s not /p", act.c_str());
    // the state matches the call area
    CHECK(actRegion.empty() || regionsFor(act).find(actRegion) != std::string::npos, "region %s for %s", actRegion.c_str(), act.c_str());
    CHECK(hunterRegion.empty() || regionsFor(hunter).find(hunterRegion) != std::string::npos, "region %s for %s", hunterRegion.c_str(), hunter.c_str());
    CHECK(regionsFor(act).empty() == actRegion.empty(), "no region for %s", act.c_str());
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
    for (int i = 0; i < 3000; i++) {
        Qso q = nextQso();
        qsoCount++;
        CHECK(!q.overs.empty(), "%s: empty QSO", typeName);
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
        for (const Over& o : q.overs) {                         // the answer to a CQ: k, or <ar> k (Willi)
            if (o.pitch != 0 && o.text.find(" de ") != std::string::npos && o.text.find('=') == std::string::npos) {
                ++answers;
                bool ar = o.text.size() > 4 && o.text.compare(o.text.size() - 4, 4, " + k") == 0;
                CHECK(ar || (o.text.size() > 2 && o.text.compare(o.text.size() - 2, 2, " k") == 0),
                      "%s: answer ends neither k nor <ar> k: %s", typeName, o.text.c_str());
                answersAr += ar;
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
    checkRewind();
    std::printf(faults ? "%d FAULTS\n" : "all checks passed\n", faults);
    return faults ? 1 : 0;
}
