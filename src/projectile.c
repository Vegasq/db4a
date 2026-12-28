/* $04834A dispatches weapons 18..24 through a relative jump table.
 * The first five launch at the supplied position. The final two take
 * a pair of displacements before calling the unit allocator. */
#include "unit_internal.h"

static uint32_t spawn_projectile(uint32_t position, uint16_t bearing, uint32_t back) {
    push_word(bearing);
    push_long(position);
    push_word(CPU.d[5]);
    push_word(CPU.d[4]);
    push_word(0xffff);
    return call(98, 0x468b2, back);
}

static uint32_t launch(void) {
    uint32_t pc = m68k_cur_block, shot = CPU.a[2], info = CPU.a[3];
    switch (pc) {
    case 0x4834a:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.d[3] = m68k_read32(CPU.a[7] + 36);
        for (int i = 4; i <= 7; ++i) word(i, m68k_read16(CPU.a[7] + 40 + (i - 4)*2));
        CPU.a[2] = 0;
        word(0, lsl16(CPU.d[4], 2));
        CPU.a[3] = m68k_read32(UNIT_TYPES + sx16(CPU.d[0]));
        push_word(CPU.d[7]);
        return call(242, 0x2e256, 0x4837a);
    case 0x4837a:
        CPU.a[7] += 2;
        CPU.a[4] = CPU.d[0];
        push_word(CPU.d[7]);
        return call(58, 0x2e2fa, 0x48386);
    case 0x48386:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x4852c : 0x4838e);
    case 0x4838e:
        CPU.d[0] = sub32(sx16(CPU.d[4]), 18);
        return resume(42, CPU.n ? 0x4852c : 0x4839c);
    case 0x4839c:
        cmp32(CPU.d[0], 6);
        return resume(32, cond_gt() ? 0x4852c : 0x483a6);
    case 0x483a6:
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        move_word(0, m68k_read16(0x483b0 + CPU.d[0]));
        return resume(40, 0x483b0 + sx16(CPU.d[0]));
    case 0x483be: case 0x48490: case 0x48416:
        push_long(CPU.a[4]);
        push_long(CPU.d[3]);
        return call(56, pc == 0x48416 ? 0x115ce : 0x115f4, pc + 10);
    case 0x483c8:
        CPU.a[7] += 8;
        return spawn_projectile(CPU.d[3], CPU.d[0], 0x483da);
    case 0x483da: case 0x484d0:
        CPU.a[7] += 12;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? 0x4852c : (pc == 0x483da ? 0x483e6 : 0x484da));
    case 0x483e6:
        push_word(m68k_read16(info + FIRE_SOUND));
        return call(46, 0xa7d8, 0x483f0);
    case 0x483f0:
        CPU.a[7] += 2;
        m68k_write16(shot + ATTACK_TARGET, CPU.d[7]);
        m68k_write16(shot + HIT_POINTS, CPU.d[6]);
        m68k_write32(shot + DESTINATION, CPU.a[4]);
        test_word_bit(info + 0x38, 0x4000);
        return resume(94, CPU.z ? 0x4844a : 0x4840a);
    case 0x4840a: case 0x48428:
        return call(28, 0x4396, pc + 6);
    case 0x48410:
        byte(0, CPU.d[0] & 15);
        flags_logic8(CPU.d[0]);
        return resume(22, CPU.z ? 0x48428 : 0x48416);
    case 0x48420:
        CPU.a[7] += 8;
        word(3, asr16(CPU.d[0], 8));
        return resume(44, 0x48434);
    case 0x4842e:
        word(0, CPU.d[0] & 255);
        move_word(3, CPU.d[0]);
        return resume(16, 0x48434);
    case 0x48434:
        word(3, add16(CPU.d[3], 8));
        push_word(0);
        push_word(CPU.d[3]);
        push_long(CPU.a[4]);
        return call(74, 0x11688, 0x48444);
    case 0x48444:
        CPU.a[7] += 8;
        m68k_write32(shot + DESTINATION, CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return resume(32, 0x4844a);
    case 0x4844a:
        word(0, m68k_read16(info + RANGE));
        m68k_write8(shot + FIRE_DELAY, CPU.d[0]);
        push_word(CPU.d[7]);
        return call(62, 0x2e38c, 0x4845a);
    case 0x4845a:
        CPU.a[7] += 2;
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(34, CPU.z ? 0x48486 : 0x48462);
    case 0x48462:
        CPU.a[1] = type_record(CPU.a[3]);
        cmp16(m68k_read16(CPU.a[1] + MOVEMENT_CLASS), 4);
        return resume(98, CPU.z ? 0x4847c : 0x48486);
    case 0x4847c:
        CPU.a[1] = shot + FIRE_DELAY;
        byte(0, m68k_read8(CPU.a[1]));
        byte(0, add8(CPU.d[0], CPU.d[0]));
        m68k_write8(CPU.a[1], CPU.d[0]);
        flags_logic8(CPU.d[0]);
        return resume(36, 0x48486);
    case 0x48486:
        cmp16(CPU.d[4], 18);
        return resume(22, CPU.z ? 0x4852c : 0x4848e);
    case 0x4848e:
        return resume(10, 0x48506);
    case 0x4849a:
        CPU.a[7] += 8;
        word(7, CPU.d[0]);
        push_word(32);
        push_word(0);
        push_long(CPU.d[3]);
        return call(90, 0x1162e, 0x484ae);
    case 0x484ae:
        CPU.a[7] += 8;
        push_word(128);
        push_word(CPU.d[7]);
        push_long(CPU.d[0]);
        return call(82, 0x1162e, 0x484be);
    case 0x484be:
        CPU.a[7] += 8;
        return spawn_projectile(CPU.d[0], CPU.d[7], 0x484d0);
    case 0x484da:
        cmp16(CPU.d[4], 24);
        return resume(22, CPU.z ? 0x484e0 : 0x484f2);
    case 0x484e0:
        word(0, m68k_read16(info + RANGE));
        m68k_write8(shot + FIRE_DELAY, CPU.d[0]);
        push_long(shot);
        return call(66, 0x1220c, 0x484f0);
    case 0x484f0:
        CPU.a[7] += 4;
        return resume(16, 0x484f2);
    case 0x484f2:
        m68k_write32(shot + DESTINATION, CPU.a[4]);
        m68k_write16(shot + HIT_POINTS, CPU.d[6]);
        cmp16(CPU.d[6], 15);
        return resume(50, cond_le() ? 0x48506 : 0x48500);
    case 0x48500: {
        uint32_t addr = shot + OBJECT_FLAGS + 1;
        uint8_t flags = m68k_read8(addr);
        CPU.z = !(flags & 64);
        m68k_write8(addr, flags | 64);
        return resume(20, 0x48506);
    }
    case 0x48506:
        CPU.d[0] = lsl32(1, m68k_read16(PLAYER_HOUSE) & 63);
        CPU.d[2] = m68k_read8(shot + VISIBILITY);
        result(CPU.d[0] & CPU.d[2]);
        return resume(82, CPU.z ? 0x4851c : 0x4852c);
    case 0x4851c:
        push_word(2);
        push_long(m68k_read32(shot + POSITION));
        return call(68, 0x19ffe, 0x4852a);
    case 0x4852a:
        CPU.a[7] += 6;
        return resume(16, 0x4852c);
    case 0x4852c:
        CPU.a[0] = shot;
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(96);
    default: abort();
    }
}

native_fn projectile_lookup(uint32_t pc) {
    return pc >= 0x4834a && pc <= 0x4852c ? launch : NULL;
}
