/** @file combat.inc
 *  @brief Enter combat via the game handler and check return to the exterior.
 *  Included only by the disposable host session, walking until AP runs out.
 */
#include <unistd.h>
#include "mouse.h"
namespace fallout {
static int combatPipe;
static int initialAp;
static int polls;
void combatClick(int sample)
{
    polls = sample;
    if (sample == 8) {
        initialAp = gDude->data.critter.combat.ap;
        _mouse_set_position(222, 295);
    }
    if (sample == 15 && write(combatPipe, "J", 1) != 1) {
        _Exit(10);
    }
    if (sample > 600) {
        _Exit(12);
    }
}
void checkCombat(int fd)
{
    extern int floorLocks, floorTransforms, floorFids, floorDraws;
    floorLocks = floorTransforms = floorFids = floorDraws = 0;
    extern int gridVisits;
    extern unsigned combatWorldHash();
    gridVisits = 0;
    combatPipe = fd;
    int start = gDude->tile;
    gameHandleKey(KEY_LOWERCASE_A, false);
    bool returned = !isInCombat() && start == 17488 && gDude->tile == 18496;
    fprintf(stderr, "COMBAT start=%d end=%d returned=%d polls=%d initial_ap=%d",
        start, gDude->tile, returned, polls, initialAp);
    fprintf(stderr, " locks_floor=%d transforms=%d fids=%d draws=%d", floorLocks, floorTransforms, floorFids, floorDraws);
    fprintf(stderr, " visits=%d hash=%08x", gridVisits, combatWorldHash());
#ifdef HAVE_STATS
    fprintf(stderr, " no_key=%u event=%u animation=%u poll_ns=%u dispatch_ns=%u present_ns=%u wait_ns=%u\n",
        gCeCombatNoKey.frames, gCeCombatEvent.frames, gCeCombatAnimation.frames,
        gCeCombatNoKey.poll, gCeCombatNoKey.dispatch, gCeCombatNoKey.present, gCeCombatNoKey.wait);
    bool measured = gCeCombatNoKey.frames + gCeCombatEvent.frames == polls - 1
        && initialAp == 9 && gCeCombatEvent.frames >= 2
        && gCeCombatNoKey.poll && gCeCombatNoKey.dispatch && gCeCombatNoKey.present && gCeCombatNoKey.wait;
#else
    fprintf(stderr, " missing combat phase counters\n");
    bool measured = false;
#endif
    fflush(stderr);
    _Exit(returned && measured && floorLocks > 0 && floorFids > 0 && floorFids <= floorTransforms && gridVisits > 0 && gridVisits < 130000 ? 0 : 11);
}
} // namespace fallout