/* The attract/tutorial program drives two independently compressed tile
 * planes, a pointer and a caption. Preserve the guest command cursor (A2)
 * and the loop anchor (A5) across individual scheduler calls. */
#include "unit_internal.h"

enum { FRONT = 0xff1c00, BACKGROUND = 0xff7400, COMMANDS = 0x4192e };

static uint32_t planes(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x41662:
        save_regs(1, 0, 2, 3);
        CPU.a[2] = m68k_read32(CPU.a[7] + 12);
        CPU.a[3] = 0x416da + m68k_read16(CPU.a[7] + 16) * 12;
        result(m68k_read32(CPU.a[3]));
        CPU.a[3] += 4;
        return resume(188, CPU.z ? 0x4168a : 0x41682);
    case 0x41682:
        CPU.a[0] = CPU.d[0];
        CPU.a[1] = 0;
        return call(36, 0xcd8, 0x4168a);
    case 0x4168a:
        m68k_write32(CPU.a[2], m68k_read32(CPU.a[3]));
        CPU.a[3] += 4;
        m68k_write32(CPU.a[2] + 10, m68k_read32(CPU.a[3]));
        m68k_write32(CPU.a[2] + 6, 0xff0000);
        m68k_write32(CPU.a[2] + 16, 0xff0e00);
        m68k_write16(CPU.a[2] + 4, 0);
        m68k_write16(CPU.a[2] + 14, 0);
        result(m68k_read32(CPU.a[2]));
        return resume(146, CPU.z ? 0x416be : 0x416b0);
    case 0x416b0: case 0x416c6:
        CPU.a[0] = CPU.d[0];
        CPU.a[1] = pc == 0x416b0 ? FRONT : BACKGROUND;
        result(-1);
        return call(56, 0xc32, pc + 14);
    case 0x416be:
        result(m68k_read32(CPU.a[2] + 10));
        return resume(26, CPU.z ? 0x416d4 : 0x416c6);
    case 0x416d4:
        restore_regs(1, 0, 2, 3);
        return return_to_caller(44);
    case 0x4176a:
        save_regs(2, 3, 2, 3);
        CPU.a[2] = m68k_read32(CPU.a[7] + 20);
        word(2, m68k_read16(CPU.a[7] + 24));
        word(3, m68k_read16(CPU.a[7] + 26));
        move_word(0, CPU.d[2]);
        return resume(98, CPU.z ? 0x41780 : 0x4178a);
    case 0x41780: case 0x4178a:
        CPU.a[0] = pc == 0x41780 ? FRONT : BACKGROUND;
        return resume(pc == 0x41780 ? 22 : 12, 0x41790);
    case 0x41790:
        CPU.a[2] += 10 * (uint16_t)CPU.d[0];
        result(m68k_read32(CPU.a[2]));
        CPU.a[2] += 4;
        return resume(104, CPU.z ? 0x417d4 : 0x4179c);
    case 0x4179c:
        CPU.a[0] += sx16(m68k_read16(CPU.a[2]));
        CPU.a[3] = CPU.a[1] = m68k_read32(CPU.a[2] + 2);
        return call(50, 0x417e0, 0x417a8);
    case 0x417a8:
        cmp16(CPU.d[0], -1);
        return resume(22, CPU.z ? 0x417d6 : 0x417b0);
    case 0x417b0:
        m68k_write16(CPU.a[2], add16(m68k_read16(CPU.a[2]), CPU.d[0]));
        flags_logic16(CPU.d[3]);
        return resume(22, CPU.z ? 0x417d4 : 0x417b8);
    case 0x417b8:
        CPU.a[0] = CPU.a[3];
        word(2, add16(CPU.d[2], CPU.d[2]));
        CPU.a[1] = sx16(m68k_read16(0x417dc + sx16(CPU.d[2])));
        CPU.d[1] = ((uint32_t)m68k_read16(CPU.a[1]) << 16) | 0x700;
        result(2);
        return call(94, 0x38e, 0x417d4);
    case 0x417d4:
        result(0);
        return resume(8, 0x417d6);
    case 0x417d6:
        restore_regs(2, 3, 2, 3);
        return return_to_caller(60);
    default: abort();
    }
}

/* Counted delta packets can start on an odd byte. Each visible row
 * has 40 cells in a plane with stride 64. $80 skips unchanged cells. */
static void pair(unsigned reg) {
    word(reg, lsl16((CPU.d[reg] & 0xff00) | m68k_read8(CPU.a[0]), 8));
    byte(reg, m68k_read8(CPU.a[0] + 1));
}

