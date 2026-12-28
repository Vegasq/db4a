/* $1F622. Three independent deadlines drive the portrait. The ROM
 * uses signed frame numbers for the extra animation, an explicit
 * pending eye frame for transitions and a five-way mouth delay table. */
#include "unit_internal.h"

enum { EYES = 0, PENDING = 2, MOUTH = 4, EXTRA = 6, NEXT_EYES = 8,
       NEXT_MOUTH = 12, NEXT_EXTRA = 16, NOW = 0x433c, RANDOM_RANGE = 0x437e,
       UPLOAD = 0x25a94 };

static uint32_t frame_count(void) {
    switch (m68k_cur_block) {
    case 0x20142:
        save(CPU.a[0]);
        save(CPU.d[1]);
        CPU.d[0] = m68k_read16(CPU.a[7] + 12)*18u;
        CPU.d[1] = m68k_read16(CPU.a[7] + 14)*6u;
        CPU.a[0] = 0x20236 + sx16(CPU.d[0]) + sx16(CPU.d[1]);
        move_word(0, m68k_read16(CPU.a[0]));
        return resume(254, CPU.z ? 0x20174 : 0x20166);
    case 0x20166:
        word(1, add16(m68k_read16(CPU.a[7] + 16), 1));
        cmp16(CPU.d[1], CPU.d[0]);
        return resume(34, cond_le() ? 0x20174 : 0x20172);
    case 0x20172:
        result(0);
        return resume(8, 0x20174);
    case 0x20174:
        CPU.d[1] = restore();
        CPU.a[0] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

static uint32_t part(unsigned id, uint16_t frame, unsigned cycles, uint32_t target, uint32_t back) {
    slot_word(frame);
    push_word(id);
    push_word(CPU.d[3]);
    return call(cycles, target, back);
}

static uint32_t random_delay(unsigned low, unsigned high) {
    slot_word(high);
    push_word(low);
    return call(54, RANDOM_RANGE, m68k_cur_block + 14);
}

static uint32_t read_clock(void) {
    CPU.a[7] += 2;
    CPU.d[0] = sx16(CPU.d[0]);
    push_long(CPU.d[0]);
    return call(62, NOW, m68k_cur_block + 12);
}

static uint32_t set_deadline(unsigned offset, uint32_t next) {
    CPU.d[0] = add32(CPU.d[0], restore());
    m68k_write32(CPU.a[2] + offset, CPU.d[0]);
    flags_logic32(CPU.d[0]);
    return resume(42, next);
}

static uint32_t extra_frame(void) {
    uint32_t p = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x1f622:
        save_regs(3, 6, 2, 2);
        CPU.a[7] -= 4;
        word(3, m68k_read16(CPU.a[7] + 28));
        CPU.a[2] = m68k_read32(CPU.a[7] + 30);
        move_word(5, m68k_read16(CPU.a[7] + 34));
        return call(136, NOW, 0x1f63a);
    case 0x1f63a:
        cmp32(CPU.d[0], m68k_read32(p + NEXT_EXTRA));
        return resume(28, cond_ls() ? 0x1f714 : 0x1f642);
    case 0x1f642:
        flags_logic32(m68k_read32(p + NEXT_EXTRA));
        return resume(26, CPU.z ? 0x1f692 : 0x1f648);
    case 0x1f648:
        move_word(4, m68k_read16(p + EXTRA));
        return resume(22, CPU.n ? 0x1f64e : 0x1f654);
    case 0x1f64e:
        word(0, sub16(0, CPU.d[4]));
        return resume(18, 0x1f656);
    case 0x1f654:
        move_word(0, CPU.d[4]);
        return resume(4, 0x1f656);
    case 0x1f656:
        CPU.d[0] = add32(sx16(CPU.d[0]), 1);
        return part(2, CPU.d[0], 80, 0x20142, 0x1f668);
    case 0x1f668:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x1f672 : 0x1f66e);
    case 0x1f66e:
        word(4, add16(CPU.d[4], 1));
        return resume(18, 0x1f678);
    case 0x1f672:
        CPU.d[0] = sub16(1, CPU.d[4]);
        move_word(4, CPU.d[0]);
        return resume(16, 0x1f678);
    case 0x1f678:
        m68k_write16(p + EXTRA, CPU.d[4]);
        flags_logic16(CPU.d[4]);
        return resume(22, CPU.n ? 0x1f67e : 0x1f680);
    case 0x1f67e:
        word(4, sub16(0, CPU.d[4]));
        return resume(4, 0x1f680);
    case 0x1f680:
        word(0, CPU.d[4]);
        return part(2, CPU.d[0], 64, UPLOAD, 0x1f690);
    case 0x1f690:
        CPU.a[7] += 4;
        return resume(16, 0x1f692);
    case 0x1f692:
        move_word(0, CPU.d[3]);
        return resume(14, CPU.z ? 0x1f704 : 0x1f696);
    case 0x1f696:
        cmp16(CPU.d[0], 1);
        return resume(22, CPU.z ? 0x1f6a4 : 0x1f69c);
    case 0x1f69c:
        cmp16(CPU.d[0], 2);
        return resume(22, CPU.z ? 0x1f6cc : 0x1f6a2);
    case 0x1f6a2: return resume(10, 0x1f714);
    case 0x1f6a4: return random_delay(1, 3);
    case 0x1f6b2: case 0x1f6ea: return read_clock();
    case 0x1f6be: case 0x1f6f6: {
        uint32_t delay = restore();
        CPU.d[1] = delay * 4;
        CPU.d[2] = delay * 60;
        CPU.d[0] = add32(CPU.d[0], CPU.d[2]);
        return resume(74, 0x1f710);
    }
    case 0x1f6cc:
        flags_logic16(m68k_read16(p + EXTRA));
        return resume(22, CPU.z ? 0x1f6dc : 0x1f6d2);
    case 0x1f6d2: return call(28, NOW, 0x1f6d8);
    case 0x1f6d8:
        CPU.d[0] = add32(CPU.d[0], 6);
        return resume(26, 0x1f710);
    case 0x1f6dc: return random_delay(10, 25);
    case 0x1f704: return call(28, NOW, 0x1f70a);
    case 0x1f70a:
        CPU.d[0] = add32(CPU.d[0], 18000);
        return resume(24, 0x1f710);
    case 0x1f710:
        m68k_write32(p + NEXT_EXTRA, CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return resume(16, 0x1f714);
    default: abort();
    }
}

static uint32_t mouth_frame(void) {
    uint32_t p = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x1f714:
        cmp16(CPU.d[5], 1);
        return resume(22, CPU.z ? 0x1f71c : 0x1f7e0);
    case 0x1f71c: return call(28, NOW, 0x1f722);
    case 0x1f722:
        cmp32(CPU.d[0], m68k_read32(p + NEXT_MOUTH));
        return resume(28, cond_ls() ? 0x1f804 : 0x1f72a);
    case 0x1f72a: return random_delay(0, 4);
    case 0x1f738:
        CPU.a[7] += 2;
        m68k_write16(p + MOUTH, CPU.d[0]);
        return part(1, m68k_read16(p + MOUTH), 96, UPLOAD, 0x1f74e);
    case 0x1f74e:
        CPU.a[7] += 4;
        result(m68k_read16(p + MOUTH));
        return resume(50, CPU.n ? 0x1f804 : 0x1f75c);
    case 0x1f75c:
        cmp32(CPU.d[0], 4);
        return resume(32, cond_gt() ? 0x1f804 : 0x1f766);
    case 0x1f766:
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        move_word(0, m68k_read16(0x1f770 + CPU.d[0]));
        return resume(40, 0x1f770 + sx16(CPU.d[0]));
    case 0x1f77a: return random_delay(7, 30);
    case 0x1f79c: return random_delay(6, 10);
    case 0x1f7be: return random_delay(5, 6);
    case 0x1f788: case 0x1f7aa: case 0x1f7cc: return read_clock();
    case 0x1f794: case 0x1f7b6: case 0x1f7d8: return set_deadline(NEXT_MOUTH, 0x1f804);
    case 0x1f7e0:
        flags_logic16(m68k_read16(p + MOUTH));
        return resume(22, CPU.z ? 0x1f804 : 0x1f7e6);
    case 0x1f7e6:
        m68k_write16(p + MOUTH, 0);
        CPU.d[0] = 0;
        m68k_write32(p + NEXT_MOUTH, 0);
        return part(1, m68k_read16(p + MOUTH), 108, UPLOAD, 0x1f802);
    case 0x1f802:
        CPU.a[7] += 4;
        return resume(16, 0x1f804);
    default: abort();
    }
}

