/* EMC callbacks for cargo, harvesting and idle movement. Every draw
 * goes through the same ROM entry as the delay and firing scripts. */
#include "unit_internal.h"

/* UNIT[32]. The byte at +5E is a signed quantity. Use the linked
 * unit's quantity when the current unit is carrying one. */
static uint32_t cargo_amount(void) {
    switch (m68k_cur_block) {
    case 0x457c2:
        CPU.a[1] = m68k_read32(CURRENT_UNIT);
        cmp8(m68k_read8(CPU.a[1] + LINKED_UNIT), 0xff);
        return resume(50, CPU.z ? 0x457e6 : 0x457d0);
    case 0x457d0:
        word(0, sx8(m68k_read8(CPU.a[1] + LINKED_UNIT)));
        push_word(CPU.d[0]);
        return call(54, 0x43656, 0x457de);
    case 0x457de: case 0x457e6: {
        bool linked = m68k_cur_block == 0x457de;
        if (linked) CPU.a[7] += 2;
        byte(0, m68k_read8(CPU.a[linked ? 0 : 1] + AMOUNT));
        flags_logic8(CPU.d[0]);
        return resume(linked ? 38 : 12, 0x457ea);
    }
    case 0x457ea:
        move_word(0, sx8(CPU.d[0]));
        return return_to_caller(20);
    default: abort();
    }
}

/* UNIT[42]. Terrain classes 8 and 9 supply spice. While bit 10 is
 * set, the script waits for a one-in-four draw before clearing it.
 * Otherwise the first draw adds at most one unit to the load and
 * a separate draw can remove a layer from the map. */
static uint32_t harvest(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x45a9c:
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CURRENT_UNIT);
        cmp8(m68k_read8(CPU.a[2] + OBJECT_TYPE), HARVESTER);
        return resume(86, CPU.z ? 0x45ab0 : 0x45b62);
    case 0x45ab0:
        cmp8(m68k_read8(CPU.a[2] + AMOUNT), 100);
        return resume(30, cond_ge() ? 0x45b62 : 0x45aba);
    case 0x45aba:
        CPU.d[4] = position_tile(m68k_read32(CPU.a[2] + POSITION));
        push_word(CPU.d[4]);
        return call(162, 0x57e6, 0x45ae0);
    case 0x45ae0:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        cmp16(CPU.d[3], 8);
        return resume(42, CPU.z ? 0x45af0 : 0x45aea);
    case 0x45aea:
        cmp16(CPU.d[3], 9);
        return resume(22, CPU.z ? 0x45af0 : 0x45b62);
    case 0x45af0:
        test_word_bit(CPU.a[2] + OBJECT_FLAGS2, 0x400);
        return resume(38, CPU.z ? 0x45b14 : 0x45afc);
    case 0x45afc: case 0x45b14: case 0x45b44:
        return call(28, 0x4396, pc + 6);
    case 0x45b02: case 0x45b4a:
        byte(0, CPU.d[0] & (pc == 0x45b02 ? 3 : 31));
        flags_logic8(CPU.d[0]);
        return resume(22, pc + (CPU.z ? 10 : 6));
    case 0x45b08: case 0x45b50:
        result(1);
        return resume(18, 0x45b64);
    case 0x45b0c: {
        uint32_t addr = CPU.a[2] + OBJECT_FLAGS2;
        uint8_t flags = m68k_read8(addr);
        CPU.z = !(flags & 4);
        m68k_write8(addr, flags & ~4);
        return resume(32, 0x45b62);
    }
    case 0x45b1a: {
        byte(0, CPU.d[0] & 1);
        uint32_t amount = CPU.a[2] + AMOUNT;
        m68k_write8(amount, add8(m68k_read8(amount), CPU.d[0]));
        uint32_t flags = CPU.a[2] + OBJECT_FLAGS;
        m68k_write8(flags, m68k_read8(flags) | 1);
        push_long(CPU.a[2]);
        push_word(2);
        return call(100, 0x19b48, 0x45b34);
    }
    case 0x45b34:
        CPU.a[7] += 6;
        cmp8(m68k_read8(CPU.a[2] + AMOUNT), 100);
        return resume(46, cond_le() ? 0x45b44 : 0x45b3e);
    case 0x45b3e:
        m68k_write8(CPU.a[2] + AMOUNT, 100);
        flags_logic8(100);
        return resume(16, 0x45b44);
    case 0x45b54:
        push_word(0xffff);
        push_word(CPU.d[4]);
        return call(52, 0x1a518, 0x45b60);
    case 0x45b60:
        CPU.a[7] += 4;
        return resume(16, 0x45b62);
    case 0x45b62:
        result(0);
        return resume(8, 0x45b64);
    case 0x45b64:
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        return return_to_caller(52);
    default: abort();
    }
}

