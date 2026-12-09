// qso_content.h — small static content pools used by the QSO Bot to
// fill placeholders ([BOTNAME], [BOTREF], etc.) at QSO start, and by the
// CW Generator's Random QSO for the stations it lets you listen to.
//
// Continent-consistency: the bot's callsign is generated with a continent
// (lastGeneratedCallContinent), and the operator name, QTH and SOTA/POTA ref
// are then picked to match it — so a JA station is HIRO from TOKYO, not WERNER
// from VIENNA. Names/QTHs/refs are {value, continent-mask} pairs picked by
// pickByContinent (falling back to any value if nothing matches the wanted
// continent). Names carry a *mask* (a common English name fits several
// continents); QTHs and refs carry a single continent. Rig/ant/wx/age are not
// location-specific, so they stay plain arrays.
//
// The pools themselves are defined once, in qso_content.cpp (as `static`
// arrays here they were copied into every file that included this header).

#ifndef QSO_CONTENT_H_
#define QSO_CONTENT_H_

#include <Arduino.h>

// Continent bitmask values — mirror the definitions in callsign_prefixes.h
// (which we deliberately do NOT include here, to avoid pulling its ~8 KB
// PROGMEM prefix table into this translation unit). Guarded so there's no
// clash if both headers are ever included together.
#ifndef CONT_EU
#define CONT_EU  0x01
#define CONT_NA  0x02
#define CONT_SA  0x04
#define CONT_AF  0x08
#define CONT_AS  0x10
#define CONT_OC  0x20
#define CONT_AN  0x40
#define CONT_ALL 0x7F
#endif

namespace QsoContent {

// A content value tagged with the continent(s) it suits. `continent` is a
// bitmask: a value matches when (value.continent & wantContinent) is nonzero.
struct ContValue {
    const char* value;
    uint8_t     continent;
};

// Pick a value whose continent mask intersects `wantContinent`; if none match
// (or wantContinent is 0/unknown), fall back to any value. Returns the string.
const char* pickByContinent(const ContValue* arr, int count, uint8_t wantContinent);

// Operator names — uppercase, short, CW-friendly. A common English name fits
// several continents (NA/EU/OC, sometimes AF); region-specific names are
// tagged narrowly so e.g. a JA call gets HIRO/YUKI, not HANS.
extern const ContValue kNames[];
extern const int       kNamesCount;

// QTHs — single-token cities, one continent each. The matcher accepts
// multi-word QTHs from the user; the bot keys a single token to stay
// unambiguous.
extern const ContValue kQths[];
extern const int       kQthsCount;

// Rig / antenna / weather / age — not location-specific, so plain arrays.
extern const char* const kRigs[];
extern const int         kRigsCount;
extern const char* const kAnts[];
extern const int         kAntsCount;
extern const char* const kWxs[];
extern const int         kWxsCount;
extern const char* const kAges[];
extern const int         kAgesCount;

// SOTA summit references ("PREFIX/REGION-NNN") and POTA park references
// ("XX-NNNN"), continent-tagged so a station gets a summit or park on its
// own continent. Lowercase. Not country-exact, but continent-consistent.
extern const ContValue kSotaRefs[];
extern const int       kSotaRefsCount;
extern const ContValue kPotaRefs[];
extern const int       kPotaRefsCount;

inline const char* pickName(uint8_t wantContinent) {
    return pickByContinent(kNames, kNamesCount, wantContinent);
}
inline const char* pickQth(uint8_t wantContinent) {
    return pickByContinent(kQths, kQthsCount, wantContinent);
}
// Pick a SOTA / POTA ref on the wanted continent (CONT_* mask), falling
// back to any ref if none match. Returns a lowercase reference string.
inline const char* pickSotaRef(uint8_t wantContinent) {
    return pickByContinent(kSotaRefs, kSotaRefsCount, wantContinent);
}
inline const char* pickPotaRef(uint8_t wantContinent) {
    return pickByContinent(kPotaRefs, kPotaRefsCount, wantContinent);
}

}  // namespace QsoContent

#endif  // QSO_CONTENT_H_
