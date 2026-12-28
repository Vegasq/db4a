/* The script delay and range callbacks use the same three-byte random
 * state as the firing code. All draws advance the cartridge's own state. */
#include "unit_internal.h"

/* $000E42 rotates through X. The first two bytes shift left and the
 * third shifts right. SUBX after EORI #$11,CCR supplies the incoming bit
 * of the third byte. Its old low bit is the outgoing X flag. */
static uint32_t random_byte(void) {
    CPU.a[0] = 0xffffe016;
    uint32_t state = CPU.a[0] + 1;
    uint8_t first = m68k_read8(state);
    uint8_t second = m68k_read8(state + 1);
    uint8_t third = m68k_read8(state + 2);
    uint8_t feedback = ((third >> 2) ^ third ^ (second >> 7) ^ 1) & 1;
    uint8_t next_first = (first << 1) | ((third >> 1) & 1);
    uint8_t next_second = (second << 1) | (first >> 7);
    uint8_t next_third = (third >> 1) | (feedback << 7);
    m68k_write8(state, next_first);
    m68k_write8(state + 1, next_second);
    m68k_write8(state + 2, next_third);
    CPU.x = third & 1;
    byte(1, next_second);
    CPU.d[0] = next_second ^ next_third;
    flags_logic8(CPU.d[0]);
    return return_to_caller(250);
}

/* UNIT[23] passes two VM words to $00437E. $000C0C takes the low
 * bytes as inclusive bounds. It narrows a mask over a single draw
 * until the result fits or becomes zero. Even a wrapped span of zero
 * terminates without consuming a second random byte. */
static uint32_t random_range(void) {
    switch (m68k_cur_block) {
    case 0x110d8: {
        CPU.a[0] = m68k_read32(CPU.a[7] + 4);
        uint32_t ctx = CPU.a[0];
        uint16_t top = sx8(m68k_read8(ctx + 11));
        word(0, add16(top, top));
        push_word(m68k_read16(ctx + 24 + sx16(CPU.d[0])));
        push_word(unit_argument(ctx));
        return call(124, 0x437e, 0x110fa);
    }
    case 0x110fa:
        CPU.a[7] += 4;
        return return_to_caller(32);
    case 0x437e:
        word(0, m68k_read16(CPU.a[7] + 4));
        move_word(1, m68k_read16(CPU.a[7] + 6));
        return resume(40, 0xc0c);
    case 0xc0c:
        save(CPU.d[3]);
        save(CPU.d[2]);
        byte(2, CPU.d[0]);
        byte(3, CPU.d[1]);
        flags_logic8(CPU.d[3]);
        return call(54, 0xe42, 0xc18);
    case 0xc18:
        byte(3, add8(CPU.d[3] - CPU.d[2], 1));
        byte(1, 255);
        flags_logic8(255);
        return resume(20, 0xc20);
    case 0xc20:
        cmp8(CPU.d[3], CPU.d[0]);
        return resume(14, cond_hi() ? 0xc2a : 0xc24);
    case 0xc24:
        byte(1, lsr8(CPU.d[1], 1));
        byte(0, CPU.d[0] & CPU.d[1]);
        flags_logic8(CPU.d[0]);
        return resume(28, CPU.z ? 0xc2a : 0xc20);
    case 0xc2a:
        byte(0, add8(CPU.d[2], CPU.d[0]));
        CPU.d[2] = restore();
        CPU.d[3] = restore();
        return return_to_caller(48);
    default: abort();
    }
}

/* UNIT[60] and TEAM[10]. Scale a random byte by the script argument
 * and store the quotient in the delay word immediately before the VM
 * context. DIVS also leaves its remainder in the high word of D0. */
static uint32_t random_delay(void) {
    switch (m68k_cur_block) {
    case 0x110a6:
        push_long(CPU.a[2]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 8);
        return call(58, 0x4396, 0x110b2);
    case 0x110b2:
        push_word(CPU.d[0]);
        push_word(unit_argument(CPU.a[2]));
        return call(78, 0x199d8, 0x110c6);
    case 0x110c6: {
        CPU.a[7] += 4;
        uint32_t scaled = (uint16_t)CPU.d[0];
        CPU.d[0] = ((scaled % 5) << 16) | (scaled / 5);
        CPU.a[2] -= 2;
        m68k_write16(CPU.a[2], CPU.d[0]);
        flags_logic16(CPU.d[0]);
        CPU.a[2] = restore();
        return return_to_caller(228);
    }
    case 0x4396:
        return resume(16, 0xe42);
    default: abort();
    }
}

/* $0199D8. Unsigned 8.8 multiply with the ROM's bias of 80. */
static uint32_t fixed_product(void) {
    switch (m68k_cur_block) {
    case 0x199d8: {
        uint32_t left = m68k_read16(CPU.a[7] + 4);
        uint32_t right = m68k_read16(CPU.a[7] + 6);
        CPU.d[0] = (left * right + 80) >> 8;
        CPU.d[1] = sub16(0, 1);
        cmp32(CPU.d[0], CPU.d[1]);
        return resume(170, cond_ls() ? 0x199f4 : 0x199f2);
    }
    case 0x199f2:
        result(CPU.d[1]);
        return resume(4, 0x199f4);
    case 0x199f4:
        return return_to_caller(16);
    default: abort();
    }
}

native_fn unit_random_lookup(uint32_t pc) {
    if (pc == 0xe42) return random_byte;
    if (pc == 0x4396 || (pc >= 0x110a6 && pc <= 0x110c6)) return random_delay;
    if (pc == 0x437e || (pc >= 0xc0c && pc <= 0xc2a) ||
        (pc >= 0x110d8 && pc <= 0x110fa)) return random_range;
    if (pc >= 0x199d8 && pc <= 0x199f4) return fixed_product;
    return NULL;
}
