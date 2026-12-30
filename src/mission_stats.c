/* Post-mission score, rank, time and three pairs of bar graphs.
 * A6 refers directly to the caller's argument list at $271DE. */
#include "unit_internal.h"
#include "skirmish.h"

enum { DATA = 0xc00000, CONTROL = 0xc00004, BUFFER = 0xff0000,
       SOUND_TICK = 0xffdc48, RATE = 0xffe010, INPUT = 0xffe41e };

static uint32_t copy_tiles(uint32_t source, uint16_t dest, uint16_t words,
                           unsigned cycles, uint32_t next) {
    CPU.d[0] = 2;
    CPU.d[1] = ((uint32_t)dest << 16) | words;
    flags_logic16(words);
    CPU.a[0] = source;
    return call(cycles, 0x38e, next);
}

static uint32_t backdrop(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x26c64:
        save_regs(0, 7, 0, 6);
        move_word(7, CPU.d[0]);
        return resume(136, 0x26c6a);
    case 0x26c6a:
        word(7, sub16(CPU.d[7], 3));
        return resume(18, CPU.n ? 0x26c6e : 0x26c6a);
    case 0x26c6e:
        word(7, CPU.d[7] + 3);
        word(7, add16(2*CPU.d[7], 2*CPU.d[7]));
        CPU.d[7] = m68k_read32(0x26c58 + sx16(CPU.d[7]));
        CPU.d[4] = 0;
        CPU.a[2] = 0xa2e78;
        move_word(5, 6);
        return resume(70, 0x26c84);
    case 0x26c84:
        CPU.a[0] = m68k_read32(CPU.a[2]);
        CPU.a[2] += 4;
        CPU.a[1] = BUFFER;
        move_word(0, 4096);
        return call(64, 0xc32, 0x26c94);
    case 0x26c94:
        return copy_tiles(BUFFER, CPU.d[4], 2048, 68, 0x26ca8);
    case 0x26ca8: case 0x26cda:
        return call(24, 0xfe4, pc + 4);
    case 0x26cac:
        word(4, add16(CPU.d[4], 4096));
        return resume(22, dbra_word(5) ? 0x26c84 : 0x26cb4);
    case 0x26cb4:
        CPU.a[0] = CPU.d[7];
        CPU.a[1] = BUFFER;
        move_word(0, 4096);
        return call(56, 0xc32, 0x26cc4);
    case 0x26cc4:
        return copy_tiles(BUFFER, 0xc000, 1792, 72, 0x26cda);
    case 0x26cde:
        restore_regs(0, 7, 0, 6);
        return return_to_caller(148);
    default: abort();
    }
}

/* A minute takes 3000 frames on PAL and 3600 on NTSC. Preserve
 * word-sized quotient overflow on very long sessions. */
static uint32_t elapsed(void) {
    if (m68k_cur_block == 0x26ce4) {
        flags_logic8(m68k_read8(0xffe000));
        return resume(22, CPU.z ? 0x26cec : 0x26d12);
    }
    unsigned minute = m68k_cur_block == 0x26cec ? 3600 : 3000;
    save(CPU.d[2]);
    CPU.d[1] = CPU.d[0];
    divide_word(0, minute);
    CPU.d[0] = sx16(CPU.d[0]);
    divide_word(0, 60);
    CPU.d[0] = sx16(CPU.d[0]);
    unsigned minutes = (uint16_t)(CPU.d[0] * 60);
    CPU.d[1] = sub32(CPU.d[1], minutes * minute);
    divide_word(1, minute);
    CPU.d[1] = sx16(CPU.d[1]);
    CPU.d[2] = restore();
    flags_logic32(CPU.d[2]);
    return return_to_caller(650);
}

static void save_sr(bool mask) {
    CPU.a[7] -= 2;
    m68k_write16(CPU.a[7], get_sr());
    if (mask) set_sr(0x2700);
}

static uint32_t digit(uint32_t next) {
    CPU.d[4] = CPU.d[5];
    divide_word(4, 10);
    CPU.d[4] = swap32(CPU.d[4]);
    word(4, add16(CPU.d[4], 0x4530));
    word(0, CPU.d[3]);
    CPU.d[1] = 0x40000000;
    flags_logic32(CPU.d[1]);
    return call(0, 0xf78, next);
}