static uint32_t pick_eyes(void) {
    uint32_t p = CPU.a[2], pc = m68k_cur_block;
    switch (pc) {
    case 0x1f804: return call(28, NOW, 0x1f80a);
    case 0x1f80a:
        cmp32(CPU.d[0], m68k_read32(p + NEXT_EYES));
        return resume(28, cond_ls() ? 0x1f9ce : 0x1f812);
    case 0x1f812:
        CPU.d[6] = 1;
        flags_logic16(m68k_read16(p + PENDING));
        return resume(30, CPU.z ? 0x1f872 : 0x1f81a);
    case 0x1f81a:
        m68k_write16(p + EYES, m68k_read16(p + PENDING));
        m68k_write16(p + PENDING, 0);
        cmp16(m68k_read16(p + EYES), 4);
        return resume(58, CPU.z ? 0x1f82a : 0x1f84e);
    case 0x1f82a: return random_delay(12, 30);
    case 0x1f84e: return random_delay(20, 180);
    case 0x1f838: case 0x1f85c: return read_clock();
    case 0x1f844: case 0x1f868: return set_deadline(NEXT_EYES, 0x1f9ba);
    case 0x1f872:
        move_word(0, CPU.d[5]);
        return resume(14, CPU.z ? 0x1f884 : 0x1f876);
    case 0x1f876:
        cmp16(CPU.d[0], 1);
        return resume(22, CPU.z ? 0x1f8a8 : 0x1f87c);
    case 0x1f87c:
        cmp16(CPU.d[0], 2);
        return resume(22, CPU.z ? 0x1f8d4 : 0x1f882);
    case 0x1f882: return resume(10, 0x1f8d4);
    case 0x1f884: return random_delay(0, 7);
    case 0x1f8b0: return random_delay(0, 17);
    case 0x1f8d4: return random_delay(0, 15);
    case 0x1f892: case 0x1f8be: case 0x1f8e2:
        CPU.a[7] += 2;
        byte(4, CPU.d[0]);
        cmp8(CPU.d[4], pc == 0x1f892 ? 5 : pc == 0x1f8be ? 9 : 10);
        return resume(42, pc + (cond_le() ? 14 : 10));
    case 0x1f89c: case 0x1f8ac: case 0x1f8c8: case 0x1f8ec:
        CPU.d[4] = pc == 0x1f89c ? 1 : pc == 0x1f8ec ? 2 : 0;
        flags_logic32(CPU.d[4]);
        return resume(18, 0x1f8f8);
    case 0x1f8a0:
        cmp8(CPU.d[4], 5);
        return resume(22, CPU.z ? 0x1f8a6 : 0x1f8f8);
    case 0x1f8a6: case 0x1f8d2: return resume(10, 0x1f8f6);
    case 0x1f8a8:
        flags_logic16(m68k_read16(p + EYES));
        return resume(18, CPU.z ? 0x1f8b0 : 0x1f8ac);
    case 0x1f8cc: case 0x1f8f0:
        cmp8(CPU.d[4], 5);
        return resume(22, cond_lt() ? 0x1f8f8 : pc + 6);
    case 0x1f8f6:
        CPU.d[4] = 4;
        flags_logic32(4);
        return resume(8, 0x1f8f8);
    default: abort();
    }
}

