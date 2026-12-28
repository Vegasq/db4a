#ifndef DB4A_GAME_DATA_H
#define DB4A_GAME_DATA_H

#include <stdint.h>

/* The C continuations, scripts and saves still use the game's 24-bit
 * pointers. Each range resolves to an independently linked resource. */
struct game_resource {
    uint32_t start, end;
    const uint8_t *bytes;
};
extern const struct game_resource game_resources[];
extern const unsigned game_resource_count;
extern const uint32_t game_data_end;
extern const uint16_t startup_sum;
/* Each element holds the 16-bit partial sum plus the carry in bit 16. */
extern const uint32_t startup_sums[];
extern const unsigned startup_first, startup_stride, startup_count;
uint8_t game_data_byte(uint32_t address);
uint16_t game_data_word(uint32_t address);

#endif
