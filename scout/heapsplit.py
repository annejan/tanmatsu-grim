#!/usr/bin/env python3
"""Split heaptrack's peak (heaptrack_print --flamegraph-cost-type peak -F file) by part of the engine.
The first rule that matches anywhere in the stack wins."""
import sys, re, collections
RULES = [
    ('z-bitmaps as RGBA32 (createBitmap, format 5)', r'GfxTinyGL::createBitmap.*(?!)'),  # filled in below by line number
    ('TinyGL blit images (bitmaps, z-bitmaps, fonts: surface + RLE lines)', r'TinyGL::BlitImage|tglUploadBlitImage'),
    ('bitmaps: pixel data loaded from .bm/.zbm', r'BitmapData::|Bitmap::'),
    ('TinyGL textures (texel buffers)', r'TexelBuffer|gl_TexImage2D|glopTexImage|GfxTinyGL::createTexture|TinyGL::.*[Tt]exture'),
    ('materials: texture source data (.mat)', r'MaterialData|Material::'),
    ('TinyGL frame, depth and stencil buffers', r'FrameBuffer::FrameBuffer|genOffscreenBuffer|GLContext::init'),
    ('TinyGL draw-call queue, dirty rectangles', r'DrawCall|LinearAllocator|zdirtyrect|issueDrawCall'),
    ('TinyGL other', r'TinyGL::|gl_malloc|gl_zalloc'),
    ('resource cache of raw files (openNewStreamFile cache=true)', r'putIntoCache|ResourceLoader::openNewStreamFile'),
    ('LAB archives: file tables', r'Lab::open|Lab::parse|ResourceLoader::ResourceLoader'),
    ('Lua state: scripts, tables, strings', r'Grim::lua|Grim::luaM_|luaD_|luaS_|luaH_|luaF_|luaV_|luaC_|LuaBase|Lua_V1::|Lua_Remastered'),
    ('models (.3do)', r'Model::|ModelNode|Mesh::|MeshFace'),
    ('keyframe animations (.key)', r'Keyframe|Animation'),
    ('costumes, actors, sets', r'Costume|Actor|Set::|Sector|ObjectState|Chore'),
    ('sound: iMuse, tracks, decode buffers', r'Imuse|McmpMgr|SoundDesc|Audio::|Sound'),
    ('movies (SMUSH)', r'Smush|Blocky|MoviePlayer'),
    ('fonts (TrueType, FreeType)', r'Font|FT_|ft_|TTF'),
    ('text, localisation table', r'Localizer|TextObject|Commentary'),
    ('ScummVM core, GUI, config, SDL backend', r'.'),
]
part = collections.Counter(); total = 0
for line in open(sys.argv[1]):
    stack, _, cost = line.rstrip().rpartition(' ')
    try: cost = int(cost)
    except ValueError: continue
    total += cost
    if 'GfxTinyGL::createBitmap' in stack and 'BlitImage' not in stack and 'tglUploadBlitImage' not in stack:
        part['bitmaps converted in createBitmap (z-bitmaps as RGBA32)'] += cost; continue
    for name, rx in RULES[1:]:
        if re.search(rx, stack):
            part[name] += cost; break
print('peak heap %.1f MB' % (total / 1e6))
for n, c in part.most_common():
    print('  %6.2f MB  %4.1f%%  %s' % (c / 1e6, 100 * c / total, n))