/* Opposite looks pass through frame zero. The transition to or from
 * a closed eye uses frame three and queues the requested expression. */
static uint32_t eye_transition(void) {
    uint32_t p = CPU.a[2], pc = m68k_cur_block;
    switch (pc) {
    case 0x1f8f8:
        cmp8(CPU.d[4], 2);
        return resume(22, CPU.z ? 0x1f8fe : 0x1f904);
    case 0x1f8fe:
        cmp16(m68k_read16(p), 1);
        return resume(26, CPU.z ? 0x1f910 : 0x1f904);
    case 0x1f904:
        cmp8(CPU.d[4], 1);
        return resume(22, CPU.z ? 0x1f90a : 0x1f93c);
    case 0x1f90a:
        cmp16(m68k_read16(p), 2);
        return resume(26, CPU.z ? 0x1f910 : 0x1f93c);
    case 0x1f910:
        word(4, sx8(CPU.d[4]));
        m68k_write16(p + PENDING, CPU.d[4]);
        m68k_write16(p, 0);
        slot_word(5);
        push_word(1);
        return call(82, RANDOM_RANGE, 0x1f928);
    case 0x1f928: case 0x1f982: case 0x1f9a4: return read_clock();
    case 0x1f934: case 0x1f98e: case 0x1f9b0: return set_deadline(NEXT_EYES, 0x1f9ba);
    case 0x1f93c:
        CPU.d[4] = sx8(CPU.d[4]);
        CPU.d[0] = m68k_read16(p);
        cmp32(CPU.d[4], CPU.d[0]);
        return resume(40, CPU.z ? 0x1f96a : 0x1f948);
    case 0x1f948:
        cmp8(CPU.d[4], 4);
        return resume(22, CPU.z ? 0x1f954 : 0x1f94e);
    case 0x1f94e:
        cmp16(m68k_read16(p), 4);
        return resume(26, CPU.z ? 0x1f954 : 0x1f96a);
    case 0x1f954:
        word(4, sx8(CPU.d[4]));
        m68k_write16(p + PENDING, CPU.d[4]);
        m68k_write16(p, 3);
        flags_logic16(3);
        return call(56, NOW, 0x1f964);
    case 0x1f964:
        m68k_write32(p + NEXT_EYES, CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return resume(26, 0x1f9ba);
    case 0x1f96a:
        word(4, sx8(CPU.d[4]));
        m68k_write16(p, CPU.d[4]);
        cmp8(CPU.d[4], 4);
        return resume(34, CPU.z ? 0x1f974 : 0x1f996);
    case 0x1f974: return random_delay(6, 60);
    case 0x1f996: return random_delay(15, 180);
    case 0x1f9ba:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.z ? 0x1f9ce : 0x1f9be);
    case 0x1f9be:
        return part(0, m68k_read16(p), 64, UPLOAD, 0x1f9cc);
    case 0x1f9cc:
        CPU.a[7] += 4;
        return resume(16, 0x1f9ce);
    case 0x1f9ce:
        CPU.a[7] += 4;
        restore_regs(3, 6, 2, 2);
        return return_to_caller(84);
    default: abort();
    }
}

native_fn portrait_lookup(uint32_t pc) {
    if (pc >= 0x20142 && pc <= 0x20174) return frame_count;
    if (pc < 0x1f622 || pc > 0x1f9ce) return NULL;
    if (pc < 0x1f714) return extra_frame;
    if (pc < 0x1f804) return mouth_frame;
    return pc < 0x1f8f8 ? pick_eyes : eye_transition;
}