static uint32_t delta(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x417e0:
        save_regs(5, 7, 1, 0);
        save(CPU.d[2]);
        CPU.d[5] = 0;
        pair(6);
        cmp16(CPU.d[6], -1);
        return resume(108, CPU.z ? 0x4189c : 0x417f6);
    case 0x417f6:
        CPU.a[0] += 2;
        word(7, CPU.d[6]);
        word(6, add16(CPU.d[6], 2));
        return resume(28, 0x417fc);
    case 0x417fc:
        CPU.d[0] = m68k_read8(CPU.a[0]++);
        cmp8(CPU.d[0], 128);
        return resume(38, CPU.z ? 0x41868 : 0x41808);
    case 0x41808: return resume(10, CPU.n ? 0x4180c : 0x41836);
    case 0x4180c:
        pair(1);
        CPU.a[0] += 2;
        word(7, CPU.d[7] - 2);
        word(0, sub16(CPU.d[0], 1));
        return resume(66, 0x4181a);
    case 0x4181a: case 0x41842:
        if (pc == 0x41842) {
            pair(1);
            CPU.a[0] += 2;
        }
        m68k_write16(CPU.a[1], CPU.d[1]);
        CPU.a[1] += 2;
        word(5, add16(CPU.d[5], 1));
        cmp16(CPU.d[5], 40);
        return resume(pc == 0x4181a ? 38 : 88, (pc == 0x4181a ? 0x41826 : 0x41858) +
                      (cond_lt() ? 8 : 0));
    case 0x41826: case 0x41858:
        CPU.a[1] += 48;
        CPU.d[5] = 0;
        flags_logic32(0);
        return resume(24, pc + 8);
    case 0x4182e: case 0x41860:
        return resume(10, dbra_word(0) ? (pc == 0x4182e ? 0x4181a : 0x41842) : pc + 4);
    case 0x41832: case 0x41864: return resume(10, 0x4188e);
    case 0x41836:
        CPU.d[0] &= ~128u;
        word(2, 2 * CPU.d[0]);
        word(7, CPU.d[7] - CPU.d[2]);
        CPU.d[0] = sub32(CPU.d[0], 1);
        return resume(42, 0x41842);
    case 0x41868:
        CPU.d[2] = m68k_read8(CPU.a[0]++);
        word(7, CPU.d[7] - 1);
        CPU.d[0] = 2 * CPU.d[2];
        CPU.a[1] += CPU.d[0];
        word(5, add16(CPU.d[5], CPU.d[2]));
        cmp16(CPU.d[5], 40);
        return resume(70, cond_lt() ? 0x4188e : 0x4187e);
    case 0x4187e:
        CPU.d[5] = sx16(CPU.d[5]);
        divide_word(5, 40);
        CPU.d[0] = 48 * (uint16_t)CPU.d[5];
        CPU.a[1] += CPU.d[0];
        CPU.d[5] = swap32(CPU.d[5]);
        flags_logic32(CPU.d[5]);
        return resume(238, 0x4188e);
    case 0x4188e:
        word(7, sub16(CPU.d[7], 1));
        return resume(18, CPU.z ? 0x41894 : 0x417fc);
    case 0x41894:
        CPU.d[0] = 0;
        move_word(0, CPU.d[6]);
        return resume(22, 0x4189e);
    case 0x4189c:
        result(-1);
        return resume(8, 0x4189e);
    case 0x4189e:
        CPU.d[2] = restore();
        restore_regs(5, 7, 1, 0);
        return return_to_caller(60);
    default: abort();
    }
}

static uint32_t wait_input(void) {
    switch (m68k_cur_block) {
    case 0x418a4:
        push_word(CPU.d[2]);
        word(2, sub16(m68k_read16(CPU.a[7] + 6), 1));
        return resume(30, 0x418ac);
    case 0x418ac: return call(24, 0xec0, 0x418b0);
    case 0x418b0:
        CPU.z = !(CPU.d[0] & 128);
        return resume(18, CPU.z ? 0x418b8 : 0x418ce);
    case 0x418b8:
        move_word(0, CPU.d[0] & 0x70);
        return resume(22, CPU.z ? 0x418c0 : 0x418c8);
    case 0x418c0: return call(24, 0xfd4, 0x418c4);
    case 0x418c4: return resume(10, dbra_word(2) ? 0x418ac : 0x418c8);
    case 0x418c8: case 0x418ce:
        result(m68k_cur_block == 0x418ce ? UINT32_MAX : 0);
        return resume(m68k_cur_block == 0x418ce ? 18 : 8, 0x418ca);
    case 0x418ca:
        move_word(2, m68k_read16(CPU.a[7]));
        CPU.a[7] += 2;
        return return_to_caller(24);
    default: abort();
    }
}

