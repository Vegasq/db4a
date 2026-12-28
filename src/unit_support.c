/* Support requests from the UNIT scripts. */
#include "unit_internal.h"

/* UNIT[30]. Try the carried unit's origin first. Fall back to the
 * first free, unlinked building of the requested type and house. */
static uint32_t reserve_building(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x456b8:
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 20);
        word(3, unit_argument(CPU.a[2]));
        slot_word(1);
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        push_word(m68k_read16(CPU.a[0] + OBJECT_ID));
        return call(176, 0x2e17c, 0x456e0);
    case 0x456e0:
        CPU.a[7] += 2;
        word(4, CPU.d[0]);
        slot_long(m68k_read32(CURRENT_UNIT));
        return call(76, 0x48eb4, 0x456f0);
    case 0x456f0: case 0x45700:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0x4574e : pc + 6);
    case 0x456f6:
        slot_word(m68k_read16(CPU.a[2] + ORIGIN));
        return call(44, 0x2e1d0, 0x45700);
    case 0x45706: case 0x4576c:
        flags_logic16(m68k_read16(CPU.a[2] + BUILDING_STATE));
        return resume(22, CPU.z ? pc + 6 : (pc == 0x45706 ? 0x4574e : 0x457a8));
    case 0x4570c: case 0x45772:
        slot_long(CPU.a[2]);
        return call(40, 0x23dd0, pc + 8);
    case 0x45714: case 0x4577a:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? pc + 4 : (pc == 0x45714 ? 0x4574e : 0x457a8));
    case 0x45718: case 0x4577e:
        slot_word(2);
        push_word(m68k_read16(CPU.a[2] + OBJECT_ID));
        return call(54, 0x2e17c, pc + 12);
    case 0x45724: case 0x4578a:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        slot_word(CPU.d[3]);
        push_word(CPU.d[4]);
        return call(66, 0x23ccc, pc + 14);
    case 0x45732:
        CPU.a[7] += 2;
        slot_long(m68k_read32(SCRIPT_OBJECT));
        return call(72, 0x23df2, 0x45740);
    case 0x45740: case 0x45798: {
        bool origin = pc == 0x45740;
        if (!origin) CPU.a[7] += 6;
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        m68k_write16(CPU.a[0] + MOVE_TARGET, CPU.d[origin ? 0 : 3]);
        move_word(0, CPU.d[3]);
        return resume(origin ? 46 : 62, origin ? 0x457ba : 0x457bc);
    }
    case 0x4574e:
        slot_word(CPU.d[3]);
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        word(0, sx8(m68k_read8(CPU.a[0] + HOUSE)));
        push_word(CPU.d[0]);
        result(0);
        push_long(0);
        return call(104, 0xb850, 0x45768);
    case 0x45768:
        CPU.a[7] += 6;
        return resume(26, 0x457b2);
    case 0x457a8:
        result(0);
        slot_long(0);
        return call(48, 0xb87a, 0x457b2);
    case 0x457b2:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0x457b8 : 0x4576c);
    case 0x457b8:
        result(0);
        return resume(8, 0x457ba);
    case 0x457ba:
        CPU.a[7] += 4;
        return resume(16, 0x457bc);
    case 0x457bc:
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        return return_to_caller(52);
    default: abort();
    }
}

/* UNIT[35]. Reuse an existing link. Otherwise request an idle
 * carrier without creating one, then pair the handles. */
static uint32_t seek_carrier(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x45912:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 24);
        CPU.a[3] = m68k_read32(CURRENT_UNIT);
        slot_long(m68k_read32(SCRIPT_OBJECT));
        return call(152, 0x23dd0, 0x4592e);
    case 0x4592e:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x45942 : 0x45932);
    case 0x45932:
        slot_long(m68k_read32(SCRIPT_OBJECT));
        return call(56, 0x23df2, 0x4593e);
    case 0x4593e:
        return resume(10, 0x459d0);
    case 0x45942:
        CPU.a[0] = m68k_read32(UNIT_TYPE_INFO);
        test_word_bit(CPU.a[0] + TYPE_FLAGS, 0x100);
        return resume(58, CPU.z ? 0x45954 : 0x45958);
    case 0x45954: case 0x4595e: case 0x459ce:
        result(0);
        return resume(pc == 0x459ce ? 8 : 18, 0x459d0);
    case 0x45958:
        flags_logic8(m68k_read8(CPU.a[3] + 0x5f));
        return resume(22, CPU.z ? 0x45962 : 0x4595e);
    case 0x45962: case 0x459aa:
        slot_word(1);
        push_word(m68k_read16(CPU.a[pc == 0x45962 ? 3 : 2] + OBJECT_ID));
        return call(54, 0x2e17c, pc + 12);
    case 0x4596e:
        CPU.a[7] += 2;
        word(4, CPU.d[0]);
        word(3, unit_argument(CPU.a[2]));
        slot_word(0);
        push_word(1);
        push_word(m68k_read16(CPU.a[3] + OBJECT_ID));
        return call(122, 0x2e17c, 0x4598e);
    case 0x4598e:
        CPU.a[7] += 4;
        push_word(CPU.d[0]);
        word(0, sx8(m68k_read8(CPU.a[3] + HOUSE)));
        push_word(CPU.d[0]);
        push_word(CPU.d[3]);
        return call(90, 0x4875a, 0x459a2);
    case 0x459a2:
        CPU.a[7] += 6;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? 0x459ce : 0x459aa);
    case 0x459b6:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        slot_word(CPU.d[3]);
        push_word(CPU.d[4]);
        return call(66, 0x23ccc, 0x459c4);
    case 0x459c4:
        CPU.a[7] += 6;
        m68k_write16(CPU.a[2] + MOVE_TARGET, CPU.d[4]);
        move_word(0, CPU.d[3]);
        return resume(42, 0x459d2);
    case 0x459d0:
        CPU.a[7] += 4;
        return resume(16, 0x459d2);
    case 0x459d2:
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

/* UNIT[54] wraps the candidate returned by $047650 as a unit handle. */
static uint32_t candidate_handle(void) {
    switch (m68k_cur_block) {
    case 0x45ec6:
        push_long(CPU.a[2]);
        push_long(m68k_read32(CURRENT_UNIT));
        return call(72, 0x47650, 0x45ed4);
    case 0x45ed4:
        CPU.a[7] += 4;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? 0x45eec : 0x45edc);
    case 0x45edc:
        push_word(1);
        push_word(m68k_read16(CPU.a[2] + OBJECT_ID));
        return call(56, 0x2e17c, 0x45ee8);
    case 0x45ee8:
        CPU.a[7] += 4;
        return resume(26, 0x45eee);
    case 0x45eec:
        result(0);
        return resume(8, 0x45eee);
    case 0x45eee:
        CPU.a[2] = restore();
        return return_to_caller(28);
    default: abort();
    }
}

native_fn support_lookup(uint32_t pc) {
    if (pc >= 0x456b8 && pc <= 0x457bc) return reserve_building;
    if (pc >= 0x45912 && pc <= 0x459d2) return seek_carrier;
    if (pc >= 0x45ec6 && pc <= 0x45eee) return candidate_handle;
    return NULL;
}
