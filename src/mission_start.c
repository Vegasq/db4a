/* $16BA4 installs the script descriptors and the four work RAM pools
 * before entering the campaign. Each pool initializer also doubles
 * as a reset when passed a null pointer. */
#include "skirmish.h"
#include "unit_internal.h"

enum {
    STAGE = 0xffc050, SCENARIO = 0xffc04c, LANGUAGE = 0xffc03c,
    FILENAME = 0xffd6d8, HOUSE_COUNT = 0xffdc08
};

typedef struct {
    uint32_t count, base;
    uint16_t size;
} Pool;

static const Pool buildings = {0xffd318, 0xffd4b4, 0x1bf2};
static const Pool teams = {0xffdc5c, TEAM_TABLE, 0x540};
static const Pool houses = {HOUSE_COUNT, HOUSE_TABLE, 0x1a4};
static const Pool units = {0xffdcbc, 0xffde58, 0x37c8};

static uint32_t pools(void) {
    uint32_t pc = m68k_cur_block;
    const Pool *pool = pc < 0x227b4 ? &buildings : pc < 0x2de28 ? &houses
                     : pc < 0x4313c ? &teams : &units;
    switch (pc) {
    case 0xb7fe: case 0x227b4: case 0x2de28: case 0x4313c:
        save(CPU.a[2]);
        if (pool == &houses) save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CPU.a[7] + (pool == &houses ? 12 : 8));
        CPU.d[0] = 0;
        m68k_write16(pool->count, 0);
        cmp32(CPU.a[2], 0);
        if (pool == &houses) return resume(84, CPU.z ? 0x227ce : 0x227c8);
        return resume(70, pc + (CPU.z ? 24 : 18));
    case 0xb810: case 0x227c8: case 0x2de3a: case 0x4314e:
        m68k_write32(pool->base, CPU.a[2]);
        flags_logic32(CPU.a[2]);
        return resume(20, pc + 6);
    case 0xb816: case 0x227ce: case 0x2de40: case 0x43154:
        flags_logic32(m68k_read32(pool->base));
        return resume(30, pc + (CPU.z ? 32 : 8));
    case 0xb81e: case 0x227d6: case 0x2de48: case 0x4315c:
        save(pool->size);
        CPU.d[0] = 0;
        push_long(0);
        push_long(m68k_read32(pool->base));
        return call(104, 0x49cd4, pc + 20);
    case 0xb832: case 0x227ea: case 0x2de5c: case 0x43170:
        CPU.a[7] += 12;
        return resume(16, pc + 4);
    case 0x227ee:
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(8, 0x227f0);
    case 0x227f0:
        push_word(CPU.d[3]);
        return call(38, 0x2291e, 0x227f8);
    case 0x227f8:
        CPU.a[7] += 2;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? 0x22806 : 0x22800);
    case 0x22800:
        m68k_write16(CPU.a[2] + 8, 10);
        flags_logic16(10);
        return resume(16, 0x22806);
    case 0x22806:
        word(3, add16(CPU.d[3], 1));
        cmp16(CPU.d[3], 6);
        return resume(30, cond_lt() ? 0x227f0 : 0x2280e);
    case 0xb836: case 0x2280e: case 0x2de60: case 0x43174:
        if (pool == &units) {
            m68k_write16(0xffc728, 1);
            m68k_write16(0xffc72c, 0);
        }
        result(pool->size);
        if (pool == &houses) CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(pool == &units ? 80 : pool == &houses ? 56 : 40);
    default: abort();
    }
}

static uint32_t localized_name(void) {
    switch (m68k_cur_block) {
    case 0x126c8:
        CPU.a[1] = m68k_read32(CPU.a[7] + 4);
        result(CPU.a[1]);
        return resume(30, CPU.z ? 0x126d0 : 0x126d4);
    case 0x126d0:
        CPU.a[0] = 0;
        return return_to_caller(24);
    case 0x126d4:
        CPU.d[0] = 14;
        push_long(14);
        push_long(CPU.a[1]);
        save(FILENAME);
        return call(92, 0x49db0, 0x126e6);
    case 0x126e6:
        CPU.a[7] += 12;
        m68k_write8(FILENAME + 8, 0);
        flags_logic8(0);
        save(0x126c6); /* "." */
        save(FILENAME);
        return call(116, 0x49acc, 0x12702);
    case 0x12702:
        CPU.a[7] += 8;
        word(0, lsl16(sx8(m68k_read8(LANGUAGE)), 2));
        CPU.a[0] = 0x6c6e4 + sx16(CPU.d[0]);
        push_long(CPU.a[0]);
        save(FILENAME);
        return call(148, 0x49acc, 0x12724);
    case 0x12724:
        CPU.a[7] += 8;
        CPU.a[0] = FILENAME;
        return return_to_caller(52);
    default: abort();
    }
}

