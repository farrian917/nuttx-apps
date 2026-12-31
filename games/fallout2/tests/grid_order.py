#!/usr/bin/env python3
"""Exercise production object grid construction, visibility and hit-test order."""
from pathlib import Path
import subprocess
import tempfile

src = Path('engine/object.cc').read_text()

def section(a, b):
    start = src.index(a)
    return src[start:src.index(b, start)]


def scan(name):
    start = src.index('int renderCount = 0;' if 'pre_roof' in name else 'for (int ', src.index(name))
    stop = src.index('ObjectListNode* objectListNode = hexGridTileIsValid', start)
    body = src[start:stop].replace('i++) {', 'i++) { ++visits;')
    return body + 'actual.push_back(tile);' + '}' * (body.count('{') - body.count('}')) + '\n'


code = r"""
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <vector>
struct { int left, top; } gObjectsUpdateAreaPixelBounds{0,0};
int gCenterTile, calls, failAt;
size_t bytes;
void* internal_malloc(size_t n) {
    if (++calls == failAt) return nullptr;
    bytes += n;
    return malloc(n);
}
#define internal_free free
#define TILE_SET_CENTER_FLAG_IGNORE_SCROLL_RESTRICTIONS 1
int tileSetCenter(int t, int) { gCenterTile=t; return 0; }
void tileToScreenXY(int, int* x, int* y, int) { *x=-16; *y=-8; }
int tileFromScreenXY(int x, int y, int) {
    return 10000 + (gCenterTile & 1 ? -x : x) + y * 3;
}
"""
code += section('static int _obj_offset_table_init();', 'static int _obj_render_table_init();')
code += section('static int gObjectsUpdateAreaHexWidth', '// 0x519620')
code += section('// 0x48CB88', '// 0x48CF8C')
code += 'int init() {\n' + section('    if (_obj_offset_table_init()', '    if (_obj_render_table_init()')
code += 'return 0; err: _obj_offset_table_exit(); return -1; }\n'
code += 'void cleanup() {\n'
if '_obj_order_table_exit();' in src:
    code += '_obj_order_table_exit();\n'
code += r"""
    _obj_offset_table_exit();
}
int main() {
    gObjectsUpdateAreaHexWidth=41;
    gObjectsUpdateAreaHexHeight=81;
    gObjectsUpdateAreaHexSize=41*81;
    for (failAt=1; failAt<=2; ++failAt) {
        calls=0;
        assert(init()==-1);
    }
    failAt=0;
    bytes=0;
    assert(init()==0);
    int upperLeftTile=20000;
    int excess=0;
    for (int parity : {0,1}) {
        for (int updateAreaHexWidth : {0,1,20,21,24,40,41}) {
            for (int updateAreaHexHeight : {0,1,30,41,42,48,71,72,80,81}) {
                std::vector<int> expected, actual;
                for (int y=0; y<updateAreaHexHeight; ++y) {
                    for (int x=0; x<updateAreaHexWidth; ++x) {
                        int shift = y==0 ? 0 : (y%2 ? 16 : -16);
                        expected.push_back(upperLeftTile + 36*y + (parity ? -1 : 1)*(32*x+shift));
                    }
                }
                std::sort(expected.begin(), expected.end());
                for (int repeat=0; repeat<2; ++repeat) {
                    actual.clear();
                    int visits=0;
"""
code += scan('void _obj_render_pre_roof(')
code += r"""
                    assert(actual==expected);
                    bool side = updateAreaHexWidth==21 && updateAreaHexHeight>=71 && updateAreaHexHeight<=80;
                    bool horizontal = updateAreaHexWidth==40 && updateAreaHexHeight==42;
                    bool damage = (updateAreaHexWidth==21 && updateAreaHexHeight==41)
                        || (updateAreaHexWidth==24 && updateAreaHexHeight==48);
                    if (repeat && (side || horizontal || damage)) {
                        assert(visits>0);
                        excess += visits - (int)expected.size();
                    }
                }
                if (updateAreaHexWidth==20 && updateAreaHexHeight==30) {
                    actual.clear();
"""
code += scan('int _obj_create_intersect_list(')
code += r"""
                    assert(actual==expected);
                }
            }
        }
    }
    cleanup();
    // A rebuilt grid must not reuse offsets from the first session.
    bytes=0;
    assert(init()==0);
    _offsetTable[0][0] = { 40000, 0, 0 };
    int parity=0, updateAreaHexWidth=21, updateAreaHexHeight=80, visits=0;
    std::vector<int> actual;
"""
code += scan('void _obj_render_pre_roof(')
code += r"""
    assert(actual.front()==upperLeftTile+40000);
    assert(visits==gObjectsUpdateAreaHexSize);
    cleanup();
    fprintf(stderr,"Grid order OK; both parities %zu bytes\n",bytes);
    fprintf(stderr,"Excess strip visits: %d\n",excess);
    return excess || bytes > 16u*gObjectsUpdateAreaHexSize ? 1 : 0;
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe = tmp + '/grid'
    subprocess.run(['g++', '-std=c++17', '-O2', '-fsanitize=address,undefined',
                    '-no-pie', '-x', 'c++', '-', '-o', exe], input=code, text=True, check=True)
    subprocess.run([exe], check=True)