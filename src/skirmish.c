/* Map order is part of saves and input logs. The first six entries use
 * complete two-sided scenarios. The rest use independent deployments. */
#include "skirmish.h"
#include "menus.h"
#include "m68k.h"
#include <stdio.h>

struct skirmish_config skirmish;
const char *const house_names[] = {"HARKONNEN", "ATREIDES", "ORDOS"};

/* Packed tiles have a 64-cell stride even on the compact grids. Store
 * local positions here. The scenario reader adds the world origin. */
#define TILE(x, y) ((y) * 64 + (x))
struct map {
    const char *name;
    unsigned grid, start, base, worm;
    uint32_t stream;
    unsigned human, cpu;
};

static const struct map maps[] = {
    {"BASALT RIDGE",  3, 2513,  280, 0, 0x57370, 1, 0}, /* SCENA003 */
    {"SPICE BASIN",  21,  817, 3924, 0, 0x5a742, 0, 2}, /* SCENH003 */
    {"DUST VALLEY",  12, 3436,  531, 0, 0x5dee4, 2, 1}, /* SCENO003 */
    {"RED MESA",      5, 1011, 2695, 0, 0x57a8e, 1, 2}, /* SCENA005 */
    {"STONE PASS",   23,  785, 3625, 0, 0x5af0e, 0, 1}, /* SCENH005 */
    {"DEEP DESERT",  14, 2763,  105, 0, 0x5e7d4, 2, 0}, /* SCENO005 */
    /* Compact maps, no sandworms. */
    {"SPLIT CRAG",    1, TILE( 9,20), TILE(17, 5), .worm = 0},
    {"LOW DUNES",     2, TILE(19,27), TILE( 3, 2), .worm = 0},
    {"TWIN PEAKS",   10, TILE(20,25), TILE( 7, 7), .worm = 0},
    {"DRY WASH",     11, TILE( 4,27), TILE(21, 3), .worm = 0},
    {"SOUTH SPUR",   19, TILE(21, 6), TILE(27,26), .worm = 0},
    {"SAND HOOK",    20, TILE(19,11), TILE(27,27), .worm = 0},
    {"IRON BLUFF",    4, TILE(55,19), TILE( 6,39), .worm = 2080},
    {"WIND GAP",      6, TILE(14,48), TILE(54,17), .worm = 1952},
    {"HIGH DESERT",   7, TILE(11,17), TILE(57,51), .worm = 2017},
    {"LONG MARCH",    8, TILE(56,48), TILE( 6, 5), .worm = 1952},
    {"DUST TRAIL",   13, TILE(31,56), TILE(57, 5), .worm = 2080},
    {"WORM RUN",     15, TILE(14,49), TILE(53, 5), .worm = 1951},
    {"RIFT VALLEY",  16, TILE( 6,15), TILE(44,56), .worm = 2080},
    {"SPICE ROAD",   17, TILE(39, 6), TILE(10,56), .worm = 2147},
    {"SAND SEA",     22, TILE(21, 6), TILE(54,51), .worm = 2080},
    {"NORTH WALL",   24, TILE(29, 5), TILE(19,56), .worm = 2016},
    {"EAST REACH",   25, TILE( 6, 7), TILE(56,39), .worm = 2019},
    {"LAST STAND",   27, TILE(48, 6), TILE( 6,52), .worm = 1955},
    /* Grids without campaign scenarios. */
    {"LOST BASIN",    9, TILE(57, 8), TILE(17,56), .worm = 2140},
    {"SILENT ERG",   18, TILE(54, 8), TILE( 6,56), .worm = 1950},
    {"FAR RIDGE",    26, TILE(13,10), TILE(57,56), .worm = 1955},
};
_Static_assert(sizeof maps / sizeof *maps == SKIRMISH_MAPS, "map count");

const char *skirmish_map_name(unsigned map) {
    return map < SKIRMISH_MAPS ? maps[map].name : "";
}

int skirmish_valid(int map, int player, int enemy) {
    return (unsigned)map < SKIRMISH_MAPS && (unsigned)player < SKIRMISH_HOUSES &&
           (unsigned)enemy < SKIRMISH_HOUSES && player != enemy;
}

int skirmish_start(int map, int player, int enemy) {
    if (menus_screen() != MENU_TITLE || !menus_ready() || skirmish.active ||
        !skirmish_valid(map, player, enemy)) return 0;
    skirmish = (struct skirmish_config){1, map, player, enemy, 0};
    menus_cancel();
    printf("skirmish: %s, %s vs %s\n", maps[map].name, house_names[player], house_names[enemy]);
    return 1;
}

