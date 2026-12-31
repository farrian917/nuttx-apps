#!/usr/bin/env python3
"""Check production nested combat loops with a wrapping cycle clock."""
from pathlib import Path
import subprocess
import tempfile

src = Path('engine/combat.cc').read_text()
assert 'struct CeCombatStats' in src, 'missing combat accounting'
start = src.index('struct CeCombatStats')
end = src.index('// 0x422914', start)
code = r"""
#include <cassert>
#include <stdint.h>
#define CONFIG_ARCH_PERF_EVENTS 1
static uint32_t now = 0xfffffffeu;
uint32_t up_perf_gettime() { return now; }
struct Limiter {
    void mark() {}
    void throttle() { now += 999; }
} sharedFpsLimiter;
int _combat_turn_running, _game_user_wants_to_quit, _combat_end_due_to_load, _combat_free_move;
int gCombatState = 2, sample;
constexpr int COMBAT_STATE_0x02=2, COMBAT_STATE_0x08=8, DAM_KNOCKED_OUT=1, DAM_DEAD=2, DAM_LOSE_TURN=4;
constexpr int KEY_SPACE=32, KEY_RETURN=13;
struct Dude { struct { struct { struct {int results, ap;} combat; } critter; } data; } dude, *gDude=&dude;
enum class GameMode {kPlayerTurn};
struct ScopedGameMode { explicit ScopedGameMode(GameMode) {} };
void _process_bk() { now += 15999996; --_combat_turn_running; }
void renderPresent() { now += 5; }
int inputGetInput() { now += 10; return ++sample == 4 ? KEY_SPACE : sample == 2 ? KEY_RETURN : -1; }
void sfall_gl_scr_process_main() {}
bool _action_explode_running() { if (sample != 3) return false; _combat_turn_running=2; return true; }
void combatAttemptEnd() { now += 20000000; }
void _scripts_check_state_in_combat() {}
void gameHandleKey(int, bool) { now += 15999985; }
""" + src[start:end].replace('#endif', '', 1) + r"""
int main() {
    dude.data.critter.combat.ap=5;
    assert(_combat_input()==0 && sample==4);
    assert(gCeCombatNoKey.frames==1 && gCeCombatNoKey.peak==16000000 && !gCeCombatNoKey.overBudget);
    assert(gCeCombatNoKey.poll==10 && gCeCombatNoKey.dispatch==15999985);
    assert(gCeCombatNoKey.present==5 && gCeCombatNoKey.wait==999);
    assert(gCeCombatEvent.frames==1 && gCeCombatEvent.overBudget==1);
    assert(gCeCombatAnimation.frames==2 && gCeCombatAnimation.overBudget==2);
    assert(gCeCombatAnimation.poll==31999992 && !gCeCombatAnimation.dispatch);
    assert(gCeCombatAnimation.present==10 && gCeCombatAnimation.wait==1998);
}
"""
with tempfile.TemporaryDirectory() as work:
    exe = work + '/combat'
    subprocess.run(['g++', '-O2', '-fsanitize=undefined,address', '-no-pie',
                    '-x', 'c++', '-', '-o', exe], input=code, text=True, check=True)
    subprocess.run([exe], check=True)
print('PASS: no-key/event/animation, nested exclusion, deadline, wait and DWT wrap')
