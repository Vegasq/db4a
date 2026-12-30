#ifndef DB4A_FRAME_CLOCK_H
#define DB4A_FRAME_CLOCK_H
#include "hal.h"
#include "psg.h"

/* At most half a second of cover for a blocking software display.
 * Ordinary displays need only the two device buffers. */
static inline unsigned audio_reserve(double draw_ms, unsigned block) {
    if (!block || draw_ms < 1000.0 / PAL_HZ) return 0;
    if (draw_ms > 500) draw_ms = 500;
    return (unsigned)(draw_ms * PSG_RATE * 2 * sizeof(int16_t) / 1000);
}

/* Wall time in milliseconds. Advance once per simulated frame, regardless
 * of whether the display can present it before the next tick. */
static inline int frame_due_for_display(double *deadline, double now,
                                        unsigned queued, unsigned block, unsigned reserve) {
    const double period = 1000.0 / PAL_HZ;
    *deadline += period;
    /* Don't replay seconds of missed time after a window drag or suspend. */
    if (now - *deadline > 1000) *deadline = now + period;
    if (now >= *deadline) return 0;
    /* A slow present can block longer than our normal audio cushion.
     * Fill the shortfall before committing to another one. */
    if (reserve && queued && queued < reserve + 2 * block) {
        *deadline = now;
        return 0;
    }
    /* The sound device and the system clock drift independently. Keep
     * two to four device buffers queued with small changes to the wait. */
    if (block && queued < reserve + 2 * block) *deadline -= 1;
    if (block && queued > reserve + 4 * block) *deadline += 1;
    return 1;
}
#endif