static uint32_t print_field(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x26d38:
        CPU.cycles += 282;
        save_sr(true);
        save_regs(3, 5, 1, 0);
        CPU.d[5] = CPU.d[0];
        word(2, CPU.d[2] - 1);
        word(3, 2 * CPU.d[2] + CPU.d[1]);
        return digit(0x26d64);
    case 0x26d64:
        CPU.cycles += 34;
        m68k_write16(DATA, CPU.d[4]);
        word(2, sub16(CPU.d[2], 1));
        return CPU.n ? 0x26da6 : 0x26d6e;
    case 0x26d6e:
        word(3, sub16(CPU.d[3], 2));
        divide_word(5, 10);
        CPU.d[5] &= 65535;
        flags_logic16(CPU.d[6]);
        return resume(190, CPU.z ? 0x26d80 : 0x26d84);
    case 0x26d80:
        flags_logic32(CPU.d[5]);
        return resume(14, CPU.z ? 0x26da6 : 0x26d84);
    case 0x26d84:
        CPU.cycles += 204;
        return digit(0x26d9c);
    case 0x26d9c:
        CPU.cycles += 26;
        m68k_write16(DATA, CPU.d[4]);
        flags_logic16(CPU.d[4]);
        return dbra_word(2) ? 0x26d6e : 0x26da6;
    case 0x26da6:
        CPU.cycles += 60;
        restore_regs(3, 5, 1, 0);
        restore_sr();
        return restore();
    case 0x26dae:
        CPU.cycles += 114;
        save_sr(true);
        save_regs(7, 7, 3, 3);
        word(7, CPU.d[0]);
        CPU.a[3] = CPU.a[0];
        m68k_write16(CONTROL, 0x8f02);
        word(0, CPU.d[1]);
        CPU.d[1] = 0x40000000;
        flags_logic32(CPU.d[1]);
        return call(0, 0xf78, 0x26dd0);
    case 0x26dd0:
        word(7, sub16(CPU.d[7], 1));
        return resume(8, 0x26dd2);
    case 0x26dd2:
        CPU.cycles += 42;
        word(0, 0x4500 + m68k_read8(CPU.a[3]++));
        CPU.x = false;
        m68k_write16(DATA, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return dbra_word(7) ? 0x26dd2 : 0x26de2;
    case 0x26de2:
        CPU.cycles += 52;
        restore_regs(7, 7, 3, 3);
        restore_sr();
        return restore();
    default: abort();
    }
}

static uint32_t number(uint32_t next, unsigned cycles, uint16_t dest, unsigned width, bool pad) {
    word(1, dest);
    word(2, width);
    save(CPU.d[6]);
    CPU.d[6] = pad;
    flags_logic32(pad);
    return call(cycles, 0x26d38, next);
}

