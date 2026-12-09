#!/usr/bin/env python3
"""Writes qso_countries.h: the countries, call-area regions and operator names behind Random QSO, the QSO Bot
and the M32 Trainer, and the country of every entry of callsign_prefixes.h.

    python3 build_qso_countries.py cty.dat          # writes ../../src/Version 6 and newer/qso_countries.h

Inputs (this folder): countries.txt, regions.txt, names.txt - see their headers. cty.dat (AD1C country file,
https://www.country-files.com/cty/cty.dat) gives the entity of every prefix-table entry and call-area digit;
it is not committed - fetch a current one. Run this again whenever callsign_prefixes.h is rebuilt: the header
carries a hash of the prefix table, and the Random QSO host test fails when the two no longer match.
"""
import argparse, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
FW = os.path.join(HERE, '..', '..', 'src', 'Version 6 and newer')
sys.path.insert(0, os.path.join(HERE, '..', 'callsign-prefixes'))
from build_prefix_table import read_cty                      # noqa: E402  (prefix -> (entity, continent, zone))

# Words a station must never send as its QTH or state: they read as QSO procedure.
PROCEDURAL = set('de k r ar kn sk bk es ur tu tnx fb om gm ga ge gd hr ok pse agn rst qth qrz qrl qrt qsy cq '
                 'dx up nr ee hi wx'.split())
# A state code may read like a greeting, "ok", "ar" or "sk" - Georgia, Oklahoma, Arkansas and Saskatchewan send
# theirs all the time - but never like "de", which the answer checks key on ("ur 5nn de de bk" - which is why
# Delaware is not in regions.txt).
PROCEDURAL_STATE = {'de'}


def die(msg):
    sys.exit('build_qso_countries.py: ' + msg)


def fields(path, n):
    rows = []
    for ln, line in enumerate(open(path, encoding='utf-8'), 1):
        if not line.strip() or line.startswith('#'):
            continue
        f = [x.strip() for x in line.rstrip('\n').split('|')]
        if len(f) != n:
            die('%s:%d: %d fields, want %d' % (os.path.basename(path), ln, len(f), n))
        rows.append((ln, f))
    return rows


def check_words(where, words, what):
    for w in words.split():
        if not re.fullmatch(r'[a-z]{2,15}', w):
            die('%s: %s "%s" is not 2-15 lowercase letters' % (where, what, w))
        if w in PROCEDURAL:
            die('%s: %s "%s" reads as QSO procedure' % (where, what, w))


def check_sota(where, s):
    if s != '-':
        for t in s.split():
            if not re.fullmatch(r'[a-z0-9]{1,4}/[a-z]{2}(:[1-9][0-9]?)?', t):
                die('%s: SOTA region "%s" is not assoc/region or assoc/region:count (count 1-98)' % (where, t))


def check_pota(where, p):
    if p != '-' and not re.fullmatch(r'[a-z]{2}:[1-9][0-9]*', p):
        die('%s: POTA "%s" is not program:parks' % (where, p))


def read_prefixes():
    """callsign_prefixes.h -> [(prefix, continent, zone, digit weights[10])], in table order."""
    t = open(os.path.join(FW, 'callsign_prefixes.h'), encoding='utf-8').read()
    rows = re.findall(r'\{"([A-Z0-9/_]+)", +(0x[0-9A-Fa-f]+), +(\d+), +(\d+), +(\d+), +'
                      r'\{((?:0x[0-9A-Fa-f]{2}, *){4}0x[0-9A-Fa-f]{2})\}\}', t)
    n = int(re.search(r'#define PREFIX_COUNT (\d+)', t).group(1))
    if len(rows) != n:
        die('read %d prefixes, callsign_prefixes.h says %d' % (len(rows), n))
    out = []
    for p, c, z, w, f, d in rows:
        packed = [int(x, 16) for x in d.split(',')]
        out.append((p, int(c, 16), int(z), packed))
    return out


def table_hash(prefixes):
    """FNV-1a over prefix, NUL, continent and the five packed digit bytes of every entry - the host test
    (Software/tests/random_qso) computes the same over the compiled table."""
    h = 0x811C9DC5
    for p, c, z, packed in prefixes:
        for b in list(p.encode()) + [0, c] + packed:
            h = ((h ^ b) * 0x01000193) & 0xFFFFFFFF
    return h


