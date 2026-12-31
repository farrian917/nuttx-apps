/**
 * @file genesis_render.h
 * @brief Framebuffer lifetime, frame presentation and profiling interfaces.
 */

#ifndef GENESIS_RENDER_H
#define GENESIS_RENDER_H
#include <stdint.h>

/**
 * @brief Print scanout synchronization counters when enabled.
 */
void genesis_scan_report(void);

/**
 * @brief Restore the original scanout page and release display resources.
 * @note A pending LTDC reload can defer freeing the spare page.
 */
void genesis_render_close(void);

/**
 * @brief Select a diagnostic layer view, falling back to the composite view.
 */
void genesis_render_set_view(unsigned view);

/**
 * @brief Compose one frame and present it at the requested deadline.
 * @param device NuttX framebuffer device path.
 * @param ready Optional pacing callback used by interactive playback.
 * @param arg Opaque context passed to the callback.
 * @return Zero on success or a negative value on display failure.
 */
int genesis_render_paced(const char *device, void (*ready)(void *), void *arg);

/**
 * @brief Render the current VDP state without a pacing callback.
 */
int genesis_render_snapshot(const char *device);

/**
 * @brief Print accumulated rendering costs by stage.
 *
 * V9.6: per-stage rendering/DMA2D profiling
 */
void genesis_render_print_perf(void);

#endif /* GENESIS_RENDER_H */