static uint16_t next_word(void) {
    uint16_t value = m68k_read16(CPU.a[2]);
    CPU.a[2] += 2;
    return value;
}

static uint32_t next_long(void) {
    uint32_t value = m68k_read32(CPU.a[2]);
    CPU.a[2] += 4;
    return value;
}

static uint32_t commands(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x418d4:
        save_regs(2, 7, 0, 6);
        CPU.a[6] = m68k_read32(CPU.a[7] + 56);
        word(0, m68k_read16(CPU.a[7] + 60));
        CPU.a[0] = 0x4190e;
        word(0, 2 * CPU.d[0]);
        word(0, add16(CPU.d[0], CPU.d[0]));
        result(m68k_read32(CPU.a[0] + sx16(CPU.d[0])));
        return resume(196, CPU.z ? 0x41908 : 0x418f0);
    case 0x418f0:
        CPU.a[2] = CPU.d[0];
        return resume(4, 0x418f2);
    case 0x418f2:
        move_word(0, next_word());
        return resume(18, CPU.z ? 0x41908 : 0x418f8);
    case 0x418f8:
        CPU.a[0] = COMMANDS;
        move_word(0, m68k_read16(COMMANDS + sx16(CPU.d[0])));
        return call(56, COMMANDS + sx16(CPU.d[0]), 0x41904);
    case 0x41904:
        flags_logic32(CPU.d[0]);
        return resume(14, CPU.z ? 0x418f2 : 0x41908);
    case 0x41908:
        restore_regs(2, 7, 0, 6);
        return return_to_caller(132);

    case 0x41964:
        push_word(next_word());
        return call(42, 0x418a4, 0x4196c);
    case 0x4196c:
        CPU.a[7] += 2;
        return return_to_caller(32);
    case 0x41970:
        push_word(next_word());
        push_long(CPU.a[6]);
        return call(56, 0x41662, 0x4197a);
    case 0x4197a: case 0x41a4a:
        CPU.a[7] += 6;
        result(0);
        return return_to_caller(40);
    case 0x41980:
        CPU.d[0] = UINT32_MAX;
        push_word(-1);
        push_word(next_word());
        push_long(CPU.a[6]);
        return call(74, 0x4176a, 0x4198e);
    case 0x4198e: case 0x419f4:
        if (pc == 0x4198e) CPU.a[7] += 8;
        else CPU.a[2] += 4;
        word(7, CPU.d[0]);
        result(0);
        return return_to_caller(44);
    case 0x41996: case 0x419c6:
        if (pc == 0x419c6) word(6, next_word());
        CPU.a[5] = CPU.a[2];
        result(0);
        return return_to_caller(pc == 0x41996 ? 28 : 36);
    case 0x4199c:
        cmp16(CPU.d[7], next_word());
        return resume(18, CPU.z ? 0x419a4 : 0x419a2);
    case 0x419ce:
        word(6, sub16(CPU.d[6], 1));
        return resume(18, CPU.z ? 0x419d6 : 0x419d4);
    case 0x419a2: case 0x419d4:
        CPU.a[2] = CPU.a[5];
        return resume(4, pc + 2);
    case 0x419a4: case 0x419b4: case 0x419d6: case 0x41a3a:
    case 0x41a56: case 0x41ad4: case 0x41adc: case 0x41b0a:
        result(0);
        return return_to_caller(24);
    case 0x419a8:
        CPU.a[2] = m68k_read32(CPU.a[2]);
        result(0);
        return return_to_caller(36);
    case 0x419ae: return call(28, 0x4330, 0x419b4);
    case 0x419b8:
        push_long(next_long());
        return call(50, 0x4320, 0x419c0);
    case 0x419c0: case 0x41a08: case 0x41a64:
        CPU.a[7] += 4;
        result(0);
        return return_to_caller(40);
    case 0x419da:
        word(3, sub16(m68k_read16(CPU.a[2] + 2), 1));
        return resume(20, 0x419e0);
    case 0x419e0:
        CPU.d[0] = 0;
        push_word(0);
        push_word(m68k_read16(CPU.a[2]));
        push_long(CPU.a[6]);
        return call(74, 0x4176a, 0x419ee);
    case 0x419ee:
        CPU.a[7] += 8;
        return resume(26, dbra_word(3) ? 0x419e0 : 0x419f4);
    case 0x419fc:
        CPU.d[0] = next_word();
        push_long(CPU.d[0]);
        return call(58, 0x2ddae, 0x41a08);
    case 0x41a0e: case 0x41a1a: case 0x41a24:
        if (pc != 0x41a24) m68k_write16(CPU.a[6] + 4, 0);
        if (pc != 0x41a1a) m68k_write16(CPU.a[6] + 14, 0);
        result(0);
        return return_to_caller(pc == 0x41a0e ? 48 : 40);
    default: abort();
    }
}

