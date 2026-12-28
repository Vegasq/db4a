/* $128AA and $12992 are parallel sequences with different art,
 * sprite descriptors and frame tables. Keep return addresses in their
 * own sequence so interrupts and the controller poll see the right PC. */
#include "unit_internal.h"

static uint32_t result_screen(void) {
    uint32_t pc = m68k_cur_block;
    bool win = pc < 0x12992;
    uint32_t offset = win ? 0 : 0x12992 - 0x128aa;
    switch (pc - offset) {
    case 0x128aa:
        for (int i = 6; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 4;
        CPU.d[3] = 1;
        CPU.d[4] = 0;
        flags_logic32(0);
        return call(104, 0x4330, pc + 16);
    case 0x128ba:
        CPU.d[0] = 0;
        slot_long(0);
        return call(48, 0x4792, pc + 10);
    case 0x128c4:
        CPU.d[6] = CPU.d[0];
        flags_logic32(CPU.d[6]);
        return call(32, 0x4342, pc + 8);
    case 0x128cc:
        slot_word(1);
        return call(40, 0x43a2, pc + 10);
    case 0x128d6:
        slot_word(30);
        push_word(20);
        return call(54, 0xc7e82, pc + 14);
    case 0x128e4:
        CPU.a[7] += 2;
        slot_word(0xd000);
        return call(56, 0xc7e58, pc + 12);
    case 0x128f0: return call(28, 0x4304, pc + 6);
    case 0x128f6:
        slot_word(win ? 11 : 9);
        return call(40, 0xc7d0e, pc + 10);
    case 0x12900:
        slot_long(CPU.a[0]);
        return call(40, 0x4320, pc + 8);
    case 0x12908:
        slot_word(win);
        return call(40, 0x9d06, pc + 10);
    case 0x12912: return call(28, 0xa62e, pc + 6);
    case 0x12918:
        cmp16(CPU.d[4], 11);
        return resume(22, CPU.c ? 0x1292e + offset : pc + 6);
    case 0x1291e:
        slot_word(CPU.d[3]);
        return call(36, win ? 0xc7e22 : 0xc7dec, pc + 8);
    case 0x12926:
        word(3, add16(CPU.d[3], 1) & 3);
        CPU.d[4] = 0;
        flags_logic32(0);
        return resume(28, pc + 8);
    case 0x1292e:
        word(4, add16(CPU.d[4], 1));
        return call(36, 0x4d46, pc + 8);
    case 0x12936:
        word(5, CPU.d[0]);
        CPU.d[0] = (uint16_t)CPU.d[5];
        cmp32(CPU.d[0], 'A');
        return resume(48, CPU.z ? 0x12964 + offset : pc + 14);
    case 0x12944: case 0x1294c: case 0x12954:
        cmp32(CPU.d[0], pc == 0x12944 + offset ? 'B' : pc == 0x1294c + offset ? 'C' : 'S');
        return resume(32, CPU.z ? 0x12964 + offset : pc + 8);
    case 0x1295c: return call(28, 0x43f2, pc + 6);
    case 0x12962:
        CPU.d[5] = 0;
        flags_logic32(0);
        return resume(8, pc + 2);
    case 0x12964:
        flags_logic16(CPU.d[5]);
        return resume(14, CPU.z ? 0x12912 + offset : pc + 4);
    case 0x12968: return call(28, 0x4330, pc + 6);
    case 0x1296e:
        CPU.d[0] = 0;
        slot_word(0);
        push_word(0);
        return call(54, 0xc7e82, pc + 12);
    case 0x1297a:
        CPU.a[7] += 2;
        return call(44, 0xc7e70, pc + 8);
    case 0x12982:
        slot_long(CPU.d[6]);
        return call(40, 0x4792, pc + 8);
    case 0x1298a:
        CPU.a[7] += 4;
        for (int i = 3; i <= 6; ++i) CPU.d[i] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

native_fn result_screen_lookup(uint32_t pc) {
    return pc >= 0x128aa && pc <= 0x12a72 ? result_screen : NULL;
}
