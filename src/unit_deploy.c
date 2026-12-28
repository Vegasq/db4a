/* Additional UNIT actions reached from the script files but absent
 * from the recorded mission. */
#include "unit_internal.h"

/* UNIT[9]. Try the four placement offsets in ROM order. Restore the
 * unit if type 8 construction fails at all four sites. */
static uint32_t deploy(void) {
    switch (m68k_cur_block) {
    case 0x45e2c:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CURRENT_UNIT);
        push_long(CPU.a[2]);
        push_word(0);
        return call(128, 0x19b48, 0x45e42);
    case 0x45e42:
        CPU.a[7] += 6;
        CPU.d[3] = position_tile(m68k_read32(CPU.a[2] + POSITION));
        CPU.d[4] = 0;
        flags_logic32(0);
        CPU.a[4] = 0xfee20;
        return resume(168, 0x45e6a);
    case 0x45e6a:
        CPU.d[2] = sx16(m68k_read16(CPU.a[4]));
        CPU.d[0] = add32(sx16(CPU.d[3]), CPU.d[2]);
        push_word(CPU.d[0]);
        word(0, sx8(m68k_read8(CPU.a[2] + HOUSE)));
        push_word(CPU.d[0]);
        push_word(8);
        push_word(0xffff);
        return call(120, 0xe580, 0x45e8c);
    case 0x45e8c:
        CPU.a[7] += 8;
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(34, CPU.z ? 0x45e94 : 0x45e9e);
    case 0x45e94:
        CPU.a[4] += 2;
        word(4, add16(CPU.d[4], 1));
        cmp16(CPU.d[4], 4);
        return resume(46, cond_lt() ? 0x45e6a : 0x45e9e);
    case 0x45e9e:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x45ea2 : 0x45eb4);
    case 0x45ea2:
        push_long(CPU.a[2]);
        push_word(1);
        return call(56, 0x19b48, 0x45eae);
    case 0x45eae:
        CPU.a[7] += 6;
        result(0);
        return resume(34, 0x45ec0);
    case 0x45eb4:
        push_long(CPU.a[2]);
        return call(42, 0x4706a, 0x45ebc);
    case 0x45ebc:
        CPU.a[7] += 4;
        result(1);
        return resume(24, 0x45ec0);
    case 0x45ec0:
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

/* UNIT[18]. One central effect followed by seven staggered bursts.
 * The delay accumulator D6 starts with the caller's low word. */
static uint32_t detonate(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x446c8:
        for (int i = 6; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 4;
        slot_word(0);
        push_word(50);
        push_word(25);
        return call(128, 0x437e, 0x446e0);
    case 0x446e0:
        CPU.a[7] += 4;
        push_word(CPU.d[0]);
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        push_long(m68k_read32(CPU.a[0] + POSITION));
        push_word(11);
        return call(114, 0xa934, 0x446f8);
    case 0x446f8:
        CPU.a[7] += 8;
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(24, 0x446fc);
    case 0x446fc:
        slot_word(25);
        push_word(10);
        return call(54, 0x437e, 0x4470a);
    case 0x4470a:
        CPU.a[7] += 2;
        word(6, add16(CPU.d[6], CPU.d[0]));
        slot_word(10);
        push_word(3);
        return call(74, 0x437e, 0x4471c);
    case 0x4471c: case 0x4473e:
        CPU.a[7] += 2;
        word(0, lsl16(CPU.d[0], 4));
        move_word(pc == 0x4471c ? 4 : 5, CPU.d[0]);
        return call(62, 0x4396, pc + 12);
    case 0x44728: case 0x4474a:
        CPU.z = !(CPU.d[0] & 1);
        if (pc == 0x44728) return resume(18, CPU.z ? 0x44730 : 0x4472e);
        return resume(18, CPU.z ? 0x44750 : 0x44752);
    case 0x4472e: case 0x44750: {
        unsigned reg = pc == 0x4472e ? 4 : 5;
        word(reg, sub16(0, CPU.d[reg]));
        return resume(4, pc + 2);
    }
    case 0x44730:
        slot_word(10);
        push_word(3);
        return call(54, 0x437e, 0x4473e);
    case 0x44752: {
        CPU.a[1] = m68k_read32(CURRENT_UNIT);
        uint32_t pos = m68k_read32(CPU.a[1] + POSITION);
        CPU.d[4] = sx16(CPU.d[4]);
        uint32_t delta = (CPU.d[5] << 16) + CPU.d[4];
        CPU.d[0] = (uint16_t)delta;
        CPU.d[2] = add32((uint16_t)pos, CPU.d[0]) & 0xffff;
        CPU.a[0] = ((pos + (delta & 0xffff0000)) & 0xffff0000) | CPU.d[2];
        slot_word(0);
        push_word(CPU.d[6]);
        push_long(CPU.a[0]);
        push_word(6);
        return call(338, 0xa934, 0x447b2);
    }
    case 0x447b2:
        CPU.a[7] += 8;
        word(3, add16(CPU.d[3], 1));
        cmp16(CPU.d[3], 7);
        return resume(46, cond_lt() ? 0x446fc : 0x447be);
    case 0x447be:
        CPU.a[1] = m68k_read32(CURRENT_UNIT);
        slot_long(m68k_read32(CPU.a[1] + POSITION));
        return call(72, 0x273ea, 0x447ce);
    case 0x447ce:
        slot_word(16);
        return call(40, 0x5dcc, 0x447d8);
    case 0x447d8:
        result(0);
        CPU.a[7] += 4;
        for (int i = 3; i <= 6; ++i) CPU.d[i] = restore();
        return return_to_caller(84);
    default: abort();
    }
}

