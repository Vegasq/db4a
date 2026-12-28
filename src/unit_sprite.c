/* Unit picture selection. D3 holds the sprite index, D5 the flip
 * flags. Preserve the original continuations so a detour through a
 * separate sprite or terrain routine can span an interrupt. */
#include "unit_internal.h"

enum {
    PHASE = 0x73, BASE_FRAME = 0x46, FRAME_MODE = 0x4c,
    MODES = 0x122f4, OCTANTS = 0x6c660, ANGLES = 0x6c680,
    WALK = 0x6c640, GAIT = 0x6c6c0, SHOT = 0x6c6c4
};

/* $01220C. Types 9 and 10 render both body and turret in one
 * descriptor. The remaining types choose a mode from the type record. */
static uint32_t select_frame(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2];
    switch (pc) {
    case 0x1220c:
        save(CPU.a[3]);
        save(unit);
        for (int i = 5; i >= 3; --i) save(CPU.d[i]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 24);
        result(CPU.a[2]);
        return resume(82, CPU.z ? 0x124d0 : 0x1221a);
    case 0x1221a:
        test_word_bit(unit + OBJECT_FLAGS, 2);
        return resume(38, CPU.z ? 0x124d0 : 0x12228);
    case 0x12228:
        flags_logic8(m68k_read8(unit + PHASE));
        return resume(22, CPU.n ? 0x124d0 : 0x12230);
    case 0x12230:
        flags_logic16(m68k_read16(unit + UNIT_SPRITE));
        return resume(22, CPU.z ? 0x124d0 : 0x12238);
    case 0x12238:
        CPU.a[3] = type_record(unit);
        cmp8(m68k_read8(unit + OBJECT_TYPE), 9);
        return resume(98, CPU.z ? 0x12252 : 0x12286);
    case 0x12286:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 10);
        return resume(30, CPU.z ? 0x1228e : 0x122c2);
    case 0x12252: case 0x1228e:
        test_word_bit(unit + OBJECT_FLAGS2, 0x40);
        return resume(38, CPU.z ? pc + 14 : 0x124d0);
    case 0x12260: case 0x1229c:
        word(0, sx8(m68k_read8(unit + HOUSE)));
        push_word(CPU.d[0]);
        word(0, m68k_read8(unit + TURRET_DIRECTION));
        push_word(CPU.d[0]);
        word(0, m68k_read8(unit + BODY_DIRECTION));
        push_word(CPU.d[0]);
        push_word(m68k_read16(unit + UNIT_SPRITE));
        return call(124, pc == 0x12260 ? 0x2ebf4 : 0x2ebfa, pc + 34);
    case 0x12282: case 0x122be:
        return resume(10, 0x124ce);
    case 0x122c2:
        word(3, m68k_read16(CPU.a[3] + BASE_FRAME));
        flags_logic8(m68k_read8(unit + OBJECT_TYPE));
        return resume(34, CPU.z ? 0x122cc : 0x122d6);
    case 0x122cc:
        cmp8(m68k_read8(unit + LINKED_UNIT), 0xff);
        return resume(30, CPU.z ? 0x122d6 : 0x122d4);
    case 0x122d4:
        word(3, add16(CPU.d[3], 3));
        return resume(8, 0x122d6);
    case 0x122d6:
        result(sx16(m68k_read16(CPU.a[3] + FRAME_MODE)));
        return resume(26, CPU.n ? 0x124b6 : 0x122e0);
    case 0x122e0:
        cmp32(CPU.d[0], 5);
        return resume(32, cond_gt() ? 0x124b6 : 0x122ea);
    case 0x122ea:
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        move_word(0, m68k_read16(MODES + CPU.d[0]));
        return resume(40, MODES + sx16(CPU.d[0]));
    default: abort();
    }
}

/* Mode 1. A harvesting unit has a second sprite in its target field.
 * Only show that sprite during action 5 on ordinary or thick spice. */