/* UNIT[49]. Roll 0..10 once for all movement classes. Class 0 can
 * change the six-bit field at +73 on rolls 9 and 10. Classes 0, 1
 * and 3 can turn the body or turret on rolls 0..2. */
static uint32_t idle_turn(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x45cd8:
        push_long(CPU.d[3]);
        push_word(10);
        push_word(0);
        return call(70, 0x437e, 0x45ce8);
    case 0x45ce8:
        CPU.a[7] += 4;
        word(3, CPU.d[0]);
        CPU.a[0] = m68k_read32(UNIT_TYPE_INFO);
        move_word(0, m68k_read16(CPU.a[0] + MOVEMENT_CLASS));
        return resume(62, CPU.z ? 0x45d06 : 0x45cf8);
    case 0x45cf8: case 0x45cfe:
        cmp16(CPU.d[0], pc == 0x45cf8 ? 1 : 3);
        return resume(22, CPU.z ? 0x45d32 : pc + 6);
    case 0x45d04:
        return resume(10, 0x45d68);
    case 0x45d06:
        cmp16(CPU.d[3], 8);
        return resume(22, cond_le() ? 0x45d32 : 0x45d0c);
    case 0x45d0c: case 0x45d38:
        return call(28, 0x4396, pc + 6);
    case 0x45d12:
        byte(0, CPU.d[0] & 63);
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        m68k_write8(CPU.a[0] + 0x73, CPU.d[0]);
        push_long(m68k_read32(CURRENT_UNIT));
        push_word(2);
        return call(116, 0x19b48, 0x45d30);
    case 0x45d30:
        CPU.a[7] += 6;
        return resume(16, 0x45d32);
    case 0x45d32:
        cmp16(CPU.d[3], 2);
        return resume(22, cond_gt() ? 0x45d68 : 0x45d38);
    case 0x45d3e:
        CPU.z = !(CPU.d[0] & 1);
        return resume(18, CPU.z ? 0x45d48 : 0x45d44);
    case 0x45d44: case 0x45d48:
        result(pc == 0x45d48);
        return resume(pc == 0x45d48 ? 8 : 18, 0x45d4a);
    case 0x45d4a:
        push_word(CPU.d[0]);
        push_word(0);
        return call(52, 0x4396, 0x45d56);
    case 0x45d56:
        push_word(CPU.d[0]);
        push_long(m68k_read32(CURRENT_UNIT));
        return call(68, 0x47e1c, 0x45d64);
    case 0x45d64:
        CPU.a[7] += 10;
        return resume(16, 0x45d68);
    case 0x45d68:
        result(0);
        CPU.d[3] = restore();
        flags_logic32(CPU.d[3]);
        return return_to_caller(36);
    default: abort();
    }
}

native_fn activity_lookup(uint32_t pc) {
    if (pc >= 0x457c2 && pc <= 0x457ea) return cargo_amount;
    if (pc >= 0x45a9c && pc <= 0x45b64) return harvest;
    if (pc >= 0x45cd8 && pc <= 0x45d68) return idle_turn;
    return NULL;
}
