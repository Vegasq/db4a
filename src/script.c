/* Script resource setup ($016Dxx) and native EMC callbacks. */
#include "script.h"
#include "native_step.h"
#include <stddef.h>

script_descriptor script_read_descriptor(uint32_t address) {
    return (script_descriptor){
        .text        = m68k_read32(address),
        .data        = m68k_read32(address + 4),
        .order       = m68k_read32(address + 8),
        .order_words = m68k_read16(address + 12),
        .data_words  = m68k_read16(address + 14),
        .callbacks   = m68k_read32(address + 16),
        .flag        = m68k_read16(address + 20),
    };
}

/* $01108A, shared by UNIT[16], TEAM[0] and BUILD[0]. The context is
 * passed at 4(SP). Its signed stack index selects a 16-bit argument.
 * The destination is the word immediately before the context. */
uint32_t script_divide_by_five(void) {
    uint32_t context = m68k_read32(CPU.a[7] + 4);
    int index = (int8_t)m68k_read8(context + 11);
    int value = (int16_t)m68k_read16(context + 22 + index * 2);
    uint16_t quotient = (uint16_t)(value / 5);
    uint16_t remainder = (uint16_t)(value % 5);
    m68k_write16(context - 2, quotient);

    /* DIVS packs remainder:quotient in D1. MOVE.W preserves high D0
     * and the X flag from doubling the sign-extended stack index. */
    CPU.a[0] = context - 2;
    CPU.d[0] = (CPU.d[0] & 0xffff0000u) | quotient;
    CPU.d[1] = ((uint32_t)remainder << 16) | quotient;
    CPU.x = index < 0;
    flags_logic16(quotient);
    return return_to_caller(246);
}

/* The current TEAM or BUILD object comes from a global, independently of
 * the VM context passed on the stack. Keep the field names provisional. */
static uint32_t object_word(uint32_t current, unsigned offset) {
    CPU.a[0] = m68k_read32(current);
    uint16_t value = m68k_read16(CPU.a[0] + offset);
    CPU.d[0] = (CPU.d[0] & 0xffff0000u) | value;
    flags_logic16(value);
    return return_to_caller(48);
}

static uint32_t build_word_5c(void) { return object_word(0xffd5ac, 0x5c); }
static uint32_t team_word_04(void)  { return object_word(0xffdca8, 0x04); }
static uint32_t team_word_06(void)  { return object_word(0xffdca8, 0x06); }
static uint32_t team_word_1a(void)  { return object_word(0xffdca8, 0x1a); }

static uint32_t return_zero(void) {
    CPU.d[0] = 0;
    flags_logic32(0);
    return return_to_caller(24);
}

static uint32_t leave_result_unchanged(void) {
    return return_to_caller(16);
}

native_fn script_lookup(uint32_t pc) {
    if (script_vm_block(pc)) return script_vm_step;
    switch (pc) {
    case 0x01108a: return script_divide_by_five;
    case 0x00c652: return build_word_5c;    /* BUILD[13] */
    case 0x02e520: return team_word_04;     /* TEAM[2] */
    case 0x02e52c: return team_word_06;     /* TEAM[12] */
    case 0x02e538: return team_word_1a;     /* TEAM[13] */
    case 0x045f82:                         /* UNIT[11] */
    case 0x0446c4:                         /* UNIT[14] */
    case 0x0112ee: return return_zero;      /* UNIT[38] */
    case 0x045a88: return leave_result_unchanged;  /* UNIT[39] */
    default: return NULL;
    }
}
