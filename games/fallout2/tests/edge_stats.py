#!/usr/bin/env python3
# Check the production scroll edge path with a wrapping cycle clock.
from pathlib import Path
import subprocess, tempfile

source = Path('engine/map.cc').read_text()
pos = source.index('struct CeScrollStats')
profile = source[pos:source.index('#endif', pos)]
start = source.index('static void isoWindowRefreshRectGame(Rect* rect)\n{')
renderer = source[start:source.index('\n}', start)+2]
assert 'gCeScroll.' in renderer, 'No edge stage counters'
code = r"""
#include <cassert>
#include <stdint.h>
#define CONFIG_ARCH_PERF_EVENTS 1
uint32_t now = 0xfffffff8u;
uint32_t up_perf_gettime() { return now; }
struct Rect { int left, top, right, bottom; } gIsoWindowRect{0,0,31,31};
unsigned char gIsoWindowBuffer[1024];
int gElevation, order;
int rectIntersection(Rect* a, Rect*, Rect* out) { *out=*a; return a->left>31 ? -1 : 0; }
int rectGetWidth(Rect* r) { return r->right-r->left+1; }
int rectGetHeight(Rect* r) { return r->bottom-r->top+1; }
void bufferFill(unsigned char*,int,int,int,int) { now+=3; order=1; }
void tileRenderFloorsInRect(Rect*,int) { now+=7; order=10*order+2; }
void _obj_render_pre_roof(Rect*,int) { now+=11; order=10*order+3; }
void tileRenderRoofsInRect(Rect*,int) { now+=13; order=10*order+4; }
void _obj_render_post_roof(Rect*,int) { now+=17; order=10*order+5; }
""" + profile + renderer + r"""
int main() {
    Rect off{40,0,50,5};
    isoWindowRefreshRectGame(&off);
    assert(!order && !gCeScroll.strips);
    for (int i=1;i<=2;++i) {
        isoWindowRefreshRectGame(&gIsoWindowRect);
        assert(order==12345 && gCeScroll.strips==i);
        assert(gCeScroll.clear==3*i && gCeScroll.floors==7*i);
        assert(gCeScroll.preRoof==11*i && gCeScroll.roofs==13*i);
        assert(gCeScroll.postRoof==17*i);
    }
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe = tmp + '/edge'
    subprocess.run(['g++','-Os','-x','c++','-','-o',exe], input=code, text=True, check=True)
    subprocess.run([exe], check=True)
print('PASS: edge stages, draw order, wrap, rejected strip, two-strip accumulation')