/* UNIT[33] attempts a type 4 spawn. UNIT[48] creates a tile handle
 * from independent X and Y draws, as in the building loss callback. */
static uint32_t scatter_action(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x4587c:
        save(CPU.a[3]);
        save(CPU.a[2]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 12);
        return call(72, 0x4396, 0x4588a);
    case 0x4588a:
        CPU.a[0] = m68k_read32(UNIT_TYPE_INFO);
        CPU.d[0] = sx16(CPU.d[0]);
        CPU.d[2] = m68k_read16(CPU.a[0] + 14);
        cmp32(CPU.d[0], CPU.d[2]);
        return resume(60, cond_ge() ? 0x4590a : 0x4589c);
    case 0x4589c:
        return call(28, 0x4396, 0x458a2);
    case 0x458a2:
        push_word(CPU.d[0]);
        push_word(1);
        push_word(20);
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        push_long(m68k_read32(CPU.a[0] + POSITION));
        return call(112, 0x11688, 0x458bc);
    case 0x458bc:
        CPU.a[7] += 8;
        push_long(CPU.d[0]);
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        word(0, sx8(m68k_read8(CPU.a[0] + HOUSE)));
        push_word(CPU.d[0]);
        push_word(4);
        push_word(0xffff);
        return call(132, 0x468b2, 0x458dc);
    case 0x458dc:
        CPU.a[7] += 12;
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(34, CPU.z ? 0x4590a : 0x458e6);
    case 0x458e6:
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        m68k_write8(CPU.a[3] + 0x5f, m68k_read8(CPU.a[0] + 0x5f));
        push_word(unit_argument(CPU.a[2]));
        push_long(CPU.a[3]);
        return call(118, 0x436a0, 0x45904);
    case 0x45904:
        CPU.a[7] += 6;
        result(1);
        return resume(34, 0x4590c);
    case 0x4590a:
        result(0);
        return resume(8, 0x4590c);
    case 0x4590c:
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(44);
    case 0x45c48:
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 12);
        CPU.d[2] = 14;
        CPU.d[3] = asr32(unit_argument(CPU.a[2]) & TILE_TAG, 14);
        CPU.d[0] = 3;
        cmp32(CPU.d[3], CPU.d[0]);
        return resume(150, CPU.z ? 0x45c72 : 0x45c70);
    case 0x45c70:
        return resume(10, 0x45cd0);
    case 0x45c72: case 0x45c8e:
        if (pc == 0x45c72) push_word(3);
        else {
            CPU.a[7] += 8;
            push_long(CPU.d[0]);
        }
        push_word(1);
        push_word(80);
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        push_long(m68k_read32(CPU.a[0] + POSITION));
        return call(pc == 0x45c72 ? 116 : 132, 0x11688, pc + 28);
    case 0x45caa:
        CPU.a[7] += 8;
        CPU.d[2] = (restore() >> 8) & 255;
        CPU.d[0] = add16((CPU.d[0] >> 24) * 64, CPU.d[2]);
        push_word(CPU.d[0]);
        return call(158, 0x2e17c, 0x45ccc);
    case 0x45ccc:
        CPU.a[7] += 4;
        return resume(26, 0x45cd2);
    case 0x45cd0:
        result(0);
        return resume(8, 0x45cd2);
    case 0x45cd2:
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

