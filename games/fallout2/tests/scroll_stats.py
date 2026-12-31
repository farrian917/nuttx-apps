#!/usr/bin/env python3
# Exercise production mapScroll with deterministic cycle costs and a wrapping DWT.
from pathlib import Path
import subprocess, tempfile

source = Path('engine/map.cc').read_text()
start = source.index('int mapScroll(')
end = source.index('\n}', start) + 2
profile = source.find('struct CeScrollStats')
code = r"""
#include <cassert>
#include <stdint.h>
#include <cstring>
#define CONFIG_ARCH_PERF_EVENTS 1
static uint32_t now = 0xffffff00u, shift = 100000;
uint32_t up_perf_gettime() { return now; }
int gIsoWindowScrollTimestamp, gCenterTile, gElevation, gIsoWindow;
int elapsed = 32;
bool blocked = false;
int getTicksSince(int) { return elapsed; }
int getTicks() { return 100; }
void gameMouseObjectsHide() { now += 100; }
void tileToScreenXY(int, int* x, int* y, int) { *x = *y = 0; }
int tileFromScreenXY(int,int,int) { return 1; }
int tileSetCenter(int,int) { return blocked ? -1 : 0; }
struct Rect { int left, top, right, bottom; } gIsoWindowRect = {0,0,63,39};
void rectCopy(Rect* a, Rect* b) { *a = *b; }
int screenGetWidth() { return 64; }
int screenGetVisibleHeight() { return 40; }
unsigned char gIsoWindowBuffer[64*40];
void ce_memmove(void* d, void* s, int n) { memmove(d,s,n); now += shift; }
void _map_scroll_refresh(Rect*) { now += 5000000; }
void windowRefresh(int) { now += 6999900; }
"""
if profile >= 0:
    code += source[profile:source.index('#endif', profile)]
code += source[start:end] + r"""
int main() {
    assert(mapScroll(1,0) == -2);
    elapsed = 33;
    blocked = true;
    assert(mapScroll(1,0) == -1);
    blocked = false;
    assert(mapScroll(1,0) == 0);
    assert(gCeScroll.steps == 1 && gCeScroll.overBudget == 0);
    assert(gCeScroll.peak == 16000000);
    ++shift;
    assert(mapScroll(-1,0) == 0);
    assert(gCeScroll.steps == 2 && gCeScroll.overBudget == 1);
    assert(gCeScroll.peak == 16000040 && gCeScroll.setup == 200);
    assert(gCeScroll.move == 8000040 && gCeScroll.edge == 10000000);
    assert(gCeScroll.refresh == 13999800 && gCeScroll.blocked == 1);
    assert(gCeScroll.throttled == 1);
}
"""
assert profile >= 0, 'No SWD-visible scroll phase accounting'
with tempfile.TemporaryDirectory() as tmp:
    exe = tmp + '/scroll'
    subprocess.run(['g++','-O2','-x','c++','-','-o',exe], input=code, text=True, check=True)
    subprocess.run([exe], check=True)
print('PASS: scroll phase accounting, DWT wrap, blocked, throttle, deadline')