static uint32_t descriptor(uint32_t name, uint32_t dest, uint32_t callbacks,
                           unsigned cycles, uint32_t next) {
    CPU.d[0] = 0;
    slot_long(0);
    save(callbacks);
    save(dest);
    save(name);
    return call(cycles, 0x16d30, next);
}

static uint32_t initialize(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x16ba4:
        save(CPU.d[3]);
        CPU.a[7] -= 12;
        CPU.d[3] = 0;
        slot_word(1);
        return call(78, 0x203b4, 0x16bb6);
    case 0x16bb6: case 0x16bc0:
        slot_word(pc == 0x16bb6 ? 240 : 1);
        return call(40, pc == 0x16bb6 ? 0x439a : 0x43a2, pc + 10);
    case 0x16bca:
        flags_logic16(m68k_read16(0xffc024));
        return resume(26, CPU.z ? 0x16bd2 : 0x16bea);
    case 0x16bd2:
        m68k_write16(STAGE, 0);
        m68k_write16(SCENARIO, 1);
        m68k_write16(PLAYER_HOUSE, -1);
        flags_logic16(-1);
        return resume(60, 0x16bea);
    case 0x16bea:
        m68k_write16(0xffc264, 0);
        m68k_write16(0xffc268, 0);
        m68k_write32(0xffc168, 0xff0000);
        m68k_write32(0xffc16c, 12000);
        return descriptor(0x16b86, 0xffc1b0, 0xfed20, 216, 0x16c24);
    case 0x16c24: case 0x16c42:
        CPU.a[7] += 12;
        if (pc == 0x16c24) return descriptor(0x16b8b, 0xffc1e0, 0xfece4, 144, 0x16c42);
        return descriptor(0x16b90, 0xffc1c8, 0x6b998, 144, 0x16c60);
    case 0x16c60:
        CPU.a[7] += 12;
        slot_long(0xff1000);
        return call(88, 0x4313c, 0x16c78);
    case 0x16c78: case 0x16c84: case 0x16c90:
        slot_long(pc == 0x16c78 ? 0xff47cc : pc == 0x16c84 ? 0xff4d10 : 0xff4eb8);
        return call(48, pc == 0x16c78 ? 0x2de28 : pc == 0x16c84 ? 0x227b4 : 0xb7fe, pc + 12);
    case 0x16c9c:
        slot_long(0x16b96);
        return call(48, 0x126c8, 0x16ca8);
    case 0x16ca8: case 0x16cc2:
        slot_long(CPU.a[0]);
        return call(40, 0x46a4, pc + 8);
    case 0x16cb0:
        m68k_write32(0xffc15c, CPU.a[0]);
        slot_long(0x16b9b);
        return call(68, 0x126c8, 0x16cc2);
    case 0x16cca:
        m68k_write32(0xffc158, CPU.a[0]);
        flags_logic32(CPU.a[0]);
        return call(48, 0x49be, 0x16cd6);
    case 0x16cd6:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0x16cda : 0x16d20);
    case 0x16cda:
        if (skirmish.active) {
            m68k_write16(PLAYER_HOUSE, skirmish.player);
            m68k_write16(STAGE, 6); /* same technology tier on every map */
            return resume(34, 0x16cf8);
        }
        cmp16(m68k_read16(PLAYER_HOUSE), -1);
        return resume(34, CPU.z ? 0x16ce4 : 0x16cf8);
    case 0x16ce4:
        m68k_write16(PLAYER_HOUSE, 5);
        flags_logic16(5);
        return call(48, 0x26b86, 0x16cf2);
    case 0x16cf2:
        m68k_write16(PLAYER_HOUSE, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(16, 0x16cf8);
    case 0x16cf8:
        word(0, add16(m68k_read16(STAGE), 1));
        m68k_write16(SCENARIO, CPU.d[0]);
        slot_word(CPU.d[0]);
        push_word(m68k_read16(PLAYER_HOUSE));
        return call(98, 0x264f4, 0x16d14);
    case 0x16d14:
        CPU.a[7] += 2;
        slot_word(4);
        return call(56, 0x203dc, 0x16d20);
    case 0x16d20:
        CPU.a[7] += 12;
        CPU.d[3] = restore();
        flags_logic32(CPU.d[3]);
        return return_to_caller(44);
    default: abort();
    }
}

native_fn mission_start_lookup(uint32_t pc) {
    if ((pc >= 0xb7fe && pc <= 0xb836) || (pc >= 0x227b4 && pc <= 0x2280e) ||
        (pc >= 0x2de28 && pc <= 0x2de60) || (pc >= 0x4313c && pc <= 0x43174))
        return pools;
    if (pc >= 0x126c8 && pc <= 0x12724) return localized_name;
    if (pc >= 0x16ba4 && pc <= 0x16d20) return initialize;
    return NULL;
}