static uint32_t animate(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x41a2e: return call(28, 0x130f0, 0x41a34);
    case 0x41a34: return call(28, 0x13120, 0x41a3a);
    case 0x41a3e:
        for (unsigned i = 0; i < 3; ++i) push_word(next_word());
        return call(70, 0x1314a, 0x41a4a);
    case 0x41a50: return call(28, 0x131c0, 0x41a56);
    case 0x41a5a:
        push_word(next_word());
        push_word(next_word());
        return call(56, 0x131f8, 0x41a64);
    case 0x41a6a: case 0x41a9c:
        save_regs(2, 7, 2, 6);
        CPU.a[2] = 0xffd70c;
        move_word(7, 31);
        return resume(128, pc + 14);
    case 0x41a78: case 0x41aaa: {
        CPU.cycles += 60;
        uint16_t y = m68k_read16(CPU.a[2] + 2);
        m68k_write16(CPU.a[2] + 2, pc == 0x41a78 ? sub16(y, 3) : add16(y, 3));
        set_sr(0x2700);
        CPU.a[0] = sx16(m68k_read16(0xfff5b0));
        return call(0, 0x1088, pc + 16);
    }
    case 0x41a88: case 0x41aba:
        CPU.cycles += 32;
        set_sr(0x2000);
        return call(0, 0xfd4, pc + 8);
    case 0x41a90: case 0x41ac2:
        return resume(10, dbra_word(7) ? pc - 24 : pc + 4);
    case 0x41a94: case 0x41ac6:
        restore_regs(2, 7, 2, 6);
        result(0);
        return return_to_caller(124);
    case 0x41ace:
        CPU.a[0] = next_long();
        return call(36, 0xf56, 0x41ad4);
    case 0x41ad8: return call(24, 0xfd4, 0x41adc);
    case 0x41ae0:
        word(0, 28);
        move_word(1, 32);
        CPU.a[0] = CPU.a[2];
        return call(48, 0x42956, 0x41af0);
    case 0x41af0:
        flags_logic8(m68k_read8(CPU.a[2]++));
        return resume(18, CPU.z ? 0x41af4 : 0x41af0);
    case 0x41af4:
        CPU.a[2] = add32(CPU.a[2], 1) & ~1u;
        result(0);
        return return_to_caller(72);
    case 0x41b04: return call(28, 0x429ca, 0x41b0a);
    case 0x41b0e:
        save_regs(2, 3, 1, 0);
        return call(52, 0xfe4, 0x41b16);
    case 0x41b16:
        word(2, 27);
        move_word(3, m68k_read16(0xffe024));
        return resume(20, 0x41b1e);
    case 0x41b1e:
        CPU.a[0] = 0;
        CPU.d[1] = (CPU.d[3] << 16) | 80;
        move_word(0, 0x301);
        return call(56, 0x38e, 0x41b30);
    case 0x41b30:
        word(3, add16(CPU.d[3], 128));
        return resume(22, dbra_word(2) ? 0x41b1e : 0x41b38);
    case 0x41b38:
        restore_regs(2, 3, 1, 0);
        result(0);
        return return_to_caller(52);
    default: abort();
    }
}

static uint32_t scene(uint16_t id, uint32_t back) {
    slot_word(id);
    save(CPU.a[6] - 48);
    return call(64, 0x418d4, back);
}

