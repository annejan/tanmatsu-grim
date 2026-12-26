#!/usr/bin/env python3
"""Split massif snapshots (massif.out, --detailed-freq=1) by part of the engine.
Prints the heap of every snapshot, and the split of the snapshots named on the command line
(default: the peak, the smallest after the first third of the run, and the last)."""
import sys, re, collections
RULES = [
    ('TinyGL draw-call queues (2 x 5 MB by default)', r'LinearAllocator|initialize \(zgl\.h'),
    ('TinyGL frame, depth and stencil buffers', r'FrameBuffer::FrameBuffer|genOffscreenBuffer'),
    ('bitmaps: z-bitmaps as RGBA32 and their copy (createBitmap)', r'^(?!.*BlitImage).*GfxTinyGL::createBitmap'),
    ('bitmaps: TinyGL blit images (converted copy, line lists)', r'BlitImage'),
    ('bitmaps: 16-bit pixels as loaded', r'BitmapData::|Bitmap::'),
    ('textures: TinyGL texel buffers', r'TexelBuffer|glopTexImage'),
    ('textures: material source data', r'MaterialData|Material::|GfxTinyGL::createTexture'),
    ('LAB archives: file tables', r'Lab::|ResourceLoader::ResourceLoader'),
    ('resource cache of raw files', r'putIntoCache|openNewStreamFile'),
    ('keyframe animations', r'Keyframe|Animation'),
    ('models', r'Model|Mesh'),
    ('costumes, actors, sets', r'Costume|Actor|Set::|Sector|ObjectState|Chore'),
    ('sound', r'Imuse|McmpMgr|SoundDesc|Audio::|Sound|Vima'),
    ('movies (SMUSH)', r'Smush|Blocky|MoviePlayer'),
    ('fonts', r'Font|FT_|ft_|TTF'),
    ('SDL backend surfaces (host only)', r'SDL_|SurfaceSdl'),
    ('small allocations below the massif threshold', r'^[^;]*; in \d+ places'),
    ('Lua state: scripts, tables, strings, and objects made by scripts', r'Grim::lua|luaM_|luaD_|luaS_|luaH_|luaF_|luaV_|luaC_|LuaBase|Lua_V1|Lua_Remastered|Grim::Load|lundump|lstring|ltable|Grim::insert|Grim::newone|hashnodecreate|rehash'),
    ('ScummVM core, GUI, other', r'.'),
]

def parse(path):
    snaps = []; cur = None; stack = []
    for line in open(path, errors='replace'):
        line = line.rstrip('\n')
        if line.startswith('snapshot='):
            cur = {'n': int(line[9:]), 'leaves': []}; snaps.append(cur); stack = []
        elif line.startswith('mem_heap_B='):
            cur['heap'] = int(line[11:])
        elif line.startswith('time='):
            cur['time'] = int(line[5:])
        else:
            m = re.match(r'( *)n(\d+): (\d+) (.*)', line)
            if not m or cur is None: continue
            depth = len(m.group(1)); kids = int(m.group(2)); size = int(m.group(3)); fn = m.group(4)
            stack = stack[:depth] + [fn]
            if kids == 0:
                cur['leaves'].append((size, ' ; '.join(stack)))
    return snaps

def split(s):
    part = collections.Counter()
    for size, chain in s['leaves']:
        if 'below massif' in chain.split(' ; ')[-1] and 'threshold' in chain.split(' ; ')[-1]:
            pass
        for name, rx in RULES:
            if re.search(rx, chain):
                part[name] += size; break
    print('snapshot %d: heap %.1f MB' % (s['n'], s['heap'] / 1e6))
    for n, c in part.most_common():
        print('  %6.2f MB  %s' % (c / 1e6, n))

snaps = parse(sys.argv[1])
print('heap by snapshot (MB):', ' '.join('%d:%.0f' % (s['n'], s['heap'] / 1e6) for s in snaps))
want = [int(a) for a in sys.argv[2:]]
if not want:
    peak = max(snaps, key=lambda s: s['heap'])
    late = min(snaps[len(snaps) // 3:], key=lambda s: s['heap'])
    want = [peak['n'], late['n'], snaps[-1]['n']]
for s in snaps:
    if s['n'] in want: split(s)