static uint32_t titles(void) {
    uint32_t pc = m68k_cur_block, args = CPU.a[6];
    switch (pc) {
    case 0x26e36:
        CPU.d[7] = CPU.d[0];
        CPU.d[6] = CPU.d[1];
        return copy_tiles(0x50c2c, 0xa000, 2048, 80, 0x26e50);
    case 0x26e50: case 0x26e7e: case 0x26f32:
        return call(24, 0xfe4, pc + 4);
    case 0x26e54: case 0x26f06:
        if (pc == 0x26f06) word(7, CPU.d[0]);
        CPU.a[0] = pc == 0x26e54 ? 0xa5d86 : 0xa5e5c;
        CPU.a[1] = BUFFER;
        move_word(0, 4096);
        if (pc == 0x26e54) return call(72, 0xc32, 0x26e68);
        return call(76, 0xc32, 0x26f1c);
    case 0x26e68: case 0x26f1c:
        return copy_tiles(BUFFER, 0xee00, 1792, 72, pc + 22);
    case 0x26e82:
        CPU.d[0] = CPU.d[6];
        return number(0x26e94, 60, 0xef92, 5, false);
    case 0x26e94:
        CPU.d[6] = restore();
        result(CPU.d[7]);
        return call(34, 0x26ce4, 0x26e9c);
    case 0x26e9c:
        CPU.d[7] = CPU.d[1];
        return number(0x26eae, 60, 0xefbc, 2, false);
    case 0x26eae:
        CPU.d[6] = restore();
        CPU.d[0] = CPU.d[7];
        return number(0x26ec2, 72, 0xefc2, 2, true);
    case 0x26ec2:
        CPU.d[6] = restore();
        word(0, CPU.d[6]);
        CPU.a[0] = 0xa68da;
        CPU.a[1] = 0xa68ca;
        flags_logic16(m68k_read16(args + 24));
        return resume(78, CPU.z ? 0x26eee : 0x26eda);
    case 0x26eda:
        cmp16(m68k_read16(args + 4), 9);
        return resume(30, CPU.z ? 0x26ee4 : 0x26eee);
    case 0x26ee4:
        CPU.a[0] = 0xa6962;
        return resume(30, 0x26ef8);
    case 0x26eee:
        cmp16(CPU.d[0], m68k_read16(CPU.a[1]));
        CPU.a[1] += 2;
        return resume(18, CPU.c ? 0x26ef8 : 0x26ef2);
    case 0x26ef2:
        CPU.a[0] += 17;
        return resume(22, 0x26eee);
    case 0x26ef8:
        word(0, 17);
        move_word(1, 0xf198);
        return call(34, 0x26dae, 0x26f04);
    case 0x26f04: return return_to_caller(16);
    case 0x26f36:
        CPU.d[7] = (uint16_t)(CPU.d[7] - 1) * 24;
        word(7, add16(CPU.d[7], m68k_read16(PLAYER_HOUSE) << 3));
        CPU.a[0] = m68k_read32(0x8811c + sx16(CPU.d[7]));
        word(0, 10);
        move_word(1, 0xf41e);
        return call(188, 0x26dae, 0x26f5c);
    case 0x26f5c:
        CPU.d[0] = 9 * m68k_read16(PLAYER_HOUSE);
        CPU.a[0] = 0xa6974 + sx16(CPU.d[0]);
        word(0, 9);
        move_word(1, 0xf220);
        return call(152, 0x26dae, 0x26f7a);
    case 0x26f7a:
        CPU.d[0] = m68k_read16(args + 4);
        return number(0x26f90, 76, 0xf32c, 1, false);
    case 0x26f90:
        CPU.d[6] = restore();
        flags_logic32(CPU.d[6]);
        return return_to_caller(28);
    default: abort();
    }
}

/* Each eight pixels use one full bar tile. The last tile always
 * encodes the remainder, even when the remainder is zero. */
static uint32_t bar(void) {
    switch (m68k_cur_block) {
    case 0x26dea:
        CPU.cycles += 102;
        save_sr(false);
        save_regs(3, 4, 1, 0);
        word(3, CPU.d[0]);
        m68k_write16(CONTROL, 0x8f02);
        word(0, CPU.d[1]);
        CPU.d[1] = 0x40000000;
        flags_logic32(CPU.d[1]);
        return call(0, 0xf78, 0x26e06);
    case 0x26e06:
        word(0, CPU.d[3]);
        word(3, sub16(asr16(CPU.d[3], 3), 1));
        return resume(36, CPU.n ? 0x26e1e : 0x26e0e);
    case 0x26e0e:
        word(4, add16(23, CPU.d[2]));
        return resume(12, 0x26e14);
    case 0x26e14:
        CPU.cycles += 26;
        m68k_write16(DATA, CPU.d[4]);
        flags_logic16(CPU.d[4]);
        return dbra_word(3) ? 0x26e14 : 0x26e1e;
    case 0x26e1e:
        CPU.cycles += 96;
        word(0, CPU.d[0] & 7);
        word(2, CPU.d[2] + 24 + CPU.d[0]);
        m68k_write16(DATA, CPU.d[2]);
        restore_regs(3, 4, 1, 0);
        restore_sr();
        return restore();
    default: abort();
    }
}