/* UNIT[19] writes the negated script byte and refreshes the unit. */
static uint32_t set_frame(void) {
    if (m68k_cur_block == 0x443f8) {
        CPU.a[1] = m68k_read32(CPU.a[7] + 4);
        word(0, sub16(0, unit_argument(CPU.a[1])));
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        m68k_write8(CPU.a[0] + 0x73, CPU.d[0]);
        push_long(m68k_read32(CURRENT_UNIT));
        push_word(2);
        return call(158, 0x19b48, 0x44424);
    }
    CPU.a[7] += 6;
    result(0);
    return return_to_caller(40);
}

/* $045F86. Unlike UNIT[9] this order tries only the current tile and
 * immediately repairs the yard, removing the foundation penalty. */
static uint32_t deploy_here(void) {
    uint32_t unit = CPU.a[2], b = CPU.a[3];
    switch (m68k_cur_block) {
    case 0x45f86:
        save(b);
        save(unit);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CURRENT_UNIT);
        CPU.d[3] = position_tile(m68k_read32(CPU.a[2] + POSITION));
        CPU.d[0] = lsl32(CPU.d[3], 2);
        CPU.a[0] = m68k_read32(TILE_MAP);
        m68k_write8(CPU.a[0] + CPU.d[0] + 3, 0);
        push_word(8);
        push_word(CPU.d[3]);
        return call(294, 0xf0fc, 0x45fcc);
    case 0x45fcc:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x46054 : 0x45fd4);
    case 0x45fd4:
        push_word(CPU.d[3]);
        word(0, sx8(m68k_read8(unit + HOUSE)));
        push_word(CPU.d[0]);
        push_word(8);
        push_word(0xffff);
        return call(92, 0xe580, 0x45fec);
    case 0x45fec:
        CPU.a[7] += 8;
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(34, CPU.z ? 0x46054 : 0x45ff4);
    case 0x45ff4:
        cmp8(m68k_read8(b + OBJECT_TYPE), 8);
        return resume(30, CPU.z ? 0x45ffc : 0x4600c);
    case 0x45ffc:
        cmp16(m68k_read16(0xffc050), 6);
        return resume(34, cond_lt() ? 0x4600c : 0x46006);
    case 0x46006:
        m68k_write8(b + 0x54, 1);
        flags_logic8(1);
        return resume(16, 0x4600c);
    case 0x4600c: {
        CPU.d[3] = lsl32(sx16(CPU.d[3]), 2);
        CPU.a[0] = m68k_read32(TILE_MAP);
        uint32_t cell = CPU.a[0] + CPU.d[3] + 2;
        m68k_write8(cell, m68k_read8(cell) & ~16);
        push_word(20);
        return call(106, 0xa7d8, 0x46026);
    }
    case 0x46026:
        CPU.a[7] += 2;
        m68k_write8(b + OBJECT_FLAGS, m68k_read8(b + OBJECT_FLAGS) & ~4);
        m68k_write16(b + BUILDING_STATE, 0);
        CPU.a[1] = m68k_read32(BUILDING_TYPES + 32);
        m68k_write16(b + HIT_POINTS, m68k_read16(CPU.a[1] + MAX_HIT_POINTS));
        m68k_write8(b + VISIBILITY, 255);
        push_long(unit);
        return call(152, 0x4706a, 0x4604e);
    case 0x4604e:
        CPU.a[7] += 4;
        result(1);
        return resume(34, 0x46074);
    case 0x46054:
        word(0, m68k_read16(unit));
        byte(0, CPU.d[0] + 1);
        CPU.d[3] = lsl32(sx16(CPU.d[3]), 2);
        CPU.a[1] = m68k_read32(TILE_MAP);
        m68k_write8(CPU.a[1] + CPU.d[3] + 3, CPU.d[0]);
        push_word(47);
        return call(112, 0xa7d8, 0x46070);
    case 0x46070:
        CPU.a[7] += 2;
        result(0);
        return resume(24, 0x46074);
    case 0x46074:
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(52);
    default: abort();
    }
}

native_fn deploy_lookup(uint32_t pc) {
    if (pc >= 0x45f86 && pc <= 0x46074) return deploy_here;
    if (pc == 0x443f8 || pc == 0x44424) return set_frame;
    if (pc >= 0x446c8 && pc <= 0x447d8) return detonate;
    if (pc >= 0x45e2c && pc <= 0x45ec0) return deploy;
    if ((pc >= 0x4587c && pc <= 0x4590c) || (pc >= 0x45c48 && pc <= 0x45cd2))
        return scatter_action;
    return NULL;
}
