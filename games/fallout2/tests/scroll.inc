/** @file scroll.inc
 *  @brief Check Narg exterior strip lighting against the original L8 sequence.
 *  Included only in the temporary host copy of map.cc.
 */
namespace fallout {
void checkScroll()
{
    extern int lightReads, keyProbes, artLocks, frameReads;
    keyProbes = artLocks = frameReads = 0;
    lightReads = 0;
    unsigned hash = 0;
    int steps = 0;
    int blocked = 0;
    int first = gCenterTile;
    for (int k = 0; k < 200; ++k) {
        // Bypass pacing only in this host probe, not the tile legality checks.
        gIsoWindowScrollTimestamp = getTicks() - 40;
        int rc = mapScroll(k % 4 < 2 ? 1 : -1, 0);
        if (rc == -1) {
            ++blocked;
        } else if (rc == 0) {
            ++steps;
            int pixels = screenGetWidth() * screenGetVisibleHeight();
            for (int i = 0; i < pixels; ++i) {
                hash = hash * 31 + gIsoWindowBuffer[i];
            }
        }
    }

    fprintf(stderr, "SCROLL start=%d end=%d hash=%08x steps=%d blocked=%d light=%d probes=%d locks=%d frames=%d\n",
        first, gCenterTile, hash, steps, blocked, lightReads, keyProbes, artLocks, frameReads);
    fflush(stderr);
    bool parity = first == 17488 && gCenterTile == 17489 && hash == 0x6beb0243;
    bool budget = lightReads > 0 && lightReads < 10000
        // Cull off-strip floor origins before locking; read each remaining frame once.
        && artLocks > 0 && artLocks < 65000
        // Object bounds and pixels share the same locked frame.
        && frameReads > 0 && frameReads < 70000
        && keyProbes >= artLocks && keyProbes < 3 * artLocks;
    _Exit(parity && steps == 199 && blocked == 1 && budget ? 0 : 8);
}
} // namespace fallout