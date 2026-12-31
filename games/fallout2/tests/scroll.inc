/** @file scroll.inc
 *  @brief Check Narg exterior strip lighting against the original L8 sequence.
 *  Included only in the temporary host copy of map.cc.
 */
namespace fallout {
void checkScroll()
{
    extern int lightReads, keyProbes, artLocks, frameReads;
    keyProbes = artLocks = frameReads = 0;
    extern int floorSamples, floorFull, floorDraws;
    floorSamples = floorFull = floorDraws = 0;
    extern int floorLocks, floorTransforms, floorFids;
    floorLocks = floorTransforms = floorFids = 0;
    lightReads = 0;
    // CE_TEST_TWILIGHT=1 alternates dim and full light with a world refresh.
    bool twilight = getenv("CE_TEST_TWILIGHT") != nullptr;
    unsigned hash = 0;
    int steps = 0;
    int blocked = 0;
    int first = gCenterTile;
    for (int k = 0; k < 200; ++k) {
        if (twilight && k % 25 == 0) {
            lightSetAmbientIntensity(k % 50 == 0 ? 20000 : 65536, true);
        }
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
    fprintf(stderr, "FLOOR draws=%d full=%d samples=%d locks_floor=%d transforms=%d fids=%d\n", floorDraws, floorFull, floorSamples, floorLocks, floorTransforms, floorFids);
    fflush(stderr);
    bool parity = first == 17488 && gCenterTile == 17489 && hash == (twilight ? 0x39af1b85u : 0x6beb0243u);
    bool budget = floorLocks > 0 && floorFids > 0 && floorFids <= floorTransforms && floorFull > 0 && (!twilight || floorDraws > floorFull)
        && floorTransforms <= 250 && floorLocks >= floorDraws && floorLocks < 4 * floorDraws
        && floorSamples == 10 * (floorDraws - floorFull)
        && lightReads > 0 && lightReads < 10000
        // Cull off-strip floor origins before locking; read each remaining frame once.
        && artLocks > 0 && artLocks < (twilight ? 72000 : 65000)
        // Object bounds and pixels share the same locked frame.
        && frameReads > 0 && frameReads < (twilight ? 72000 : 70000)
        && keyProbes >= artLocks && keyProbes < 3 * artLocks;
    _Exit(parity && steps == 199 && blocked == 1 && budget ? 0 : 8);
}
} // namespace fallout