static uint32_t count_up(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x26f94:
        save_regs(0, 7, 1, 0);
        word(5, CPU.d[0]);
        word(6, CPU.d[1]);
        word(7, CPU.d[2]);
        CPU.d[4] = CPU.a[4] = 0;
        m68k_write16(SOUND_TICK, 0);
        flags_logic16(0);
        return resume(124, 0x26fac);
    case 0x26fac: case 0x27014:
        return call(24, 0xfd4, pc + 4);
    case 0x26fb0:
        word(0, CPU.d[4]);
        word(2, CPU.d[7]);
        move_word(1, CPU.d[6]);
        return call(30, 0x26dea, 0x26fba);
    case 0x26fba: case 0x26ff8: {
        bool last = pc == 0x26ff8;
        if (!last) word(4, CPU.d[4] + 1);
        CPU.d[0] = (uint16_t)(last ? CPU.d[5] : CPU.a[4]);
        return number(last ? 0x2700e : 0x26fd2, last ? 76 : 84,
                      add16(CPU.d[6], 44), 5, false);
    }
    case 0x26fd2: {
        CPU.d[6] = restore();
        uint16_t tick = add16(m68k_read16(SOUND_TICK), 1);
        m68k_write16(SOUND_TICK, tick);
        move_word(0, tick & 3);
        return resume(70, CPU.z ? 0x26fe6 : 0x26ff2);
    }
    case 0x26fe6:
        push_word(52);
        return call(42, 0xa7d8, 0x26ff0);
    case 0x26ff0:
        CPU.a[7] += 2;
        return resume(16, 0x26ff2);
    case 0x26ff2:
        CPU.a[4] += sx16(CPU.d[3]);
        cmp16(CPU.d[5], CPU.a[4]);
        return resume(22, cond_hi() ? 0x26fac : 0x26ff8);
    case 0x2700e:
        CPU.d[6] = restore();
        move_word(0, 10);
        return resume(20, 0x27014);
    case 0x27018: return resume(10, dbra_word(0) ? 0x27014 : 0x2701c);
    case 0x2701c:
        restore_regs(0, 7, 1, 0);
        return return_to_caller(92);
    default: abort();
    }
}

static uint32_t scroll(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x27022:
        CPU.a[2] = BUFFER;
        CPU.d[2] = 0x10000;
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(40, 0x27030);
    case 0x27030: case 0x27076:
        return call(24, 0xfd4, pc + 4);
    case 0x27034: case 0x2707a: case 0x270c6:
        CPU.cycles += pc == 0x270c6 ? 100 : 140;
        m68k_write16(CONTROL, 0x8f02);
        m68k_write16(CONTROL, 0x4000);
        m68k_write16(CONTROL, 16);
        m68k_write16(DATA, CPU.d[3] >> 16);
        if (pc == 0x270c6) {
            flags_logic32(CPU.d[3]);
            return restore();
        }
        if (pc == 0x27034) {
            CPU.d[2] = add32(CPU.d[2], 0x2000);
            cmp32(CPU.d[2], 0x100000);
            return cond_lt() ? 0x2706c : 0x27064;
        }
        CPU.d[2] = sub32(CPU.d[2], 0x2000);
        cmp32(CPU.d[2], 0x10000);
        return cond_gt() ? 0x270b2 : 0x270aa;
    case 0x27064: case 0x270aa:
        CPU.d[3] = add32(CPU.d[3], pc == 0x27064 ? 0x100000 : 0x10000);
        return resume(34, pc + 10);
    case 0x2706c: case 0x270b2:
        CPU.d[3] = add32(CPU.d[3], CPU.d[2]);
        return resume(8, pc + 2);
    case 0x2706e: case 0x270b4:
        cmp32(CPU.d[3], pc == 0x2706e ? 0x700000 : 0xe00000);
        return resume(32, cond_lt() ? pc - 62 : pc + 8);
    case 0x270bc:
        CPU.d[3] = 0xe00000;
        flags_logic32(CPU.d[3]);
        return call(36, 0xfd4, 0x270c6);
    default: abort();
    }
}

