// qso_content.cpp — the content behind qso_content.h, shared by the QSO Bot (MorseQsoBot.cpp)
// and the CW Generator's Random QSO (MorseQsoGen.cpp). Not gated on CONFIG_QSO_BOT: Random
// QSO is in every build.

#include "qso_content.h"
#include "qso_countries.h"

namespace QsoContent {

namespace {

// ---- the '|'-separated fields and space-separated words of the generated tables ----------

struct Span { const char* s; size_t n; };

Span field(const char* text, int idx) {
    const char* s = text;
    for (int i = 0; i < idx; i++) {
        s = strchr(s, '|');
        if (!s) return { "", 0 };
        s++;
    }
    const char* e = strchr(s, '|');
    return { s, e ? (size_t) (e - s) : strlen(s) };
}

int wordCount(Span f) {
    int n = 0;
    for (size_t i = 0; i < f.n; i++)
        if (f.s[i] != ' ' && (i == 0 || f.s[i - 1] == ' ')) n++;
    return n;
}

Span word(Span f, int k) {
    size_t i = 0;
    for (;;) {
        while (i < f.n && f.s[i] == ' ') i++;
        size_t j = i;
        while (j < f.n && f.s[j] != ' ') j++;
        if (k-- == 0 || j >= f.n) return { f.s + i, j - i };
        i = j;
    }
}

Span randomWord(Span f) {
    int n = wordCount(f);
    return n ? word(f, random(n)) : Span{ "", 0 };
}

void copy(Span w, char* out, size_t cap) {
    size_t n = w.n < cap - 1 ? w.n : cap - 1;
    memcpy(out, w.s, n);
    out[n] = '\0';
}

// Country texts: flags | name groups | QTHs | SOTA regions | POTA program:parks
enum { C_FLAGS, C_NAMES, C_QTH, C_SOTA, C_POTA };
// Region texts: prefix | state code | name groups | QTHs | SOTA regions
enum { R_PREFIX, R_STATE, R_NAMES, R_QTH, R_SOTA };

// An unknown place (a call no prefix fits) still gets a name and a town - some country's.
int16_t countryOf(const Place& p) {
    return p.country >= 0 ? p.country : (int16_t) random(QSO_COUNTRY_COUNT);
}

const char* countryText(const Place& p) { return kQsoCountries[countryOf(p)]; }

// A region field when the place has a region and that field is set there, else the country's.
Span regionOr(const Place& p, int rIdx, int cIdx) {
    if (p.region >= 0) {
        Span f = field(kQsoRegions[p.region].text, rIdx);
        if (f.n) return f;
    }
    return field(countryText(p), cIdx);
}

// The SOTA regions of a place: its region's if it has a region (none there = none at all:
// summits of another region would not fit the state it sends), else its country's.
Span sotaOf(const Place& p) {
    if (p.country < 0) return { "", 0 };
    if (p.region >= 0) return field(kQsoRegions[p.region].text, R_SOTA);
    return field(kQsoCountries[p.country], C_SOTA);
}

// Does region r fit the call? Its prefixes: "*3" = that call area, "*" = any call (exact = false);
// "vo1", "7k" = calls that start so (exact = true).
bool regionFits(int r, int16_t country, const char* call, char area, bool exact) {
    if (kQsoRegions[r].country != (uint16_t) country) return false;
    Span prefixes = field(kQsoRegions[r].text, R_PREFIX);
    for (int i = 0, n = wordCount(prefixes); i < n; i++) {
        Span pf = word(prefixes, i);
        if (pf.s[0] == '*' ? !exact && (pf.n == 1 || (area && pf.s[1] == area))
                           : exact && strncmp(call, pf.s, pf.n) == 0)
            return true;
    }
    return false;
}

}  // namespace

Place placeOf(const char* call, bool wantSota) {
    Place p;
    char area = 0;
    uint8_t zone = 0;
    const int e = prefixEntryOf(call, &area, &zone);
    if (e < 0 || e >= QSO_PREFIX_ENTRIES)
        return p;
    p.country = (int16_t) kQsoPrefixCountry[e];
    p.zone    = zone;
    for (int i = 0; i < QSO_EXCEPTION_COUNT; i++)
        if (kQsoPrefixExceptions[i].entry == (uint16_t) e && kQsoPrefixExceptions[i].area == area) {
            p.country = (int16_t) kQsoPrefixExceptions[i].country;
            p.zone    = kQsoPrefixExceptions[i].zone;
            break;
        }

    // The regions that fit: an exact prefix ("vo1") wins over a call-area digit ("*1").
    // Lower case for the comparison; the table is lower case.
    char lc[8];
    size_t n = 0;
    for (; call[n] && n < sizeof lc - 1; n++)
        lc[n] = (char) tolower((unsigned char) call[n]);
    lc[n] = '\0';
    bool exact = false;
    for (int r = 0; r < QSO_REGION_COUNT && !exact; r++)
        exact = regionFits(r, p.country, lc, area, true);
    int fits = 0, withSota = 0;
    for (int r = 0; r < QSO_REGION_COUNT; r++)
        if (regionFits(r, p.country, lc, area, exact)) {
            fits++;
            if (field(kQsoRegions[r].text, R_SOTA).n) withSota++;
        }
    if (fits == 0)
        return p;
    const bool onlySota = wantSota && withSota > 0;
    int k = random(onlySota ? withSota : fits);
    for (int r = 0; r < QSO_REGION_COUNT; r++)
        if (regionFits(r, p.country, lc, area, exact) && (!onlySota || field(kQsoRegions[r].text, R_SOTA).n)) {
            if (k-- == 0) {
                p.region = (int16_t) r;
                p.zone   = kQsoRegions[r].zone;
                break;
            }
        }
    return p;
}

void pickName(const Place& p, char* out, size_t cap) {
    Span groups = regionOr(p, R_NAMES, C_NAMES);
    // The first group gets half the picks, the others share the rest (Canada: us; Belgium: nl fr).
    const int n = wordCount(groups);
    int g = 0;
    if (n > 1 && random(2))
        g = 1 + random(n - 1);
    Span code = word(groups, g);
    for (int i = 0; i < QSO_NAME_GROUP_COUNT; i++) {
        const char* t = kQsoNameGroups[i];
        if (strncmp(t, code.s, code.n) == 0 && t[code.n] == ' ') {
            Span names = { t + code.n + 1, strlen(t + code.n + 1) };
            copy(randomWord(names), out, cap);
            return;
        }
    }
    copy(word({ kQsoNameGroups[0] + 3, strlen(kQsoNameGroups[0] + 3) }, 0), out, cap);   // not reached
}

void pickQth(const Place& p, char* out, size_t cap) {
    copy(randomWord(regionOr(p, R_QTH, C_QTH)), out, cap);
}

void pickWx(const Place& p, char* out, size_t cap) {
    static const char* const wx[] = {
        "sunny", "cloudy", "rain", "clear", "fog", "windy", "mild", "storm", "drizzle", "overcast", "breezy",
        "snow", "cold", "frost", "ice", "hail",             // not in the tropics
        "warm", "hot", "humid",                             // not near the poles
    };
    const int all = sizeof wx / sizeof wx[0];
    Span flags = field(countryText(p), C_FLAGS);
    const bool tropical = memchr(flags.s, 't', flags.n) != nullptr;
    const bool polar    = memchr(flags.s, 'p', flags.n) != nullptr;
    const char* w;
    do {
        const int i = random(all);
        w = wx[i];
        if (tropical && i >= 11 && i <= 15) w = nullptr;
        if (polar && i >= 16) w = nullptr;
    } while (!w);
    copy({ w, strlen(w) }, out, cap);
}

bool hasSota(const Place& p) { return sotaOf(p).n > 0; }
bool hasPota(const Place& p) { return p.country >= 0 && field(kQsoCountries[p.country], C_POTA).n > 0; }

bool pickSotaRef(const Place& p, char* out, size_t cap) {
    out[0] = '\0';
    Span w = randomWord(sotaOf(p));
    if (!w.n) return false;
    const char* colon = (const char*) memchr(w.s, ':', w.n);
    const size_t len = colon ? (size_t) (colon - w.s) : w.n;
    const int count = colon ? atoi(colon + 1) : 99;     // regions with 99 summits or more: 001-099
    char reg[12];
    copy({ w.s, len }, reg, sizeof reg);
    snprintf(out, cap, "%s-%03d", reg, (int) (1 + random(count)));
    return true;
}

bool pickPotaRef(const Place& p, char* out, size_t cap) {
    out[0] = '\0';
    if (!hasPota(p)) return false;
    Span f = field(kQsoCountries[p.country], C_POTA);
    const char* colon = (const char*) memchr(f.s, ':', f.n);
    if (!colon) return false;
    char prog[4];
    copy({ f.s, (size_t) (colon - f.s) }, prog, sizeof prog);
    snprintf(out, cap, "%s-%04ld", prog, 1 + random(atol(colon + 1)));
    return true;
}

void stateOf(const Place& p, char* out, size_t cap) {
    out[0] = '\0';
    if (p.region >= 0)
        copy(field(kQsoRegions[p.region].text, R_STATE), out, cap);
}

// Rig / antenna / age — not location-specific, so plain arrays.
const char* const kRigs[] = {
    "IC7300", "FT991", "K3", "KX3", "KX2", "TS590", "FT817", "IC705",
    "FTDX10", "K4", "ELECRAFT", "FT710",
    // QRP / SOTA tier
    "QCX", "QMX", "MTR", "KX1", "ATS", "HB1B", "HOMEBREW",
    // classics + bare makers
    "FT101", "TS520", "IC756", "TS850", "YAESU", "ICOM", "KENWOOD",
};
const int kRigsCount = sizeof(kRigs) / sizeof(kRigs[0]);

const char* const kAnts[] = {
    "DIPOLE", "EFHW", "VERT", "BEAM", "HEXBEAM", "GP", "G5RV", "LOOP",
    "ENDFED", "INVV", "YAGI", "DELTA", "SLOPER", "MAGLOOP", "JPOLE",
    "FAN", "LONGWIRE", "W3DZZ",
};
const int kAntsCount = sizeof(kAnts) / sizeof(kAnts[0]);

const char* const kAges[] = {
    "25", "32", "41", "55", "63", "70", "45", "38", "52", "29", "47", "60",
};
const int kAgesCount = sizeof(kAges) / sizeof(kAges[0]);

}  // namespace QsoContent
