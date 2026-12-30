/* The building menu leaves its starport in A2. A purchase commits
 * the quantity, stock and credits before resuming the mission. */
#include "unit_internal.h"
#include "buildmenu.h"

enum { EVENT = 0xffbf2b, TIMER = 0xffc574, PENDING = 0xffc260,
       PLAYER = 0xffc278, BALANCE = 0xffc058, TOTAL = 0xffbff4,
       OFFERS = 0xffc2d8, COUNT = 2, LEFT = 3, PRICE = 4 };

static uint32_t panel(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x28a14:
        save_regs(3, 5, 2, 3);
        CPU.a[7] -= 4;
        return call(96, 0x433c, 0x28a20);
    case 0x28a20: case 0x28cf4:
        CPU.d[3] = CPU.d[0];
        flags_logic32(CPU.d[3]);
        return call(32, 0x4330, pc + 8);
    case 0x28a28: case 0x28cfc: return call(28, 0x4342, pc + 6);
    case 0x28a2e:
        CPU.d[0] = 0;
        slot_long(0);
        return call(48, 0x4792, 0x28a38);
    case 0x28a38:
        CPU.d[5] = CPU.d[0];
        flags_logic32(CPU.d[5]);
        return call(32, 0x20060, 0x28a40);
    case 0x28a40:
        slot_word(30);
        push_word(20);
        return call(54, 0xc7e82, 0x28a4e);
    case 0x28a4e:
        CPU.a[7] += 2;
        slot_word(1);
        return call(56, 0x43a2, 0x28a5a);
    case 0x28a5a:
        slot_word(6);
        return call(40, 0xc7d0e, 0x28a64);
    case 0x28a64:
        CPU.a[3] = CPU.a[0];
        slot_long(CPU.a[3]);
        return call(44, 0x8dd4, 0x28a6e);
    case 0x28a6e: case 0x28cd4: return call(28, 0x8896, pc + 6);
    case 0x28a74:
        slot_word(1);
        return call(40, 0x7e8e, 0x28a7e);
    case 0x28a7e: return call(28, 0x4352, 0x28a84);
    case 0x28a84:
        slot_long(CPU.a[3]);
        return call(40, 0x43ce, 0x28a8c);
    case 0x28a8c:
        menus_open(MENU_PORT);
        slot_word(240);
        return call(40, 0x439a, 0x28a96);
    case 0x28a96: case 0x28c86:
        CPU.d[0] = pc == 0x28a96 ? 44 : 25;
        slot_long(CPU.d[0]);
        return call(48, 0x2ddae, pc + 10);
    case 0x28aa0: case 0x28cee: case 0x28d64: return call(28, 0x433c, pc + 6);
    case 0x28aa6: case 0x28d6a:
        CPU.d[3] -= CPU.d[0];
        m68k_write16(TIMER, add16(m68k_read16(TIMER), CPU.d[3]));
        if (pc == 0x28aa6) return resume(24, 0x28aae);
        CPU.a[7] += 4;
        restore_regs(3, 5, 2, 3);
        return return_to_caller(108);
    case 0x28aae: return call(28, 0x4d46, 0x28ab4);
    case 0x28ab4: {
        uint32_t next = buildmenu_input(MENU_PORT);
        if (next) return next;
        word(0, m68k_read8(EVENT));
        cmp16(CPU.d[0], 'A');
        return resume(42, CPU.z ? 0x28ad6 : 0x28ac2);
    }
    case 0x28ac2: case 0x28aca:
        cmp16(CPU.d[0], pc == 0x28ac2 ? 'B' : 'C');
        return resume(22, CPU.z ? 0x28c90 : pc + 8);
    case 0x28ad2: return resume(10, 0x28c76);
    case 0x28ad6: return call(28, 0x88ba, 0x28adc);
    case 0x28c76: return call(28, 0x916c, 0x28c7c);
    case 0x28c7c:
        cmp8(m68k_read8(EVENT), 255);
        return resume(34, CPU.z ? 0x28c86 : 0x28c90);
    case 0x28c90: case 0x28c58:
        m68k_write8(EVENT, 0);
        flags_logic8(0);
        return resume(20, pc + 8);
    case 0x28c98:
        flags_logic16(m68k_read16(TIMER));
        return resume(26, CPU.n ? 0x28ca0 : 0x28cbc);
    case 0x28ca0:
        slot_word(4);
        push_word(0);
        return call(54, 0x437e, 0x28cae);
    case 0x28cae:
        CPU.a[7] += 2;
        CPU.d[0] = add32(sx16(CPU.d[0]), 8);
        slot_word(CPU.d[0]);
        return call(72, 0xa806, 0x28cbc);
    case 0x28cbc:
        slot_word(0);
        push_word(m68k_read16(PLAYER_HOUSE));
        return call(62, 0x11f34, 0x28ccc);
    case 0x28ccc:
        CPU.a[7] += 2;
        return call(44, 0x88d6, 0x28cd4);
    case 0x28cda:
        flags_logic8(m68k_read8(EVENT));
        return resume(26, CPU.z ? 0x28aae : 0x28ce4);
    case 0x28ce4:
        menus_close();
        slot_word(38);
        return call(40, 0xa7d8, 0x28cee);
    case 0x28d02:
        CPU.d[0] = 0;
        slot_word(0);
        push_word(0);
        return call(54, 0xc7e82, 0x28d0e);
    case 0x28d0e:
        CPU.a[7] += 2;
        m68k_write8(0xffbf7f, 1);
        slot_long(CPU.d[5]);
        return call(76, 0x4792, 0x28d20);
    case 0x28d20: return call(28, 0xa41e, 0x28d26);
    case 0x28d26:
        flags_logic32(m68k_read32(PENDING));
        return resume(30, CPU.z ? 0x28d3a : 0x28d2e);
    case 0x28d2e:
        slot_long(m68k_read32(PENDING));
        return call(56, 0x1220c, 0x28d3a);
    case 0x28d3a:
        result(0);
        m68k_write8(0xffbf7f, 0);
        m68k_write8(EVENT, 0);
        return call(64, 0x27b4c, 0x28d4c);
    case 0x28d4c:
        slot_word(4);
        return call(40, 0xc7d0e, 0x28d56);
    case 0x28d56:
        slot_long(CPU.a[0]);
        return call(40, 0x4320, 0x28d5e);
    case 0x28d5e: return call(28, 0x4764, 0x28d64);
    default: abort();
    }
}

