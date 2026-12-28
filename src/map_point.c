/* $1AD6C selects a map tile. Cases 0..3 sample the four edges, 4 and
 * 5 retry inside the map or current view, and 6/7 try the building list
 * up to five times. X and Y near a building come from separate draws. */
#include "unit_internal.h"

enum { SCALE = 0xffc068, BOUNDS = 0x6ce7a, VIEW = 0xffc238, RETRY = 0x1ad76,
       TEST_TILE = 0x1afc4, FINISH = 0x1afde };

static uint32_t edge(unsigned extent, uint32_t next) {
    CPU.a[0] = BOUNDS + extent;
    word(0, lsl16(m68k_read16(SCALE), 3));
    slot_word(m68k_read16(CPU.a[0] + sx16(CPU.d[0])));
    push_word(1);
    return call(110, 0x437e, next);
}

static uint32_t random_point(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1ad6c:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 8;
        move_word(4, m68k_read16(CPU.a[7] + 28));
        return resume(72, RETRY);
    case RETRY:
        result(sx16(CPU.d[4]));
        return resume(18, CPU.n ? 0x1afc0 : 0x1ad7e);
    case 0x1ad7e:
        cmp32(CPU.d[0], 7);
        return resume(32, cond_gt() ? 0x1afc0 : 0x1ad88);
    case 0x1ad88: {
        uint32_t offset = add32(CPU.d[0], CPU.d[0]);
        move_word(0, m68k_read16(0x1ad92 + offset));
        return resume(40, 0x1ad92 + sx16(CPU.d[0]));
    }
    case 0x1ada2: return edge(4, 0x1adbe);
    case 0x1adca: return edge(6, 0x1ade6);
    case 0x1ae04: return edge(4, 0x1ae20);
    case 0x1ae40: return edge(6, 0x1ae5c);
    case 0x1adbe:
        CPU.a[7] += 2;
        word(0, add16(CPU.d[0], 64));
        move_word(3, CPU.d[0]);
        return resume(42, TEST_TILE);
    case 0x1ade6:
        CPU.a[7] += 2;
        CPU.d[0] = sx16(CPU.d[0]) << 6;
        word(2, m68k_read16(SCALE) << 3);
        CPU.a[0] = BOUNDS + 4;
        word(0, add16(CPU.d[0], m68k_read16(CPU.a[0] + sx16(CPU.d[2]))));
        move_word(3, CPU.d[0]);
        return resume(114, TEST_TILE);
    case 0x1ae20:
        CPU.a[7] += 2;
        word(2, CPU.d[0]);
        CPU.a[0] = BOUNDS + 6;
        word(0, m68k_read16(SCALE) << 3);
        word(0, add16(m68k_read16(CPU.a[0] + sx16(CPU.d[0])) << 6, CPU.d[2]));
        move_word(3, CPU.d[0]);
        return resume(116, TEST_TILE);
    case 0x1ae5c:
        CPU.a[7] += 2;
        word(0, add16(CPU.d[0] << 6, 1));
        move_word(3, CPU.d[0]);
        return resume(52, TEST_TILE);
    case 0x1ae68:
        CPU.a[2] = SCALE;
        CPU.a[3] = BOUNDS;
        return resume(40, 0x1ae74);
    case 0x1ae74:
        word(0, lsl16(m68k_read16(CPU.a[2]), 3));
        slot_word(m68k_read16(CPU.a[3] + 4 + sx16(CPU.d[0])));
        push_word(1);
        return call(82, 0x437e, 0x1ae86);
    case 0x1ae86:
        CPU.a[7] += 2;
        CPU.d[0] = sx16(CPU.d[0]);
        save(CPU.d[0]);
        word(0, lsl16(m68k_read16(CPU.a[2]), 3));
        push_word(m68k_read16(CPU.a[3] + 6 + sx16(CPU.d[0])));
        push_word(1);
        return call(118, 0x437e, 0x1ae9e);
    case 0x1ae9e:
        CPU.a[7] += 4;
        word(0, CPU.d[0] << 6);
        CPU.d[0] = add32(CPU.d[0], restore());
        word(3, CPU.d[0]);
        slot_word(CPU.d[3]);
        return call(86, 0x5798, 0x1aeae);
    case 0x1aeae:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x1ae74 : 0x1aeb2);
    case 0x1aeb2: case 0x1af0a: return resume(10, TEST_TILE);
    case 0x1aeb6:
        slot_word(6);
        push_word(0);
        return call(54, 0x437e, 0x1aec4);
    case 0x1aec4:
        CPU.a[7] += 2;
        CPU.d[0] = sx16(CPU.d[0]);
        save(CPU.d[0]);
        push_word(4);
        push_word(0);
        return call(90, 0x437e, 0x1aed8);
    case 0x1aed8: {
        CPU.a[7] += 4;
        uint16_t origin = m68k_read16(VIEW);
        word(2, CPU.d[0]);
        word(0, (origin & 0xfc0) + (CPU.d[2] << 6));
        word(2, origin & 63);
        CPU.d[2] += restore();
        word(0, add16(CPU.d[0], CPU.d[2]));
        word(3, CPU.d[0]);
        slot_word(CPU.d[3]);
        return call(172, 0x5798, 0x1af06);
    }
    case 0x1af06:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x1aeb6 : 0x1af0a);
    case 0x1af0e:
        CPU.d[3] = 5;
        flags_logic32(5);
        return resume(8, 0x1af10);
    case 0x1af10:
        slot_word(0);
        return call(40, 0x20654, 0x1af1a);
    case 0x1af1a: return resume(10, 0x1afb2);
    case 0x1af1e:
        slot_word(1);
        push_word(56);
        push_long(m68k_read32(CPU.a[2] + POSITION));
        return call(80, 0x11688, 0x1af30);
    case 0x1af30:
        CPU.a[7] += 6;
        save(CPU.d[0]);
        push_word(1);
        push_word(56);
        push_long(m68k_read32(CPU.a[2] + POSITION));
        return call(112, 0x11688, 0x1af46);
    case 0x1af46:
        CPU.a[7] += 8;
        CPU.d[2] = (restore() >> 8) & 255;
        CPU.d[0] = add16((CPU.d[0] >> 24) * 64, CPU.d[2]);
        word(4, CPU.d[0]);
        slot_word(CPU.d[4]);
        return call(160, 0x5798, 0x1af6a);
    case 0x1af6a:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x1afac : 0x1af6e);
    case 0x1af6e:
        slot_word(CPU.d[4]);
        return call(32, 0x1a8d8, 0x1af74);
    case 0x1af74:
        result(CPU.a[0]);
        return resume(14, CPU.z ? 0x1af78 : 0x1afac);
    case 0x1af78:
        slot_word(CPU.d[4]);
        CPU.d[0] = position_tile(m68k_read32(CPU.a[2] + POSITION));
        push_word(CPU.d[0]);
        return call(170, 0x114ec, 0x1afa0);
    case 0x1afa0:
        CPU.a[7] += 2;
        cmp16(CPU.d[0], 7);
        return resume(38, cond_gt() ? 0x1afac : 0x1afa8);
    case 0x1afa8:
        move_word(0, CPU.d[4]);
        return resume(14, FINISH);
    case 0x1afac: return call(28, 0x20664, 0x1afb2);
    case 0x1afb2:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0x1afba : 0x1af1e);
    case 0x1afba:
        word(3, sub16(CPU.d[3], 1));
        return resume(18, CPU.z ? 0x1afc0 : 0x1af10);
    case 0x1afc0:
        result(0);
        return resume(18, FINISH);
    case TEST_TILE:
        move_word(3, CPU.d[3] & 0xfff);
        return resume(22, CPU.z ? 0x1afd6 : 0x1afca);
    case 0x1afca:
        slot_word(CPU.d[3]);
        return call(32, 0x1a8d8, 0x1afd0);
    case 0x1afd0:
        result(CPU.a[0]);
        return resume(14, CPU.z ? 0x1afd6 : 0x1afd4);
    case 0x1afd4:
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(8, 0x1afd6);
    case 0x1afd6:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? RETRY : 0x1afdc);
    case 0x1afdc:
        move_word(0, CPU.d[3]);
        return resume(4, FINISH);
    case FINISH:
        CPU.a[7] += 8;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

native_fn map_point_lookup(uint32_t pc) {
    if (pc >= 0x1ad6c && pc <= FINISH) return random_point;
    return NULL;
}