static uint32_t harvester_frame(void) {
    uint32_t unit = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x12334:
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0x1233c : 0x123b0);
    case 0x1233c:
        test_word_bit(unit + OBJECT_FLAGS, 4);
        return resume(38, CPU.z ? 0x12348 : 0x123b0);
    case 0x12348:
        cmp8(m68k_read8(unit + ACTION), 5);
        return resume(30, CPU.z ? 0x12350 : 0x123a4);
    case 0x12350:
        CPU.d[0] = position_tile(m68k_read32(unit + POSITION));
        push_word(CPU.d[0]);
        return call(162, 0x57e6, 0x12376);
    case 0x12376:
        CPU.a[7] += 2;
        word(4, CPU.d[0]);
        cmp16(CPU.d[4], 8);
        return resume(42, CPU.z ? 0x12386 : 0x12380);
    case 0x12380:
        cmp16(CPU.d[4], 9);
        return resume(22, CPU.z ? 0x12386 : 0x123a4);
    case 0x12386:
        word(0, sx8(m68k_read8(unit + PHASE)));
        push_word(CPU.d[0]);
        word(0, m68k_read8(unit + BODY_DIRECTION));
        push_word(CPU.d[0]);
        push_word(m68k_read16(unit + HARVEST_EFFECT));
        return call(98, 0x9678, 0x123a0);
    case 0x123a4:
        push_word(m68k_read16(unit + HARVEST_EFFECT));
        return call(46, 0x4362, 0x123ae);
    case 0x123a0: case 0x123ae:
        CPU.a[7] += m68k_cur_block == 0x123a0 ? 6 : 2;
        return resume(m68k_cur_block == 0x123a0 ? 26 : 16, 0x123b0);
    case 0x123b0:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 25);
        return resume(30, CPU.z ? 0x123b8 : 0x123bc);
    case 0x123b8:
        return resume(10, 0x124d0);
    default: abort();
    }
}

static uint16_t heading(unsigned step) {
    unsigned direction = m68k_read8(CPU.a[2] + BODY_DIRECTION);
    return ((direction + step / 2) & 255) / step;
}

