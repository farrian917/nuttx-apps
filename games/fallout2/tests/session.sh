#!/bin/bash
# Exercise actual quicksave -> mouse movement -> quickload in disposable storage.
set -euo pipefail
source_dir=$(realpath "$1")
cd "$(dirname "$0")/.."
work=$(mktemp -d);trap 'rm -rf "$work"' EXIT
mkdir -p "$work/data/SAVEGAME"
cp sd/*.cfg sd/*.ini "$work/"
for n in master.dat critter.dat;do test -s "$source_dir/$n";ln -s "$source_dir/$n" "$work/$n";done
export work
# Optional second argument --scroll exercises the renderer instead of save/load; --combat tests the player loop.
python3 - "$work" "${2:-}" <<'PY'
import sys,pathlib
root=pathlib.Path(sys.argv[1])
scroll = sys.argv[2] == '--scroll'
combat = sys.argv[2] == '--combat'
for n in (['combat','tile','object'] if combat else []) + ['main','character_selector','win32','svga'] + (['map','object','cache','art','tile'] if scroll else []):
 p=pathlib.Path('engine')/(n+'.cc');s=p.read_text()
 if n=='main':
  s=s.replace('int mainMenuRc = mainMenuWindowHandleEvents();','int mainMenuRc=MAIN_MENU_NEW_GAME;').replace('    while (_game_user_wants_to_quit == 0) {','    extern void capture(int); int frame=0; while (_game_user_wants_to_quit == 0) { capture(frame++);')
 if n=='character_selector':s=s.replace('int keyCode = inputGetInput();','int keyCode = KEY_LOWERCASE_T;',1)
 if n=='win32':s+='\nint main(int argc,char** argv){return ce_native_main(argc,argv); }\n'
 if n=='svga':s+='\n'+pathlib.Path('tests/session.inc').read_text()
 if combat and n=='svga':
  s=s.replace('if(f==4)', 'if(f==3){extern void checkCombat(int);checkCombat(fd[1]);} if(f==4)')
 if n=='combat':
  # The host clock reports ns rather than H743 cycles; only enable in this TU.
  s=s.replace('#include <nuttx/arch.h>', '\n#include <chrono>\nstatic unsigned up_perf_gettime(){return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();}')
  s='#define CONFIG_ARCH_PERF_EVENTS 1\n'+s
  pos=s.index('int keyCode = inputGetInput();',s.index('static int _combat_input()\n{'))
  s=s[:pos]+s[pos:].replace('int keyCode = inputGetInput();', 'extern void combatClick(int);\n        static int samples;\n        combatClick(++samples);\n        int keyCode = inputGetInput();',1)
  if 'gCeCombatNoKey' in s:
   s+="\n#define HAVE_STATS 1\n"
  s+='\n'+pathlib.Path('tests/combat.inc').read_text()
 if scroll and n=='svga':
  s=s.replace('if(f==4)', 'if(f==3){extern void checkScroll();checkScroll();} if(f==4)')
 if combat and n=='tile':
  # Hash once after combat, outside the measured input loop.
  s+="""
namespace fallout {
unsigned combatWorldHash()
{
    unsigned hash = 0;
    int pixels = gTileWindowPitch * gTileWindowHeight;
    for (int i = 0; i < pixels; ++i) {
        hash = hash * 31 + gTileWindowBuffer[i];
    }
    return hash;
}
}
"""
 if combat and n=='object':
  # Include cache fills as well as pre-roof iteration in the visit budget.
  s=s.replace('namespace fallout {','namespace fallout { int gridVisits;',1)
  for start in ('static const ObjectStrip* objectStripFor(', 'void _obj_render_pre_roof('):
   pos=s.index('{',s.index('for (int i =',s.index(start)))+1
   s=s[:pos]+' ++gridVisits;'+s[pos:]
 if scroll and n=='map':
  s+='\n'+pathlib.Path('tests/scroll.inc').read_text()
 if n=='cache':
  # Count entry-key probes in the actual lookup, not lock bookkeeping.
  import re
  start=s.rindex('static int cacheFindIndexForKey(')
  end=s.index('\n}',start)
  lookup=re.sub(r'cache->entries\[([^\]]+)\]->key', r'(++keyProbes, cache->entries[\1]->key)', s[start:end])
  s=s[:start]+'int keyProbes;\n'+lookup+s[end:]
 if n=='art':
  s=s.replace('namespace fallout {','namespace fallout { int artLocks, frameReads;',1)
  for name, counter in [('Art* artLock(', 'artLocks'), ('ArtFrame* artGetFrame(', 'frameReads')]:
   pos=s.index('{',s.index(name))+1
   s=s[:pos]+' ++'+counter+';'+s[pos:]
 if n=='tile':
  pos=s.index('void tileRenderFloorsInRect(')
  end=s.index('\n}',pos)
  grid=s[pos:end].replace('squareTileToScreenXY(', '(++floorTransforms, squareTileToScreenXY)(')
  grid=grid.replace('buildFid(', '(++floorFids, buildFid)(')
  s=s[:pos]+'int floorTransforms, floorFids;\n'+grid+s[end:]
  start=s.rindex('static void tileRenderFloor(')
  body=s[start:].replace('lightGetTileIntensity(elev,', '(++floorSamples, lightGetTileIntensity)(elev,')
  stop=body.index('\n}')
  body=body[:stop].replace('artLock(', '(++floorLocks, artLock)(')+body[stop:]
  ambient='int ambientIntensity = lightGetAmbientIntensity();'
  body=body.replace(ambient, ambient+' ++floorDraws; floorFull += ambientIntensity == LIGHT_INTENSITY_MAX;')
  s=s[:start]+'int floorSamples, floorFull, floorDraws, floorLocks;\n'+body
 if n=='object':
  s=s.replace('lightGetTileIntensity(', 'countedLight(')
  s=s.replace('namespace fallout {', '''namespace fallout {
int lightReads;
static int countedLight(int elevation, int tile) {
    ++lightReads;
    return lightGetTileIntensity(elevation, tile);
}
''',1)
 (root/p.name).write_text('// Modified temporary host test only.\n'+s)
PY
printf '%s\n' engine/*.cc port/io.cc | xargs -P 10 -n1 bash -c 'src=$0; n=${src##*/}; if test -f "$work/$n";then src=$work/$n;fi;g++ -std=gnu++17 -O1 -fno-strict-aliasing -Iport -iquote engine -Ithird_party/fpattern/include -include stdlib.h -include string.h -include math.h -c "$src" -o "$work/$n.o"'
gcc -Ithird_party/fpattern/include -c third_party/fpattern/src/fpattern.c -o "$work/pat.o"
cd "$work"
g++ *.o -pthread -lz -o ce
ulimit -c 0
timeout 40 ./ce </dev/null >session.log 2>&1 || { tail -c 800 session.log;exit 1; }
if [[ ${2:-} == --combat ]]; then
  grep -oE 'COMBAT start=.*' session.log
  exit 0
fi
if [[ ${2:-} == --scroll ]]; then
  grep -oE '(SCROLL start|FLOOR draws)=.*' session.log
  exit 0
fi
grep -oE '(SAVE rc|MOVED tile|LOAD rc|AFTER tile).*' session.log
test -s data/SAVEGAME/SLOT01/SAVE.DAT