static uint32_t scale(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x270ea: case 0x270f4:
        cmp16(CPU.d[pc == 0x270f4], 65000);
        return resume(22, CPU.c ? pc + 10 : pc + 6);
    case 0x270f0: case 0x270fa:
        move_word(pc == 0x270fa, 65000);
        return resume(8, pc + 4);
    case 0x270fe:
        cmp16(CPU.d[1], CPU.d[0]);
        return resume(14, CPU.c ? 0x27104 : 0x27102);
    case 0x27102:
        move_word(0, CPU.d[1]);
        return resume(4, 0x27104);
    case 0x27104:
        cmp16(CPU.d[0], 168);
        return resume(22, cond_hi() ? 0x2710e : 0x2710a);
    case 0x2710a:
        result(1);
        return return_to_caller(24);
    case 0x2710e:
        CPU.d[0] &= 65535;
        divide_word(0, 168);
        word(0, add16(CPU.d[0], 1));
        return return_to_caller(180);
    default: abort();
    }
}

/* Copy the visible results to the other half of the scrolling plane.
 * The final read goes one longword beyond the 1,792-word upload. */
static uint32_t plane(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x2711c:
        CPU.cycles += 138;
        save_regs(2, 7, 1, 0);
        save_sr(true);
        m68k_write16(CONTROL, 0x8f02);
        word(0, 0xee00);
        CPU.d[1] = 0;
        flags_logic32(0);
        return call(0, 0xf78, 0x27138);
    case 0x27138:
        CPU.a[0] = BUFFER;
        move_word(7, 896);
        return resume(28, 0x27142);
    case 0x27142: {
        CPU.cycles += 38;
        uint32_t value = m68k_read32(DATA);
        m68k_write32(CPU.a[0], value);
        flags_logic32(value);
        CPU.a[0] += 4;
        return dbra_word(7) ? pc : 0x2714c;
    }
    case 0x2714c:
        CPU.cycles += 80;
        restore_sr();
        return copy_tiles(BUFFER, 0xe000, 1792, 0, 0x27164);
    case 0x27164: return call(24, 0xfe4, 0x27168);
    case 0x27168: return call(24, 0xfd4, 0x2716c);
    case 0x2716c:
        CPU.cycles += 64;
        m68k_write16(CONTROL, 0x8f02);
        CPU.d[0] = 0;
        CPU.d[1] = 0x40000010;
        flags_logic32(CPU.d[1]);
        return call(0, 0xf78, 0x27180);
    case 0x27180:
        CPU.cycles += 96;
        m68k_write16(DATA, 0);
        flags_logic16(0);
        restore_regs(2, 7, 1, 0);
        return restore();
    case 0x2718e: return call(24, 0x4e8, 0x27192);
    case 0x27192: return call(24, 0x536, 0x27196);
    case 0x27196:
        word(0, 0);
        move_word(1, 64);
        return call(40, 0x47a, 0x271a2);
    case 0x271a2: return call(24, 0x41c, 0x271a6);
    case 0x271a6:
        CPU.cycles += 96;
        m68k_write16(CONTROL, 0x9100);
        m68k_write16(CONTROL, 0x9200);
        m68k_write16(CONTROL, 0x9011);
        m68k_write16(CONTROL, 0x8700);
        flags_logic16(0x8700);
        return restore();
    default: abort();
    }
}