uint32_t skirmish_terrain(unsigned map) {
    return m68k_read32(0x1b276 + 4 * (maps[map].grid - 1));
}

uint16_t skirmish_yard(unsigned map, int enemy) {
    return enemy ? maps[map].base : maps[map].start;
}

uint32_t skirmish_scenario(void) { return maps[skirmish.map].stream; }

uint16_t skirmish_owner(uint16_t house) {
    if (skirmish.active && maps[skirmish.map].stream) {
        if (house == maps[skirmish.map].human) return skirmish.player;
        if (house == maps[skirmish.map].cpu) return skirmish.enemy;
    }
    return house; /* Sandworms keep their neutral owner. */
}

/* For a custom layout A2 is a byte offset into these records, starting at
 * zero. Derive them from the saved map and houses even when resuming in
 * the middle of scenario loading. No guest RAM or persistent buffer needed.
 * Use the game's normal readers for spawning, team orders and production. */
#define HOUSE(h, brain, limit) \
    (0x251 + ((h) << 8)), 0, (0x243 + ((h) << 8)), 0, \
    (0x242 + ((h) << 8)), brain, (0x24d + ((h) << 8)), limit
#define UNIT(id, h, type, tile, action) 0x800 + (id), h, type, 256, tile, 128, action
#define BUILDING(id, h, type, tile) 0x949, id, h, type, 256, tile

uint16_t skirmish_field(uint32_t cursor) {
    const struct map *m = &maps[skirmish.map];
    if (m->stream) return m68k_read16(cursor);

    unsigned p = skirmish.player, e = skirmish.enemy;
    unsigned home = m->start, yard = m->base;
    /* A six-by-four rock shelf with a clear south edge for both exits. */
    unsigned wind = yard - 2, silo = yard + 2;
    unsigned refinery = yard + TILE(-2, 2), factory = yard + TILE(1, 2), production = 3;
    unsigned guards[] = {yard + TILE(-2, -1), yard + TILE(0, -1), yard + TILE(3, -1),
                         yard - 3, yard + 4, yard + TILE(-3, 2), yard + TILE(4, 2)};
    if (m->grid == 1) {
        /* Only one 3x2 footprint in the north. Reserve it for harvesting
         * and train infantry at the house's barracks. */
        wind = TILE(14,6);
        silo = TILE(15,8);
        refinery = TILE(20,5);
        factory = TILE(12,8);
        production = e == 0 ? 7 : 10;
        guards[4] = TILE(23,5);
        guards[5] = TILE(14,9);
    } else if (m->grid == 19) {
        /* Wrap around the mountain bordering the southern spice field. */
        wind = TILE(29,26);
        silo = TILE(27,24);
        refinery = TILE(24,26);
        factory = TILE(26,28);
        guards[1] = TILE(26,25);
        guards[3] = TILE(23,24);
        guards[5] = TILE(25,29);
    }
    const uint16_t words[] = {
        4, skirmish_terrain(skirmish.map) >> 31, 5, home, 6, home,
        0x153, m->grid,
        HOUSE(e, 'C', 24), HOUSE(p, 'H', 40),
        0x701, e, 'N', 'F', 3, 4,
        0x702, e, 'N', 'W', 3, 5,
        0x703, e, 'N', 'F', 3, 5,
        0x704, e, 'N', 'W', 3, 4,
        UNIT(1, e, 5, guards[0], 8),
        UNIT(2, e, 5, guards[1], 4),
        UNIT(3, e, 15, guards[2], 8),
        UNIT(4, e, 15, guards[3], 4),
        UNIT(5, e, 3, guards[4], 3),
        UNIT(6, e, 15, guards[5], 4),
        UNIT(7, e, 15, guards[6], 4),
        UNIT(8, p, 4, home + TILE(-2, -1), 3),
        UNIT(9, p, 2, home + TILE(0, -1), 3),
        UNIT(10, p, 4, home + TILE(3, -1), 3),
        UNIT(11, p, 15, home - 3, 3),
        UNIT(12, p, 15, home + 4, 3),
        UNIT(13, p, p == 2 ? 14 : 13, home + TILE(-3, 2), 3),
        UNIT(14, p, p == 2 ? 14 : 13, home + TILE(4, 2), 3),
        BUILDING(1, e, 8, yard),
        BUILDING(2, e, 9, wind),
        BUILDING(3, e, 17, silo),
        BUILDING(4, e, production, factory),
        BUILDING(5, e, 12, refinery),
        BUILDING(6, p, 8, home),
        m->worm ? 0x80f : 0xffff, 3, 25, 256, m->worm, 128, 4,
        0xffff
    };
    return cursor < sizeof words ? words[cursor / 2] : 0xffff;
}