def c_str(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('cty_dat')
    ap.add_argument('-o', '--output', default=os.path.join(FW, 'qso_countries.h'))
    args = ap.parse_args()

    cty, cty_version = read_cty(args.cty_dat)

    def lookup(call):
        for n in range(min(len(call), 7), 0, -1):
            if call[:n] in cty:
                return cty[call[:n]]
        return None

    # --- name groups -------------------------------------------------------------------------
    groups = []
    for ln, line in enumerate(open(os.path.join(HERE, 'names.txt'), encoding='utf-8'), 1):
        if not line.strip() or line.startswith('#'):
            continue
        m = re.fullmatch(r'([a-z]{2}): +([a-z ]+)', line.strip())
        if not m:
            die('names.txt:%d: want "xx: name name ..."' % ln)
        check_words('names.txt:%d' % ln, m.group(2), 'name')
        groups.append((m.group(1), m.group(2).split()))
    group_codes = [g for g, _ in groups]
    if len(set(group_codes)) != len(group_codes):
        die('names.txt: a group code twice')

    def check_groups(where, s):
        if s == '-':
            return
        for g in s.split():
            if g not in group_codes:
                die('%s: no name group "%s" in names.txt' % (where, g))

    # --- countries ---------------------------------------------------------------------------
    countries = []                                            # (entity, flags, names, qth, sota, pota)
    for ln, (e, names, flags, qth, sota, pota) in fields(os.path.join(HERE, 'countries.txt'), 6):
        where = 'countries.txt:%d' % ln
        if any(e == c[0] for c in countries):
            die('%s: %s twice' % (where, e))
        if not set(flags) <= set('tp'):
            die('%s: flags "%s" (t, p)' % (where, flags))
        check_groups(where, names)
        if names == '-':
            die('%s: no name group' % where)
        check_words(where, qth, 'QTH')
        if not qth:
            die('%s: no QTH' % where)
        check_sota(where, sota)
        check_pota(where, pota)
        countries.append((e, flags, names, qth, sota, pota))
    index = {c[0]: i for i, c in enumerate(countries)}

    # --- regions -----------------------------------------------------------------------------
    regions = []                                              # (country index, zone, text)
    for ln, (c, pfx, code, zone, names, qth, sota) in fields(os.path.join(HERE, 'regions.txt'), 7):
        where = 'regions.txt:%d' % ln
        if c not in index:
            die('%s: no country "%s" in countries.txt' % (where, c))
        for t in pfx.split():
            if not re.fullmatch(r'\*|\*[0-9]|[a-z0-9]{2,4}', t):
                die('%s: prefix "%s" is not *, *digit or the start of a call' % (where, t))
        if code != '-' and (not re.fullmatch(r'[a-z]{2}', code) or code in PROCEDURAL_STATE):
            die('%s: state code "%s"' % (where, code))
        if not zone.isdigit() or not 1 <= int(zone) <= 40:
            die('%s: CQ zone "%s"' % (where, zone))
        check_groups(where, names)
        check_words(where, qth, 'QTH')
        check_sota(where, sota)
        regions.append((index[c], int(zone), '|'.join([pfx, code if code != '-' else '', names if names != '-' else '',
                                                       qth, sota if sota != '-' else ''])))

    # --- the country of every prefix-table entry and call-area digit ----------------------------
    prefixes = read_prefixes()
    default, exceptions, missing = [], [], set()
    for i, (p, cont, zone, packed) in enumerate(prefixes):
        weights = []
        for b in packed:
            weights += [b & 0x0F, b >> 4]
        bare = sum(weights) == 0
        per_digit = {}
        for d in ([''] if bare else [str(x) for x in range(10)]):
            e = lookup(p + d + 'AA')
            if e:
                per_digit[d] = (e[0], e[2])
        used = [d for d in per_digit if bare or weights[int(d)]] or list(per_digit)
        if not used:
            die('cty.dat knows no entity for prefix %s' % p)
        for d in per_digit:
            if per_digit[d][0] not in index:
                missing.add(per_digit[d][0])
        if missing:
            continue
        # the entry's own country: the one most of its (weighted) digits belong to
        tally = {}
        for d in used:
            tally[per_digit[d][0]] = tally.get(per_digit[d][0], 0) + (1 if bare else weights[int(d)])
        main_entity = max(tally, key=tally.get)
        default.append(index[main_entity])
        # Exceptions: the digits the generator draws for this entry (weight > 0) whose country or zone differ;
        # and, on the first entry of a base, the digits no entry of that base draws (the VK/ZL generator makes
        # vk9 and zl0-zl9 by its own weights) whose country differs - prefixEntryOf() falls back to that entry.
        first_of_base = all(q[0] != p for q in prefixes[:i])
        drawn_by_base = set()
        for q in prefixes:
            if q[0] == p:
                for k, b in enumerate(q[3]):
                    if b & 0x0F: drawn_by_base.add(str(2 * k))
                    if b >> 4:   drawn_by_base.add(str(2 * k + 1))
        for d, (e, z) in sorted(per_digit.items()):
            if not d:
                continue
            if weights[int(d)] and (e != main_entity or z != zone):
                exceptions.append((i, ord(d), index[e], z))
            elif not weights[int(d)] and first_of_base and d not in drawn_by_base and e != main_entity:
                exceptions.append((i, ord(d), index[e], z))
    if missing:
        die('entities with no line in countries.txt: ' + ', '.join(sorted(missing)))
    unused = [c[0] for c in countries if index[c[0]] not in default and all(x[2] != index[c[0]] for x in exceptions)]
    if unused:
        print('note: countries.txt lines no prefix leads to: ' + ', '.join(unused))

    # --- write ---------------------------------------------------------------------------------
    h = table_hash(prefixes)
    o = []
    o.append('// qso_countries.h - generated by Software/tools/qso-content/build_qso_countries.py; do not edit.')
    o.append('// Sources: countries.txt, regions.txt, names.txt (same folder), cty.dat %s, callsign_prefixes.h.'
             % cty_version)
    o.append('// Included by qso_content.cpp only. The Random QSO host test checks QSO_PREFIX_TABLE_HASH against the')
    o.append('// compiled prefix table: rebuild this file whenever callsign_prefixes.h is rebuilt.')
    o.append('#ifndef QSO_COUNTRIES_H')
    o.append('#define QSO_COUNTRIES_H')
    o.append('')
    o.append('#define QSO_COUNTRY_COUNT     %d' % len(countries))
    o.append('#define QSO_REGION_COUNT      %d' % len(regions))
    o.append('#define QSO_NAME_GROUP_COUNT  %d' % len(groups))
    o.append('#define QSO_PREFIX_ENTRIES    %d' % len(prefixes))
    o.append('#define QSO_EXCEPTION_COUNT   %d' % len(exceptions))
    o.append('#define QSO_PREFIX_TABLE_HASH 0x%08Xu' % h)
    o.append('')
    o.append('// Operator name groups: "<code> <name> <name> ...".')
    o.append('static const char* const kQsoNameGroups[QSO_NAME_GROUP_COUNT] = {')
    for g, names in groups:
        o.append('    %s,' % c_str(g + ' ' + ' '.join(names)))
    o.append('};')
    o.append('')
    o.append('// Countries (DXCC entities): "<flags>|<name groups>|<QTHs>|<SOTA regions>|<POTA program:parks>".')
    o.append('static const char* const kQsoCountries[QSO_COUNTRY_COUNT] = {')
    for i, (e, flags, names, qth, sota, pota) in enumerate(countries):
        text = '|'.join([flags, names, qth, sota if sota != '-' else '', pota if pota != '-' else ''])
        o.append('    %-60s // %3d %s' % (c_str(text) + ',', i, e))
    o.append('};')
    o.append('')
    o.append('// Call-area regions: country, CQ zone, "<prefix>|<state code>|<name groups>|<QTHs>|<SOTA regions>".')
    o.append('struct QsoRegion { uint16_t country; uint8_t zone; const char* text; };')
    o.append('static const QsoRegion kQsoRegions[QSO_REGION_COUNT] = {')
    for c, z, text in regions:
        o.append('    { %3d, %2d, %s },' % (c, z, c_str(text)))
    o.append('};')
    o.append('')
    o.append('// The country of each callsign_prefixes.h entry, by index ...')
    o.append('static const uint16_t kQsoPrefixCountry[QSO_PREFIX_ENTRIES] = {')
    for k in range(0, len(default), 16):
        o.append('    ' + ', '.join('%3d' % x for x in default[k:k + 16]) + ',')
    o.append('};')
    o.append('')
    o.append('// ... and the entry + call-area digit pairs whose country or CQ zone differ from the entry\'s.')
    o.append('struct QsoPrefixException { uint16_t entry; uint16_t country; char area; uint8_t zone; };')
    o.append('static const QsoPrefixException kQsoPrefixExceptions[QSO_EXCEPTION_COUNT] = {')
    for i, a, c, z in exceptions:
        o.append("    { %4d, %3d, '%s', %2d },   // %s%s" % (i, c, chr(a), z, prefixes[i][0], chr(a)))
    o.append('};')
    o.append('')
    o.append('#endif')
    open(args.output, 'w', encoding='utf-8').write('\n'.join(o) + '\n')
    size = (sum(len(g) + 1 + len(' '.join(n)) + 1 + 4 for g, n in groups)
            + sum(4 + len('|'.join(c[1:])) + 1 for c in countries)
            + sum(8 + len(t) + 1 for _, _, t in regions) + 2 * len(default) + 6 * len(exceptions))
    print('%s: %d countries, %d regions, %d name groups, %d exceptions, about %d bytes of flash'
          % (os.path.basename(args.output), len(countries), len(regions), len(groups), len(exceptions), size))


if __name__ == '__main__':
    main()
