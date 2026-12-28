/* Allocate a carrier or place a unit back onto the map. */
#include "unit_internal.h"

/* $04875A. Find an idle unit of the requested house and type. When
 * allowed, request a new type 0 unit if none is free. Record both
 * the move target and the object link before returning A0. */
static uint32_t request_carrier(void) {
    uint32_t frame = CPU.a[6];
    switch (m68k_cur_block) {
    case 0x4875a:
        save(frame);
        CPU.a[6] = CPU.a[7];
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        word(3, m68k_read16(CPU.a[6] + 8));
        CPU.a[3] = 0;
        slot_word(CPU.d[3]);
        push_word(m68k_read16(CPU.a[6] + 10));
        result(0);
        push_long(0);
        return call(152, 0x4321c, 0x4877a);
    case 0x4877a:
        CPU.a[7] += 6;
        return resume(26, 0x4879a);
    case 0x4877e:
        cmp8(m68k_read8(CPU.a[2] + LINKED_UNIT), 0xff);
        return resume(30, CPU.z ? 0x48786 : 0x48790);
    case 0x48786:
        flags_logic16(m68k_read16(CPU.a[2] + MOVE_TARGET));
        return resume(22, CPU.z ? 0x4878c : 0x48790);
    case 0x4878c:
        CPU.a[3] = CPU.a[2];
        return resume(14, 0x487a0);
    case 0x48790:
        result(0);
        slot_long(0);
        return call(48, 0x43246, 0x4879a);
    case 0x4879a:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0x487a0 : 0x4877e);
    case 0x487a0:
        flags_logic16(m68k_read16(frame + 14));
        return resume(22, CPU.z ? 0x487e0 : 0x487a6);
    case 0x487a6:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x487aa : 0x487e0);
    case 0x487aa:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0x487ae : 0x487e0);
    case 0x487ae:
        m68k_write16(0xffc148, add16(m68k_read16(0xffc148), 1));
        slot_word(96);
        result(0);
        push_long(0);
        push_word(m68k_read16(frame + 10));
        push_word(CPU.d[3]);
        push_word(0xffff);
        return call(120, 0x468b2, 0x487ca);
    case 0x487ca:
        CPU.a[7] += 10;
        CPU.a[3] = CPU.a[0];
        m68k_write16(0xffc148, sub16(m68k_read16(0xffc148), 1));
        result(CPU.a[3]);
        return resume(54, CPU.z ? 0x487e0 : 0x487da);
    case 0x487da: {
        uint32_t addr = CPU.a[3] + OBJECT_FLAGS;
        uint8_t flags = m68k_read8(addr);
        CPU.z = !(flags & 2);
        m68k_write8(addr, flags | 2);
        return resume(20, 0x487e0);
    }
    case 0x487e0:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x487f6 : 0x487e4);
    case 0x487e4:
        m68k_write16(CPU.a[3] + MOVE_TARGET, m68k_read16(frame + 12));
        slot_word(m68k_read16(frame + 12));
        push_long(CPU.a[3]);
        return call(78, 0x23d70, 0x487f6);
    case 0x487f6:
        CPU.a[0] = CPU.a[3];
        CPU.a[7] = frame - 12;
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        CPU.a[6] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

/* $048534. Centre the unit on its new tile before checking occupancy.
 * A blocked tile leaves it off-map. Success selects a new action,
 * updates visibility and releases any outstanding transport count. */