static uint32_t screen(void) {
    uint32_t pc = m68k_cur_block, args = CPU.a[6];
    switch (pc) {
    case 0x271de:
        CPU.cycles += 254;
        CPU.a[0] = CPU.a[7];
        push_word(m68k_read16(RATE));
        push_word(m68k_read16(INPUT));
        m68k_write8(INPUT, 0);
        /* The campaign never returns through the mission frame here.
         * A standalone battle needs the original A6 to unwind to title. */
        if (!skirmish.active) CPU.a[6] = CPU.a[0];
        set_sr(0x2700);
        m68k_write32(0xffffe002, 0);
        set_sr(0x2000);
        save_regs(0, 7, 0, 6);
        if (skirmish.active) CPU.a[6] = CPU.a[0];
        return call(0, 0x4372, 0x27206);
    case 0x27206:
        m68k_write16(RATE, 3);
        flags_logic16(3);
        return call(40, 0xa8c, 0x27210);
    case 0x27210: return call(18, 0x2718e, 0x27214);
    case 0x27214:
        move_word(0, m68k_read16(args + 4));
        return call(30, 0x26c64, 0x2721c);
    case 0x2721c:
        CPU.a[0] = 0xa5d06;
        return call(44, 0xa8a, 0x27226);
    case 0x27226:
        CPU.d[0] = m68k_read32(args + 8);
        CPU.d[1] = m68k_read16(args + 6);
        flags_logic16(CPU.d[1]);
        return call(54, 0x26e36, 0x27234);
    case 0x27234: case 0x272ea:
        return call(18, 0x27022, pc + 4);
    case 0x27238: case 0x27266: case 0x27294: {
        unsigned offset = pc == 0x27238 ? 12 : pc == 0x27266 ? 16 : 20;
        word(0, m68k_read16(args + offset));
        move_word(1, m68k_read16(args + offset + 2));
        return call(42, 0x270ea, pc + 12);
    }
    case 0x27244: case 0x27272: case 0x272a0:
    case 0x27256: case 0x27284: case 0x272b2: {
        static const uint16_t dest[] = {0xf494, 0xf714, 0xf994};
        unsigned row = (pc - 0x27244) / 46;
        bool second = (pc - 0x27244) % 46;
        if (!second) word(3, CPU.d[0]);
        word(0, m68k_read16(args + 12 + 4*row + 2*second));
        word(1, dest[row] + 128*second);
        move_word(2, second ? 0x2500 : 0x500);
        return call(second ? 46 : 50, 0x26f94, pc + (second ? 16 : 18));
    }
    case 0x272c2: return call(18, 0x2711c, 0x272c6);
    case 0x272c6: case 0x272ee: return call(24, 0xfd4, pc + 4);
    case 0x272ca: case 0x272f2: return call(24, 0xec0, pc + 4);
    case 0x272ce: case 0x272f6:
        move_word(0, CPU.d[0] & 240);
        return resume(22, CPU.z ? pc - 8 : pc + 6);
    case 0x272d4:
        if (skirmish.active) return resume(22, 0x272fc);
        flags_logic16(m68k_read16(args + 24));
        return resume(22, CPU.z ? 0x272fc : 0x272da);
    case 0x272da:
        word(0, m68k_read16(args + 4));
        cmp16(CPU.d[0], 9);
        return resume(34, cond_ge() ? 0x272fc : 0x272e6);
    case 0x272e6: return call(18, 0x26f06, 0x272ea);
    case 0x272fc: return call(28, 0x2ddca, 0x27302);
    case 0x27302:
        push_word(m68k_read16(RATE));
        m68k_write16(RATE, 3);
        flags_logic16(3);
        return call(58, 0xa8c, 0x27310);
    case 0x27310:
        m68k_write16(RATE, m68k_read16(CPU.a[7]));
        CPU.a[7] += 2;
        flags_logic16(m68k_read16(RATE));
        return call(44, 0x2ddd6, 0x2731a);
    case 0x2731a:
        CPU.cycles += 200;
        m68k_write16(CONTROL, 0x9001);
        restore_regs(0, 7, 0, 6);
        m68k_write16(INPUT, m68k_read16(CPU.a[7]));
        CPU.a[7] += 2;
        m68k_write16(RATE, m68k_read16(CPU.a[7]));
        CPU.a[7] += 2;
        flags_logic16(m68k_read16(RATE));
        return restore();
    default: abort();
    }
}

native_fn mission_stats_lookup(uint32_t pc) {
    if (pc < 0x26c64 || pc > 0x2731a) return NULL;
    if (pc < 0x26ce4) return backdrop;
    if (pc < 0x26d38) return elapsed;
    if (pc < 0x26dea) return print_field;
    if (pc < 0x26e36) return bar;
    if (pc < 0x26f94) return titles;
    if (pc < 0x27022) return count_up;
    if (pc < 0x270ea) return scroll;
    if (pc < 0x2711c) return scale;
    if (pc < 0x271de) return plane;
    return screen;
}
