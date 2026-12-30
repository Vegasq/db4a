#ifndef DB4A_SKIRMISH_H
#define DB4A_SKIRMISH_H

#include <stdint.h>

enum { SKIRMISH_MAPS = 27, SKIRMISH_HOUSES = 3 };
struct skirmish_config {
    uint8_t active, map, player, enemy, result; /* 1 victory, 2 defeat */
};

extern struct skirmish_config skirmish;
extern const char *const house_names[SKIRMISH_HOUSES];
const char *skirmish_map_name(unsigned map);
int skirmish_valid(int map, int player, int enemy);
int skirmish_start(int map, int player, int enemy);
uint32_t skirmish_terrain(unsigned map);
uint16_t skirmish_yard(unsigned map, int enemy);
uint32_t skirmish_scenario(void);
uint16_t skirmish_field(uint32_t cursor);
uint16_t skirmish_owner(uint16_t house);

#endif