static uint32_t draw_frame(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2];
    switch (pc) {
    case 0x12300: {
        uint16_t angle = heading(16);
        CPU.a[1] = ANGLES;
        word(0, lsl16(angle, 2));
        word(3, add16(CPU.d[3], m68k_read16(ANGLES + 4*angle)));
        CPU.a[1] += 2;
        word(4, lsl16(angle, 2));
        move_word(5, m68k_read16(ANGLES + 2 + 4*angle));
        return resume(180, 0x124b8);
    }
    case 0x123bc: {
        uint16_t angle = heading(32);
        CPU.a[1] = OCTANTS;
        word(4, m68k_read16(OCTANTS + 4*angle));
        word(3, add16(CPU.d[3], CPU.d[4]));
        CPU.a[1] += 2;
        word(0, lsl16(angle, 2));
        word(5, m68k_read16(OCTANTS + 2 + 4*angle));
        cmp8(m68k_read8(unit + OBJECT_TYPE), 1);
        return resume(204, CPU.z ? 0x123f6 : 0x1240a);
    }
    case 0x123f6: case 0x12422:
        push_word(CPU.d[5]);
        push_word(CPU.d[4]);
        push_word(m68k_read16(unit + UNIT_SPRITE));
        return call(66, pc == 0x123f6 ? 0xa704 : 0xa6ae, pc + 14);
    case 0x12404: case 0x12430:
        CPU.a[7] += 6;
        return resume(26, 0x124d0);
    case 0x1240a:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 26);
        return resume(30, CPU.z ? 0x12414 : 0x124b8);
    case 0x12414:
        test_word_bit(unit + OBJECT_FLAGS2, 0x200);
        return resume(38, CPU.z ? 0x12422 : 0x12420);
    case 0x12420:
        CPU.d[4] = 3;
        flags_logic32(3);
        return resume(8, 0x12422);
    case 0x12436: {
        uint16_t angle = heading(32);
        uint16_t group = m68k_read16(WALK + 4*angle);
        word(2, group);
        word(3, CPU.d[3] + 3*group);
        unsigned phase = m68k_read8(unit + PHASE) & 3;
        word(0, sx8(m68k_read8(GAIT + phase)));
        word(3, add16(CPU.d[3], CPU.d[0]));
        CPU.a[1] = WALK + 2;
        word(4, lsl16(angle, 2));
        move_word(5, m68k_read16(WALK + 2 + 4*angle));
        return resume(270, 0x124b8);
    }
    case 0x1248a:
        CPU.d[5] = 0;
        cmp8(m68k_read8(unit + OBJECT_TYPE), 24);
        return resume(38, CPU.z ? 0x12494 : 0x124b8);
    case 0x12494:
        CPU.a[1] = SHOT;
        word(0, 2*heading(16));
        CPU.x = 0;
        move_word(3, m68k_read16(SHOT + sx16(CPU.d[0])));
        return resume(114, 0x124b8);
    case 0x124b6:
        CPU.d[5] = 0;
        flags_logic32(0);
        return resume(8, 0x124b8);
    case 0x124b8:
        word(0, sx8(m68k_read8(unit + HOUSE)));
        push_word(CPU.d[0]);
        push_word(CPU.d[5]);
        push_word(CPU.d[3]);
        push_word(m68k_read16(unit + UNIT_SPRITE));
        return call(92, 0x9594, 0x124ce);
    case 0x124ce:
        CPU.a[7] += 8;
        return resume(16, 0x124d0);
    case 0x124d0:
        for (int i = 3; i <= 5; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

/* Four 8 by 8 tables of 26-byte descriptors. Body and turret each
 * use an independently rounded octant. The firing variants share the
 * same layout and palette table as the ordinary variants. */
static uint32_t turret_frame(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x2ebf4: case 0x2ebfa: case 0x2ec66: case 0x2ec6c:
        CPU.a[1] = pc == 0x2ebf4 ? 0x2ec72 : pc == 0x2ebfa ? 0x2f2f2 :
                   pc == 0x2ec66 ? 0x2f972 : 0x2fff2;
        return resume(pc == 0x2ebfa ? 16 : 26, 0x2ebfe);
    case 0x2ebfe:
        save(CPU.d[3]);
        save(CPU.d[2]);
        for (int i = 0; i < 4; i++) CPU.d[i] = sx16(m68k_read16(CPU.a[7] + 12 + 2*i));
        flags_logic16(CPU.d[0]);
        return resume(70, CPU.z ? 0x2ec50 : 0x2ec0c);
    case 0x2ec0c: {
        unsigned body = ((CPU.d[1] + 16) & 0xe0) >> 5;
        unsigned turret = ((CPU.d[2] + 16) & 0xe0) >> 5;
        CPU.a[0] = sx16(CPU.d[0]);
        word(1, 128*body);
        CPU.d[0] = (8*body + turret)*26;
        CPU.a[1] += CPU.d[0];
        m68k_write32(CPU.a[0] + 8, CPU.a[1]);
        word(3, add16(CPU.d[3], CPU.d[3]));
        word(2, m68k_read16(0x2ec56 + sx16(CPU.d[3])));
        move_word(3, (m68k_read16(CPU.a[0] + 6) & 0x87ff) | CPU.d[2]);
        m68k_write16(CPU.a[0] + 6, CPU.d[3]);
        return resume(232, 0x2ec50);
    }
    case 0x2ec50:
        CPU.d[2] = restore();
        CPU.d[3] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

/* Types 26 and 1 use different tables of four frames. One queues
 * a transfer. The other replaces the descriptor under an IRQ mask. */
static uint32_t special_frame(void) {
    uint32_t sp = CPU.a[7];
    switch (m68k_cur_block) {
    case 0xa6ae:
        CPU.a[0] = sp;
        save(CPU.a[2]);
        save(CPU.d[2]);
        move_word(0, m68k_read16(sp + 4));
        return resume(54, CPU.z ? 0xa6ee : 0xa6ba);
    case 0xa6ba:
        CPU.a[2] = sx16(CPU.d[0]);
        word(0, lsl16(m68k_read16(CPU.a[0] + 6) & 3, 2));
        word(2, ror16(m68k_read16(CPU.a[0] + 8) & 3, 5));
        CPU.a[0] = m68k_read32(0xa6f4 + sx16(CPU.d[0]));
        CPU.d[0] = 2;
        CPU.d[1] = 0x7fc00100;
        flags_logic32(CPU.d[1]);
        return call(142, 0x38e, 0xa6e0);
    case 0xa6e0:
        move_word(1, (m68k_read16(CPU.a[2] + 6) & 0xe7ff) | CPU.d[2]);
        m68k_write16(CPU.a[2] + 6, CPU.d[1]);
        return resume(40, 0xa6ee);
    case 0xa6ee:
        CPU.d[2] = restore();
        CPU.a[2] = restore();
        return return_to_caller(44);
    case 0xa704:
        move_word(0, m68k_read16(sp + 4));
        return resume(22, CPU.z ? 0xa73c : 0xa70a);
    case 0xa70a: {
        CPU.a[0] = sx16(CPU.d[0]);
        word(0, lsl16(m68k_read16(sp + 6) & 3, 2));
        word(1, ror16(m68k_read16(sp + 8) & 3, 5));
        CPU.a[7] -= 2;
        m68k_write16(CPU.a[7], get_sr());
        set_sr(get_sr() | 0x700);
        m68k_write32(CPU.a[0] + 8, m68k_read32(0xa73e + sx16(CPU.d[0])));
        move_word(0, (m68k_read16(CPU.a[0] + 6) & 0xe7ff) | CPU.d[1]);
        m68k_write16(CPU.a[0] + 6, CPU.d[0]);
        uint16_t sr = m68k_read16(CPU.a[7]);
        CPU.a[7] += 2;
        set_sr(sr);
        return resume(180, 0xa73c);
    }
    case 0xa73c:
        return return_to_caller(16);
    default: abort();
    }
}

native_fn unit_sprite_lookup(uint32_t pc) {
    if (pc >= 0x1220c && pc <= 0x122ea) return select_frame;
    if (pc >= 0x12334 && pc <= 0x123b8) return harvester_frame;
    if (pc == 0x12300 || (pc >= 0x123bc && pc <= 0x124d0)) return draw_frame;
    if (pc >= 0x2ebf4 && pc <= 0x2ec6c) return turret_frame;
    if (pc >= 0xa6ae && pc <= 0xa73c) return special_frame;
    return NULL;
}