static uint32_t tutorial(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x30674:
        link_frame(52);
        CPU.a[7] += 52;
        save_regs(3, 7, 2, 3);
        CPU.a[7] -= 24;
        return call(116, 0x2dc98, 0x30684);
    case 0x30684:
        slot_word(5);
        return call(40, 0x43c2, 0x3068e);
    case 0x3068e:
        CPU.a[2] = sx16(CPU.d[0]);
        CPU.d[0] = 0;
        slot_long(0);
        return call(52, 0x4792, 0x3069a);
    case 0x3069a:
        CPU.d[3] = CPU.d[0];
        flags_logic32(CPU.d[3]);
        return call(32, 0x4330, 0x306a2);
    case 0x306a2: return call(28, 0x4304, 0x306a8);
    case 0x306a8:
        slot_word(0xb800);
        return call(40, 0x4484, 0x306b2);
    case 0x306b2:
        word(6, CPU.d[0]);
        slot_word(0xbc00);
        return call(44, 0x44a2, 0x306be);
    case 0x306be:
        word(7, CPU.d[0]);
        slot_word(0xc000);
        return call(44, 0x4448, 0x306ca);
    case 0x306ca:
        word(4, CPU.d[0]);
        slot_word(0xe000);
        return call(44, 0x4466, 0x306d6);
    case 0x306d6:
        word(5, CPU.d[0]);
        slot_word(1);
        return call(44, 0x43a2, 0x306e2);
    case 0x306e2:
        CPU.d[0] = 0;
        slot_word(0);
        push_word(0);
        return call(54, 0xc7e82, 0x306ee);
    case 0x306ee:
        CPU.a[7] += 2;
        slot_word(1);
        push_word(0);
        return call(70, 0x4430, 0x306fe);
    case 0x306fe:
        CPU.a[7] += 2;
        slot_word(0);
        return call(56, 0x17ba0, 0x3070a);
    case 0x3070a:
        slot_word(0);
        return call(40, 0x17b68, 0x30714);
    case 0x30714: return call(28, 0x130f0, 0x3071a);
    case 0x3071a: return call(28, 0x42948, 0x30720);
    case 0x30720: return call(28, 0x13120, 0x30726);
    case 0x30726:
        flags_logic8(m68k_read8(0xffdc50));
        return resume(26, CPU.z ? 0x30738 : 0x3072e);
    case 0x3072e:
        CPU.d[0] = 5;
        slot_long(5);
        return call(48, 0x2dd1e, 0x30738);
    case 0x30738: return scene(0, 0x30746);
    case 0x3074e: return scene(1, 0x3075c);
    case 0x30764: return scene(3, 0x30772);
    case 0x3077a: return scene(5, 0x30788);
    case 0x30790: return scene(6, 0x3079e);
    case 0x307a6: return scene(7, 0x307b4);
    case 0x30746:
        CPU.a[7] += 4;
        CPU.a[3] = sx16(CPU.d[0]);
        move_word(0, CPU.a[3]);
        return resume(34, CPU.z ? 0x3074e : 0x30760);
    case 0x3075c: case 0x30772: case 0x30788: case 0x3079e: case 0x307b4:
        CPU.a[7] += 4;
        CPU.a[3] = sx16(CPU.d[0]);
        return resume(20, pc + 4);
    case 0x30760: case 0x30776: case 0x3078c: case 0x307a2:
        move_word(0, CPU.a[3]);
        return resume(14, pc + (CPU.z ? 4 : 22));
    case 0x307b8: case 0x307c0: case 0x307c8: case 0x307d0: {
        static const uint32_t plane[] = {0x4448, 0x4466, 0x4484, 0x44a2};
        unsigned i = (pc - 0x307b8) / 8;
        slot_word(CPU.d[4 + i]);
        return call(36, plane[i], pc + 8);
    }
    case 0x307d8:
        slot_long(CPU.d[3]);
        return call(40, 0x4792, 0x307e0);
    case 0x307e0:
        slot_word(CPU.a[2]);
        return call(36, 0x43c2, 0x307e8);
    case 0x307e8:
        move_word(0, CPU.a[3]);
        CPU.a[7] = CPU.a[6] - 28;
        restore_regs(3, 7, 2, 3);
        return leave_frame(100);
    default: abort();
    }
}

native_fn tutorial_lookup(uint32_t pc) {
    if (pc >= 0x30674 && pc <= 0x307e8) return tutorial;
    if (pc >= 0x41662 && pc <= 0x417d6) return planes;
    if (pc >= 0x417e0 && pc <= 0x4189e) return delta;
    if (pc >= 0x418a4 && pc <= 0x418ce) return wait_input;
    if (pc >= 0x418d4 && pc <= 0x41a24) return commands;
    if (pc == 0x41a3a || pc == 0x41a4a || pc == 0x41a56 || pc == 0x41a64 ||
        pc == 0x41ad4 || pc == 0x41adc || pc == 0x41b0a) return commands;
    if (pc >= 0x41a2e && pc <= 0x41b38) return animate;
    return NULL;
}
