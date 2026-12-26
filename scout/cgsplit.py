#!/usr/bin/env python3
"""Split a callgrind dump by part of the engine, from the exclusive cost of each function
(its source file and name decide the part), and print the inclusive cost and call count of
a few entry points.

usage: cgsplit.py <callgrind.out.N> <frames in the window>
"""
import re, sys, collections

PARTS = [  # first match wins: (part, regex on "file|function")
    ('TinyGL rasteriser (spans, pixels)', r'graphics/tinygl/(ztriangle|zline|zbuffer|texelbuffer|pixelbuffer)'),
    ('TinyGL blit of bitmaps (zblit)', r'graphics/tinygl/zblit'),
    ('TinyGL dirty rectangles, draw-call queue', r'graphics/tinygl/zdirtyrect'),
    ('TinyGL transform, clip, light, API', r'graphics/tinygl/'),
    ('Lua garbage collector', r'engines/grim/lua/(lgc|lstring|ltable|lfunc|lmem)\.'),
    ('Lua interpreter and script opcodes', r'engines/grim/(lua/|lua[_.]|remastered/lua)'),
    ('video codec (SMUSH Blocky16, VIMA)', r'engines/grim/movie/'),
    ('sound: iMuse, VIMA/MCMP decode', r'engines/grim/(imuse/|sound|emi/sound)'),
    ('sound: mixer, rate conversion', r'/audio/'),
    ('animation, models, costumes, actors', r'engines/grim/(costume/|keyframe|animation|model|actor|costume|sprite|set|sector|material|colormap|object)'),
    ('grim renderer glue (gfx_tinygl, bitmaps, text)', r'engines/grim/'),
    ('maths (matrix, vector, quaternion)', r'/math/'),
    ('ScummVM graphics (surface, blit, fonts)', r'/graphics/'),
    ('ScummVM core (streams, strings, events)', r'/(common|backends|base|engines)/'),
    ('scout hook', r'scout/hook\.cpp'),
    ('SDL', r'SDL'),
    ('libc: memcpy, memset, malloc', r'(libc|glibc|ld-linux|memset|memcpy|memmove|malloc|free)'),
    ('libm, libgcc, libstdc++', r'(libm|libgcc|libstdc)'),
]
ENTRY = ['GrimEngine::updateDisplayScene', 'GrimEngine::doFlip', 'GrimEngine::luaUpdate', 'Grim::lua_collectgarbage',
         'GrimEngine::updateActors', 'GrimEngine::drawNormalMode', 'GfxTinyGL::flipBuffer', 'TinyGL::presentBuffer',
         'Audio::MixerImpl::mixCallback', 'Imuse::callback', 'SmushDecoder::decodeNextFrame', 'Blocky16::decode',
         'DefaultTimerManager::handler', 'copyRectToScreen', 'SurfaceSdlGraphicsManager::updateScreen',
         'GfxTinyGL::drawBitmap', 'GfxTinyGL::drawModelFace', 'Actor::draw', 'GfxTinyGL::drawDepthBitmap',
         'GfxTinyGL::drawMovieFrame', 'Costume::animate', 'Set::drawBackground', 'GfxTinyGL::clearScreen', 'GfxTinyGL::drawShadowPlanes']


def parse(path):
    names = {}  # ("fl"/"fn"/"ob", id) -> name

    def name(kind, s):
        m = re.match(r'\((\d+)\)(?: (.*))?$', s)
        if not m:
            return s
        if m.group(2) is not None:
            names[(kind, m.group(1))] = m.group(2)
        return names.get((kind, m.group(1)), '?')

    excl = collections.Counter()      # (file, fn) -> Ir
    incl = collections.Counter()      # fn -> Ir, from call lines (callee inclusive cost), plus its own
    calls = collections.Counter()
    fl = fn = ob = ''
    cfn = None
    incall = 0
    for line in open(path, errors='replace'):
        line = line.rstrip('\n')
        if not line:
            continue
        c = line[0]
        if c.isdigit() or c in '+-*':
            p = line.split()
            if len(p) < 2:
                continue
            cost = int(p[1])
            if incall:
                incall = 0
                incl[cfn] += cost
            else:
                excl[(fl or ob, fn)] += cost
            continue
        k, _, v = line.partition('=')
        if k in ('fl', 'fi', 'fe'):
            fl = name('fl', v)
        elif k == 'fn':
            fn = name('fn', v)
        elif k == 'ob':
            ob = name('ob', v)
        elif k == 'cfn':
            cfn = name('fn', v)
        elif k in ('cfi', 'cfl'):
            name('fl', v)
        elif k == 'cob':
            name('ob', v)
        elif k == 'calls':
            calls[cfn] += int(v.split()[0])
            incall = 1
    return excl, incl, calls


def main():
    path, frames = sys.argv[1], int(sys.argv[2])
    excl, incl, calls = parse(path)
    total = sum(excl.values())
    part = collections.Counter()
    top = collections.defaultdict(collections.Counter)
    for (fl, fn), c in excl.items():
        key = fl + '|' + fn
        for p, rx in PARTS:
            if re.search(rx, key):
                break
        else:
            p = 'other'
        part[p] += c
        top[p][fn] += c
    print('%s: %.1f M instructions, %d frames, %.2f M a frame' % (path.split('/')[-1], total / 1e6, frames, total / 1e6 / frames))
    for p, c in part.most_common():
        if c < total / 1000:
            continue
        print('  %5.1f%%  %7.2f M/frame  %s' % (100 * c / total, c / 1e6 / frames, p))
        if '-v' in sys.argv:
            for fn, cc in top[p].most_common(4):
                print('            %6.2f M/frame  %s' % (cc / 1e6 / frames, fn[:110]))
    print('  entry points (inclusive; a recursive function counts double):')
    for e in ENTRY:
        for fn in incl:
            if e in fn and incl[fn] > total / 500:
                print('    %7.2f M/frame  %8d calls  %8.0f Ir/call  %s' % (incl[fn] / 1e6 / frames, calls[fn], incl[fn] / max(1, calls[fn]), fn[:90]))


main()