static uint32_t place_unit(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2];
    switch (pc) {
    case 0x48534:
        save(CPU.a[3]);
        save(unit);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 16);
        CPU.d[3] = m68k_read32(CPU.a[7] + 20);
        result(CPU.a[2]);
        return resume(82, CPU.z ? 0x48544 : 0x48548);
    case 0x48544:
        return resume(10, 0x48694);
    case 0x48548: {
        CPU.a[3] = type_record(unit);
        uint32_t flags = unit + OBJECT_FLAGS + 1;
        m68k_write8(flags, m68k_read8(flags) & ~4);
        CPU.d[0] = add32(CPU.d[3] & 0xff00ff00, 0x00800080);
        m68k_write32(unit + POSITION, CPU.d[0]);
        m68k_write16(unit + 0x78, 0);
        m68k_write16(unit + 0x7a, 0);
        flags_logic16(m68k_read16(unit + ORIGIN));
        return resume(212, CPU.z ? 0x48584 : 0x4858e);
    }
    case 0x48584:
        push_long(unit);
        return call(42, 0x48dae, 0x4858c);
    case 0x4858c:
        CPU.a[7] += 4;
        return resume(16, 0x4858e);
    case 0x4858e:
        m68k_write16(unit + OBJECT_LINK, 0);
        push_long(unit);
        return call(54, 0x46f68, 0x4859a);
    case 0x4859a:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x485a2 : 0x4868e);
    case 0x485a2:
        CPU.d[0] = 0;
        m68k_write32(unit + DESTINATION, 0);
        m68k_write16(unit + MOVE_TARGET, 0);
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        return resume(66, CPU.z ? 0x485b8 : 0x485b4);
    case 0x485b4:
        m68k_write16(unit + ATTACK_TARGET, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(12, 0x485b8);
    case 0x485b8:
        CPU.d[0] = (CPU.d[3] >> 24) * 64;
        CPU.d[3] = (CPU.d[3] >> 8) & 255;
        CPU.d[0] = lsl32(sx16(CPU.d[0] + CPU.d[3]), 2);
        CPU.a[1] = m68k_read32(TILE_MAP);
        CPU.z = !(m68k_read8(CPU.a[1] + CPU.d[0] + 2) & 8);
        return resume(164, CPU.z ? 0x48616 : 0x485e2);
    case 0x485e2: case 0x48616:
        word(0, sx8(m68k_read8(unit + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        if (pc == 0x485e2) return resume(42, CPU.z ? 0x485f0 : 0x485f8);
        return resume(42, CPU.z ? 0x48624 : 0x48634);
    case 0x485f0:
        m68k_write8(unit + VISIBILITY, 0xff);
        flags_logic8(0xff);
        return resume(26, 0x48606);
    case 0x485f8:
        word(2, sx8(m68k_read8(unit + HOUSE)));
        CPU.d[0] = lsl16(1, CPU.d[2] & 63);
        m68k_write8(unit + VISIBILITY, CPU.d[0]);
        flags_logic8(CPU.d[0]);
        return resume(50, 0x48606);
    case 0x48606:
        push_word(m68k_read16(PLAYER_HOUSE));
        push_long(unit);
        return call(64, 0x23260, 0x48614);
    case 0x48614:
        CPU.a[7] += 6;
        return resume(16, 0x48616);
    case 0x48624:
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0x48634 : 0x4862c);
    case 0x4862c:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 6);
        return resume(30, CPU.z ? 0x48634 : 0x4863a);
    case 0x48634: case 0x4863a:
        push_word(m68k_read16(CPU.a[3] + (pc == 0x48634 ? 0x4a : 0x28)));
        return resume(pc == 0x48634 ? 28 : 18, 0x4863e);
    case 0x4863e:
        push_long(unit);
        return call(42, 0x436a0, 0x48646);
    case 0x48646:
        CPU.a[7] += 6;
        m68k_write8(unit + 0x73, 0);
        push_long(unit);
        push_word(1);
        return call(88, 0x19b48, 0x4865a);
    case 0x4865a:
        CPU.a[7] += 6;
        test_word_bit(unit + OBJECT_FLAGS2, 0x200);
        return resume(54, CPU.z ? 0x4867e : 0x48668);
    case 0x48668: {
        CPU.d[0] = 1;
        m68k_write8(unit + OBJECT_FLAGS2, m68k_read8(unit + OBJECT_FLAGS2) & ~2);
        uint16_t left = sub16(m68k_read16(0xffc348), 1);
        m68k_write16(0xffc348, left);
        return resume(56, CPU.n ? 0x48676 : 0x4867e);
    }
    case 0x48676:
        m68k_write16(0xffc348, 0);
        flags_logic16(0);
        return resume(20, 0x4867e);
    case 0x4867e:
        push_word(m68k_read16(unit + 0x10));
        return call(46, 0x43d6, 0x48688);
    case 0x48688:
        CPU.a[7] += 2;
        result(1);
        return resume(34, 0x48696);
    case 0x4868e: {
        uint32_t addr = unit + OBJECT_FLAGS + 1;
        uint8_t flags = m68k_read8(addr);
        CPU.z = !(flags & 4);
        m68k_write8(addr, flags | 4);
        return resume(20, 0x48694);
    }
    case 0x48694:
        result(0);
        return resume(8, 0x48696);
    case 0x48696:
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(52);
    default: abort();
    }
}

native_fn placement_lookup(uint32_t pc) {
    if (pc >= 0x48534 && pc <= 0x48696) return place_unit;
    if (pc >= 0x4875a && pc <= 0x487f6) return request_carrier;
    return NULL;
}
