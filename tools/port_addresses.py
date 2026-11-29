"""Finds in another build of SF2TURBO.EXE the addresses the loader uses.

Usage: python port_addresses.py REFERENCE.EXE OTHER.EXE [addresses.txt]
Functions are matched by their first bytes (relocated values and call/jump displacements are wildcards)
and by voting on their call sites; variables by the instructions that reference them.
Prints a C table for src/versions.h. Results with few confirmations must be checked by hand.
Contains no game bytes.
"""
import struct, sys, collections

def load(path):
    d = open(path, 'rb').read()
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    nsec = struct.unpack_from('<H', d, pe + 6)[0]
    opt = pe + 24
    base = struct.unpack_from('<I', d, opt + 28)[0]
    reloc_rva, reloc_sz = struct.unpack_from('<II', d, opt + 96 + 5 * 8)
    secs = []
    so = opt + struct.unpack_from('<H', d, pe + 20)[0]
    for i in range(nsec):
        name, vsz, va, rsz, rp = struct.unpack_from('<8sIIII', d, so + i * 40)
        secs.append((name.rstrip(b'\0').decode(), va, vsz, rp, rsz))
    img = bytearray(max(va + max(vsz, rsz) for _, va, vsz, _, rsz in secs))
    for _, va, vsz, rp, rsz in secs:
        img[va:va + rsz] = d[rp:rp + rsz]
    rel = set()
    p = reloc_rva
    while p < reloc_rva + reloc_sz:
        page, size = struct.unpack_from('<II', img, p)
        if not size: break
        for k in range((size - 8) // 2):
            e = struct.unpack_from('<H', img, p + 8 + 2 * k)[0]
            if e >> 12 == 3: rel.add(page + (e & 0xfff))
        p += size
    code = [s for s in secs if s[0] == 'CODE'][0]
    return dict(img=bytes(img), base=base, rel=rel, code=(code[1], code[1] + code[2]))

def pattern(m, rva, n):
    img = m['img']; pat = []; skip = 0
    for i in range(n):
        a = rva + i
        wild = any(a - k in m['rel'] for k in range(4)) or skip > 0
        if skip: skip -= 1
        b = img[a]
        # call/jmp rel32 e salti condizionati lunghi: lo spostamento cambia se il codice si sposta
        if not wild and (b in (0xe8, 0xe9) or (b == 0x0f and 0x80 <= img[a + 1] <= 0x8f)):
            pat.append(b); skip = 4 if b != 0x0f else 5
            continue
        pat.append(None if wild else b)
    return pat

def search(m, pat, lo, hi):
    img = m['img']; hits = []
    anchor = next(i for i, b in enumerate(pat) if b is not None)
    first = bytes([pat[anchor]])
    i = img.find(first, lo + anchor)
    while 0 <= i < hi:
        s = i - anchor
        if all(b is None or img[s + j] == b for j, b in enumerate(pat)):
            hits.append(s)
            if len(hits) > 1: break
        i = img.find(first, i + 1)
    return hits

def port_func(r, t, va):
    rva = va - r['base']
    for n in (32, 48, 64, 96, 128):
        h = search(t, pattern(r, rva, n), *t['code'])
        if len(h) == 1: return h[0] + t['base']
        if not h: break
    return None

def call_sites(m, target_rva):
    img = m['img']; lo, hi = m['code']; out = []
    i = img.find(b'\xe8', lo)
    while 0 <= i < hi - 5:
        if i + 5 + struct.unpack_from('<i', img, i + 1)[0] == target_rva: out.append(i)
        i = img.find(b'\xe8', i + 1)
    return out

def port_func_callers(r, t, va):
    """la funzione e' cambiata: la si trova tramite chi la chiama (finestra intorno alla CALL)"""
    votes = collections.Counter()
    for s in call_sites(r, va - r['base'])[:30]:
        for before, after in ((16, 12), (24, 16), (40, 24)):
            if s - before < r['code'][0]: continue
            h = search(t, pattern(r, s - before, before + 5 + after), *t['code'])
            if len(h) == 1:
                c = h[0] + before
                if t['img'][c] == 0xe8: votes[c + 5 + struct.unpack_from('<i', t['img'], c + 1)[0] + t['base']] += 1
                break
    return votes.most_common(1)[0] if votes else (None, 0)

def port_data(r, t, va):
    votes = collections.Counter()
    sites = [s for s in r['rel'] if r['code'][0] <= s < r['code'][1]
             and struct.unpack_from('<I', r['img'], s)[0] - va in range(0, 1)]
    for s in sites[:40]:
        for before, after in ((12, 12), (20, 20), (32, 32)):
            if s - before < r['code'][0]: continue
            h = search(t, pattern(r, s - before, before + 4 + after), *t['code'])
            if len(h) == 1:
                votes[struct.unpack_from('<I', t['img'], h[0] + before)[0]] += 1
                break
    return votes.most_common(1)[0] if votes else (None, 0)

if __name__ == '__main__':
    r, t = load(sys.argv[1]), load(sys.argv[2])
    names = [l.split() for l in open(sys.argv[3] if len(sys.argv) > 3 else 'addresses_1.5.txt') if l.strip() and not l.startswith('#')]
    ok = True
    for kind, name, hexva in names:
        va = int(hexva, 16)
        if kind == 'F':
            nv = port_func(r, t, va); info = ''
            if nv is None:
                nv, n = port_func_callers(r, t, va); info = ' /* trovata dai chiamanti: %d conferme */' % n
        else:
            nv, n = port_data(r, t, va); info = ' /* %d conferme */' % n
        if nv is None: ok = False
        print('    { %-22s 0x%06x, 0x%06x },%s' % ('"%s",' % name, va, nv or 0, info))
    sys.exit(0 if ok else 1)
