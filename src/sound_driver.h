#ifndef DB4A_SOUND_DRIVER_H
#define DB4A_SOUND_DRIVER_H
#include "z80.h"

/* Installed by the hardware layer. The reference core stays independent. */
void sound_driver_init(const uint8_t *ram);
unsigned sound_driver_step(void);
unsigned sound_driver_check(void);

#endif