static uint32_t choice(void) {
    uint32_t pc = m68k_cur_block, port = CPU.a[2], offer = CPU.a[3];
    switch (pc) {
    case 0x28adc:
        word(3, CPU.d[0]);
        CPU.d[0] = sub32(sx16(CPU.d[3]), 28);
        return resume(46, CPU.n ? 0x28b7a : 0x28aec);
    case 0x28aec:
        cmp32(CPU.d[0], 4);
        return resume(32, cond_gt() ? 0x28b7a : 0x28af6);
    case 0x28af6:
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        move_word(0, m68k_read16(0x28b00 + CPU.d[0]));
        return resume(40, 0x28b00 + sx16(CPU.d[0]));
    case 0x28b0a:
        word(0, (uint32_t)sx8(m68k_read8(port + OBJECT_TYPE)) << 2);
        CPU.a[0] = m68k_read32(0x6b94c + sx16(CPU.d[0]));
        CPU.a[1] = CPU.d[2] = add32(port, HIT_POINTS);
        word(0, m68k_read16(CPU.a[1]));
        cmp16(CPU.d[0], m68k_read16(CPU.a[0] + MAX_HIT_POINTS));
        return resume(130, cond_ge() ? 0x28c98 : 0x28b30);
    case 0x28b30:
        m68k_write8(port + OBJECT_FLAGS, m68k_read8(port + OBJECT_FLAGS) | 32);
        word(2, lsl16(sx8(m68k_read8(port + OBJECT_TYPE)), 2));
        CPU.a[1] = m68k_read32(0x6b94c + sx16(CPU.d[2]));
        slot_word(m68k_read16(CPU.a[1] + FOOTPRINT));
        push_long(port);
        return call(146, 0x9b26, 0x28b54);
    case 0x28b54:
        CPU.a[7] += 4;
        return resume(26, 0x28c98);
    case 0x28b5a:
        m68k_write8(port + OBJECT_FLAGS, m68k_read8(port + OBJECT_FLAGS) & ~32);
        slot_long(port);
        return call(62, 0x9a36, 0x28b68);
    case 0x28b68: return resume(10, 0x28c98);
    case 0x28b6c: case 0x28b8e: case 0x28c4e:
        slot_word(47);
        return call(40, 0xa7d8, pc + 10);
    case 0x28b76: case 0x28b98: return resume(10, 0x28c90);
    case 0x28b7a:
        CPU.d[2] = m68k_read16(port + OBJECT_FLAGS2);
        flags_logic16(CPU.d[2]);
        CPU.z = !(CPU.d[2] & 0x100);
        return resume(38, CPU.z ? 0x28b86 : 0x28b8e);
    case 0x28b86:
        flags_logic32(m68k_read32(PENDING));
        return resume(30, CPU.z ? 0x28b9c : 0x28b8e);
    case 0x28b9c:
        CPU.a[3] = OFFERS;
        CPU.d[4] = 0;
        flags_logic32(0);
        return resume(28, 0x28ba4);
    case 0x28ba4:
        cmp16(CPU.d[3], m68k_read16(offer));
        return resume(18, CPU.z ? 0x28baa : 0x28c64);
    case 0x28baa:
        CPU.a[1] = m68k_read32(PLAYER);
        CPU.d[0] = sx16(m68k_read16(offer + PRICE));
        cmp32(CPU.d[0], m68k_read32(CPU.a[1] + HOUSE_CREDITS));
        return resume(64, cond_hi() ? 0x28c4e : 0x28bbe);
    case 0x28bbe:
        flags_logic8(m68k_read8(offer + LEFT));
        return resume(22, cond_le() ? 0x28c4e : 0x28bc6);
    case 0x28bc6:
        cmp16(CPU.d[3], 1);
        return resume(22, CPU.z ? 0x28bcc : 0x28bd6);
    case 0x28bcc:
        flags_logic16(m68k_read16(0xffc728));
        return resume(26, CPU.z ? 0x28bd4 : 0x28bd6);
    case 0x28bd4: return resume(10, 0x28c4e);
    case 0x28bd6:
        m68k_write8(offer + COUNT, m68k_read8(offer + COUNT) + 1);
        m68k_write8(offer + LEFT, sub8(m68k_read8(offer + LEFT), 1));
        CPU.d[0] = sx16(m68k_read16(offer + PRICE));
        cmp32(CPU.d[0], m68k_read32(BALANCE));
        return resume(80, cond_ls() ? 0x28bf8 : 0x28bec);
    case 0x28bec:
        result(sx16(m68k_read16(offer + PRICE)));
        m68k_write32(BALANCE, CPU.d[0]);
        return resume(36, 0x28bf8);
    case 0x28bf8:
        CPU.d[0] = sx16(m68k_read16(offer + PRICE));
        m68k_write32(BALANCE, sub32(m68k_read32(BALANCE), CPU.d[0]));
        slot_word(3);
        push_word(m68k_read16(PLAYER_HOUSE));
        return call(102, 0x11f34, 0x28c14);
    case 0x28c14: {
        CPU.a[7] += 2;
        CPU.a[1] = m68k_read32(PLAYER);
        uint32_t wallet = CPU.a[1] + HOUSE_CREDITS;
        CPU.d[0] = sx16(m68k_read16(offer + PRICE));
        m68k_write32(wallet, m68k_read32(wallet) - CPU.d[0]);
        word(0, m68k_read16(offer + PRICE));
        m68k_write16(TOTAL, add16(m68k_read16(TOTAL), CPU.d[0]));
        flags_logic8(m68k_read8(offer + LEFT));
        return resume(122, CPU.z ? 0x28c36 : 0x28c3e);
    }
    case 0x28c36:
        slot_word(CPU.d[3]);
        return call(36, 0x9054, 0x28c3e);
    case 0x28c3e:
        slot_word(1);
        push_long(port);
        return call(54, 0xfa84, 0x28c4a);
    case 0x28c4a:
        CPU.a[7] += 4;
        return resume(26, 0x28c60);
    case 0x28c60:
        word(4, add16(CPU.d[4], 9));
        return resume(12, 0x28c64);
    case 0x28c64:
        CPU.a[3] += 12;
        word(4, add16(CPU.d[4], 1));
        cmp16(CPU.d[4], 9);
        return resume(46, cond_ge() ? 0x28c98 : 0x28c70);
    case 0x28c70: return resume(10, 0x28ba4);
    default: abort();
    }
}

native_fn starport_order_lookup(uint32_t pc) {
    if (pc < 0x28a14 || pc > 0x28d6a) return NULL;
    if (pc >= 0x28adc && pc <= 0x28c70 && pc != 0x28c58) return choice;
    return panel;
}
