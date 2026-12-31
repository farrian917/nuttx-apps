/**
 * @file genesis_musashi.h
 * @brief Start a 68000 session using a caller-owned cartridge image.
 */

#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef GENESIS_FAST_DISPATCH
/** @brief Invalidate every instruction slot on cartridge load or removal. */
void genesis_dispatch_reset(size_t size);
#endif

/**
 * @brief Run the emulated 68000 with the current cartridge profile.
 * @param rom Borrowed big-endian image, valid until the call returns.
 * @param len Image size in bytes.
 * @param fbdev Framebuffer path for interactive playback.
 * @return Zero on success, GENESIS_RETURN_MENU for a long Start press, or an
 *     error.
 */
int genesis_run(const uint8_t *rom, size_t len, const char *fbdev);
