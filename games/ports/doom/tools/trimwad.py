# SPDX-License-Identifier: GPL-2.0-or-later
"""Writes a WAD with only the lumps that the given maps need.
usage: python3 trimwad.py IWAD SRC_DIR OUT.wad E1M1 [E1M2 ...] [--all-sprites] [--report]
SRC_DIR is the doomgeneric source. The script parses info.c, p_spec.c and p_switch.c for the thing, animation and switch tables."""
import re, struct, sys, collections

def lumps_of(path):
    f = open(path, 'rb').read()
    n, off = struct.unpack_from('<ii', f, 4)
    out = []
    for i in range(n):
        p, s, nm = struct.unpack_from('<ii8s', f, off + 16 * i)
        out.append((nm.rstrip(b'\0').decode('latin1').upper(), f[p:p + s]))
    return out

MAPLUMPS = ('THINGS', 'LINEDEFS', 'SIDEDEFS', 'VERTEXES', 'SEGS', 'SSECTORS', 'NODES', 'SECTORS', 'REJECT', 'BLOCKMAP')
s8 = lambda b: b.rstrip(b'\0').decode('latin1').upper()

def parse_src(src):
    info = open(src + '/info.c').read()
    sprn = re.search(r'char \*sprnames\[\] = \{(.*?)\};', info, re.S).group(1)
    sprnames = re.findall(r'"(\w+)"', sprn)
    st = re.search(r'state_t\s+states\[NUMSTATES\] = \{(.*?)\n\};', info, re.S).group(1)
    states = {}
    for m in re.finditer(r'\{SPR_(\w+),\d+,-?\d+,\{\w+\},(S_\w+),[^}]*\},\s*// (S_\w+)', st):
        states[m.group(3)] = (m.group(1), m.group(2))
    mo = re.search(r'mobjinfo_t mobjinfo\[NUMMOBJTYPES\] = \{(.*)\};', info, re.S).group(1)
    mobjs = {}
    for blk in re.finditer(r'// (MT_\w+)(.*?)\n    \}', mo, re.S):
        fields = re.findall(r'^\s*([^\n]*?),?\s*// (\w+)', blk.group(2), re.M)
        d = {k: v.strip().rstrip(',').strip() for v, k in fields}
        mobjs[blk.group(1)] = d
    anims = re.findall(r'\{(true|false),\s*"(\w+)",\s*"(\w+)"', open(src + '/p_spec.c').read())
    sw = re.findall(r'\{"(\w+)",\s*"(\w+)",\s*1\}', open(src + '/p_switch.c').read())
    return sprnames, states, mobjs, anims, sw

SPAWNED = ['MT_PLAYER', 'MT_TROOPSHOT', 'MT_HEADSHOT', 'MT_BRUISERSHOT', 'MT_ROCKET', 'MT_PLASMA', 'MT_BFG', 'MT_EXTRABFG',
           'MT_PUFF', 'MT_BLOOD', 'MT_TFOG', 'MT_IFOG', 'MT_TELEPORTMAN', 'MT_CLIP', 'MT_SHOTGUN', 'MT_CHAINGUN', 'MT_SKULL']
STATE_FIELDS = ('spawnstate', 'seestate', 'painstate', 'meleestate', 'missilestate', 'deathstate', 'xdeathstate', 'raisestate')

