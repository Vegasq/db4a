/* $0476AE starts one tile of movement. The unit pointer is in A2,
 * its type in A3, the proposed packed position in D6. */
#include "unit_internal.h"

static uint32_t begin_step(void) {
    uint32_t pc = m68k_cur_block;
    uint32_t unit = CPU.a[2], info = CPU.a[3];
    switch (pc) {
    case 0x476ae:
        save(CPU.a[3]);
        save(CPU.a[2]);
        for (int i = 6; i >= 3; --i) save(CPU.d[i]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 28);
        result(CPU.a[2]);
        return resume(90, CPU.z ? 0x476ba : 0x476c0);
    case 0x476ba: case 0x4775c:
        result(0);
        return resume(18, 0x4787c);
    case 0x476c0:
        CPU.a[3] = type_record(unit);
        word(3, add16(m68k_read8(unit + BODY_DIRECTION), 16) & 0xe0);
        push_word(0);
        push_word(1);
        push_word(CPU.d[3]);
        push_long(unit);
        return call(188, 0x47e1c, 0x476f2);
    case 0x476f2:
        CPU.a[7] += 10;
        push_word(1);
        push_word(0);
        push_word(CPU.d[3]);
        push_long(unit);
        return call(96, 0x47e1c, 0x47708);
    case 0x47708:
        CPU.a[7] += 10;
        push_word(CPU.d[3]);
        push_long(m68k_read32(unit + POSITION));
        return call(80, 0x19ad8, 0x47718);
    case 0x47718:
        CPU.a[7] += 6;
        CPU.d[6] = CPU.d[0];
        CPU.d[5] = position_tile(CPU.d[6]);
        m68k_write16(unit + 0x58, 0x7fff);
        word(0, asr16(CPU.d[3], 5));
        push_word(CPU.d[0]);
        push_word(CPU.d[5]);
        push_long(unit);
        return call(216, 0x5624, 0x4774c);
    case 0x4774c:
        CPU.a[7] += 8;
        word(4, CPU.d[0]);
        cmp16(CPU.d[4], 255);
        return resume(42, cond_gt() ? 0x4775c : 0x47756);
    case 0x47756:
        cmp16(CPU.d[4], 0xffff);
        return resume(22, CPU.z ? 0x4775c : 0x47762);
    case 0x47762:
        push_word(CPU.d[5]);
        return call(38, 0x57e6, 0x4776a);
    case 0x4776a:
        CPU.a[7] += 2;
        word(5, CPU.d[0]);
        cmp16(CPU.d[5], 12);
        return resume(42, CPU.z ? 0x47774 : 0x47776);
    case 0x47774:
        CPU.d[5] = 10;
        flags_logic32(10);
        return resume(8, 0x47776);
    case 0x47776:
        CPU.d[2] = sx16(m68k_read16(info + MOVEMENT_CLASS));
        CPU.d[0] = add32(sx16(CPU.d[5] * 28), CPU.d[2]);
        CPU.a[1] = TERRAIN_INFO;
        word(4, m68k_read8(CPU.a[1] + CPU.d[0]));
        cmp8(m68k_read8(unit + OBJECT_TYPE), 6);
        return resume(136, CPU.z ? 0x4779e : 0x477a8);
    case 0x4779e:
        cmp16(CPU.d[5], 11);
        return resume(22, CPU.z ? 0x477a4 : 0x477a8);
    case 0x477a4:
        move_word(4, 255);
        return resume(8, 0x477a8);
    case 0x477a8:
        m68k_write8(unit + 5, m68k_read8(unit + 5) & 127);
        CPU.a[1] = TERRAIN_INFO + 6;
        word(0, CPU.d[5] << 2);
        word(5, sub16(CPU.d[0] << 3, CPU.d[0]));
        flags_logic16(m68k_read16(CPU.a[1] + sx16(CPU.d[5])));
        return resume(102, CPU.z ? 0x477c8 : 0x477c2);
    case 0x477c2: {
        uint8_t flags = m68k_read8(unit + 5);
        CPU.z = !(flags & 128);
        m68k_write8(unit + 5, flags | 128);
        return resume(20, 0x477c8);
    }

    /* Damage below half hit points reduces speed by a quarter,
     * except for movement class 4. */
    case 0x477c8:
        word(0, asr16(m68k_read16(info + MAX_HIT_POINTS), 1));
        cmp16(CPU.d[0], m68k_read16(unit + HIT_POINTS));
        return resume(48, cond_le() ? 0x477e2 : 0x477d4);
    case 0x477d4:
        cmp16(m68k_read16(info + MOVEMENT_CLASS), 4);
        return resume(30, CPU.z ? 0x477e2 : 0x477dc);
    case 0x477dc:
        word(0, asr16(CPU.d[4], 2));
        word(4, sub16(CPU.d[4], CPU.d[0]));
        return resume(22, 0x477e2);
    case 0x477e2:
        push_word(CPU.d[4]);
        push_long(unit);
        return call(52, 0x47f44, 0x477ec);
    case 0x477ec:
        CPU.a[7] += 6;
        cmp16(m68k_read16(info + MOVEMENT_CLASS), 5);
        return resume(46, CPU.z ? 0x47812 : 0x477f6);
    case 0x477f6:
        m68k_write32(MAP_POSITION_OVERRIDE, CPU.d[6]);
        push_long(unit);
        push_word(1);
        return call(76, 0x19b48, 0x47808);
    case 0x47808:
        CPU.a[7] += 6;
        result(0);
        m68k_write32(MAP_POSITION_OVERRIDE, 0);
        return resume(44, 0x47812);
    case 0x47812:
        m68k_write32(unit + DESTINATION, CPU.d[6]);
        push_word(10);
        push_long(unit);
        return call(72, 0x47a5a, 0x47822);
    case 0x47822:
        CPU.a[7] += 6;
        word(3, CPU.d[3] & 0xf0);
        move_word(0, CPU.d[3]);
        return resume(42, CPU.z ? 0x47840 : 0x4782c);
    case 0x4782c: case 0x47832: case 0x47838:
        cmp16(CPU.d[0], pc == 0x4782c ? 64 : pc == 0x47832 ? 128 : 192);
        return resume(22, CPU.z ? 0x47840 : pc + 6);
    case 0x4783e:
        return resume(10, 0x47844);
    case 0x47840: case 0x47844:
        CPU.d[3] = pc == 0x47840 ? 32 : 40;
        flags_logic32(CPU.d[3]);
        return resume(pc == 0x47840 ? 18 : 8, 0x47846);
    case 0x47846: case 0x4785a:
        if (pc == 0x4785a) {
            CPU.a[7] += 8;
            m68k_write16(unit + STEP_Y, CPU.d[0]);
        }
        push_word(CPU.d[3]);
        word(0, m68k_read8(unit + BODY_DIRECTION));
        push_word(CPU.d[0]);
        push_long(m68k_read32(unit + POSITION));
        return pc == 0x47846 ? call(90, 0x11720, 0x4785a) : call(118, 0x1175e, 0x47874);
    case 0x47874:
        CPU.a[7] += 8;
        m68k_write16(unit + STEP_X, CPU.d[0]);
        result(1);
        return resume(36, 0x4787c);
    case 0x4787c:
        for (int i = 3; i <= 6; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

native_fn step_lookup(uint32_t pc) {
    if (pc >= 0x476ae && pc <= 0x4787c) return begin_step;
    return NULL;
}