def main(a):
    flags = [x for x in a if x.startswith('--')]; a = [x for x in a if not x.startswith('--')]
    iwad, src, outp, maps = a[0], a[1], a[2], [m.upper() for m in a[3:]]
    L = lumps_of(iwad)
    sprnames, states, mobjs, anims, sw = parse_src(src)
    idx = {nm: i for i, (nm, _) in reversed(list(enumerate(L)))}
    sec_of = {}; sec = None; order = collections.defaultdict(list)
    for i, (nm, d) in enumerate(L):
        if nm.endswith('_START'): sec = nm[0]; continue
        if nm.endswith('_END'): sec = None; continue
        if sec: sec_of[i] = sec; order[sec].append(nm)
    textures, flats, things = set(['SKY1']), set(['F_SKY1']), set()
    maplumps = []
    for m in maps:
        i = idx[m]; maplumps.append(i)
        for j in range(i + 1, i + 11):
            nm, d = L[j]
            if nm not in MAPLUMPS: break
            maplumps.append(j)
            if nm == 'SIDEDEFS':
                for k in range(0, len(d), 30):
                    for t in (d[k + 4:k + 12], d[k + 12:k + 20], d[k + 20:k + 28]):
                        if s8(t) != '-': textures.add(s8(t))
            if nm == 'SECTORS':
                for k in range(0, len(d), 26): flats.add(s8(d[k + 4:k + 12])); flats.add(s8(d[k + 12:k + 20]))
            if nm == 'THINGS':
                for k in range(0, len(d), 10): things.add(struct.unpack_from('<h', d, k + 6)[0])
    pn = L[idx['PNAMES']][1]; pnames = [s8(pn[4 + 8 * i:12 + 8 * i]) for i in range(struct.unpack_from('<i', pn)[0])]
    tex = collections.OrderedDict()
    for tl in ('TEXTURE1', 'TEXTURE2'):
        if tl not in idx: continue
        d = L[idx[tl]][1]; n = struct.unpack_from('<i', d)[0]
        for i in range(n):
            o = struct.unpack_from('<i', d, 4 + 4 * i)[0]
            name = s8(d[o:o + 8]); np_ = struct.unpack_from('<h', d, o + 20)[0]
            tex[name] = (d[o:o + 22], [d[o + 22 + 10 * k:o + 32 + 10 * k] for k in range(np_)])
    texorder = list(tex)
    for x, y in sw:                       # Keep every episode 1 switch texture. P_InitSwitchList fails if a switch texture is missing.
        textures |= {x, y}
    for istex, last, first in anims:
        names = texorder if istex == 'true' else order['F']
        if first in names and last in names:
            r = names[names.index(first):names.index(last) + 1]
            if (set(r) & (textures if istex == 'true' else flats)):
                (textures if istex == 'true' else flats).update(r)
    textures.add(texorder[0])             # Texture 0 means "no texture" to Doom, so the first entry must stay first.
    textures &= set(tex)
    keep_tex = [t for t in texorder if t in textures]
    used_p = []
    for t in keep_tex:
        for p in tex[t][1]:
            pnm = pnames[struct.unpack_from('<h', p, 4)[0]]
            if pnm not in used_p: used_p.append(pnm)
    new_pn = struct.pack('<i', len(used_p)) + b''.join(p.encode().ljust(8, b'\0') for p in used_p)
    body = []
    for t in keep_tex:
        hdr, ps = tex[t]
        nps = [p[:4] + struct.pack('<h', used_p.index(pnames[struct.unpack_from('<h', p, 4)[0]])) + p[6:] for p in ps]
        body.append(hdr + b''.join(nps))
    offs, o = [], 4 + 4 * len(body)
    for b in body: offs.append(o); o += len(b)
    new_t1 = struct.pack('<i', len(body)) + b''.join(struct.pack('<i', x) for x in offs) + b''.join(body)
    bynum = {}
    for mt, d in mobjs.items():
        try: bynum[int(d.get('doomednum', '-1'))] = mt
        except ValueError: pass
    types = set(SPAWNED) | {bynum[t] for t in things if t in bynum}
    seen, todo = set(), []
    for mt in types:
        for f in STATE_FIELDS:
            s = mobjs[mt].get(f)
            if s and s != 'S_NULL': todo.append(s)
    weap = {'PUNG', 'PISG', 'PISF', 'SHTG', 'SHTF', 'CHGG', 'CHGF', 'MISG', 'MISF', 'SAWG', 'PLSG', 'PLSF', 'BFGG', 'BFGF'}
    todo += [s for s, (spr, _) in states.items() if spr in weap]
    sprites = set()
    while todo:
        s = todo.pop()
        if s in seen or s not in states: continue
        seen.add(s); spr, nxt = states[s]; sprites.add(spr)
        if nxt != 'S_NULL': todo.append(nxt)
    allspr = '--all-sprites' in flags
    musics = {'D_INTER', 'D_INTRO', 'D_INTROA', 'D_VICTOR'} | {'D_' + m for m in maps}
    out = []
    cur = None
    for i, (nm, d) in enumerate(L):
        if nm.endswith('_START') or nm.endswith('_END'):
            if nm in ('S_START', 'S_END', 'F_START', 'F_END', 'P_START', 'P_END', 'SS_START', 'SS_END', 'FF_START', 'FF_END'):
                out.append((nm, b''))
            continue
        sec = sec_of.get(i)
        if sec == 'S':
            if allspr or nm[:4] in sprites: out.append((nm, d))
        elif sec == 'F':
            if nm in flats: out.append((nm, d))
        elif sec == 'P':
            if nm in used_p: out.append((nm, d))
        elif nm == 'PNAMES': out.append((nm, new_pn))
        elif nm == 'TEXTURE1': out.append((nm, new_t1))
        elif nm == 'TEXTURE2': pass
        elif i in maplumps: out.append((nm, d))
        elif re.fullmatch(r'E\dM\d', nm) or (nm in MAPLUMPS): pass
        elif nm.startswith('DEMO'):
            if len(d) > 3 and f'E{d[2]}M{d[3]}' in maps: out.append((nm, d))
        elif nm.startswith('D_'):
            if nm in musics: out.append((nm, d))
        elif nm.startswith('DP'): pass
        else: out.append((nm, d))
    data = b''; dirs = []
    pos = 12
    for nm, d in out:
        dirs.append(struct.pack('<ii8s', pos, len(d), nm.encode())); data += d; pos += len(d)
    blob = b'IWAD' + struct.pack('<ii', len(out), pos) + data + b''.join(dirs)
    open(outp, 'wb').write(blob)
    if '--report' in flags:
        cat = collections.Counter()
        for nm, d in out:
            k = 'other'
            if nm.startswith('DS'): k = 'sounds'
            elif nm.startswith('D_'): k = 'music'
            elif nm in [L[j][0] for j in maplumps]: k = 'maps'
            elif nm in used_p: k = 'patches'
            elif nm in flats: k = 'flats'
            elif allspr or nm[:4] in sprites: k = 'sprites'
            cat[k] += len(d)
        print(f'maps {maps}: textures {len(keep_tex)}, patches {len(used_p)}, flats {len(flats)}, sprite names {len(sprites)}, lumps {len(out)}')
        print('  ' + ', '.join(f'{k} {v // 1024} KB' for k, v in cat.most_common()))
    print(f'{outp}: {len(blob)} bytes')

main(sys.argv[1:])
