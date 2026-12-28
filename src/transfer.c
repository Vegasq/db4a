/* $00038E. VBlank consumes a circular queue of 10-byte records.
 * D0 is the operation, A0 the source, D1 the destination and word
 * count. Entries publish their new tail only after the data is ready. */
#include "unit_internal.h"

enum { QUEUE = 0xffffe02a, HEAD = 0xffe2aa, TAIL = 0xffe2ac, READY = 0xffe2b2 };

static uint32_t swap_words(uint32_t value) {
    return (value << 16) | (value >> 16);
}

static uint32_t enqueue(void) {
    switch (m68k_cur_block) {
    case 0x38e:
        for (int i = 6; i >= 2; --i) save(CPU.d[i]);
        byte(6, m68k_read8(READY));
        flags_logic8(CPU.d[6]);
        return resume(64, 0x396);
    case 0x396:
        /* Zero length still writes the incoming low word of D2 if
         * this is the first iteration. */
        flags_logic16(CPU.d[1]);
        return resume(14, CPU.z ? 0x40e : 0x39c);
    case 0x39c:
        m68k_write8(READY, 0);
        word(3, m68k_read16(TAIL));
        word(2, add16(CPU.d[3], 10));
        cmp16(CPU.d[2], 640);
        return resume(62, cond_lt() ? 0x3b2 : 0x3b0);
    case 0x3b0:
        CPU.d[2] = 0;
        flags_logic32(0);
        return resume(8, 0x3b2);
    case 0x3b2:
        cmp16(CPU.d[2], m68k_read16(HEAD));
        return resume(22, CPU.z ? 0x404 : 0x3b8);
    case 0x3b8:
        CPU.a[1] = QUEUE + sx16(CPU.d[3]);
        m68k_write16(CPU.a[1], CPU.d[0]);
        CPU.d[4] = CPU.a[0] & 0xffffff;
        m68k_write32(CPU.a[1] + 2, CPU.d[4]);
        m68k_write32(CPU.a[1] + 6, CPU.d[1]);
        cmp16(CPU.d[0], 0x300);
        return resume(114, cond_ge() ? 0x40e : 0x3d6);
    case 0x3d6:
        /* A change of the source high word means the transfer must
         * be split, even when it ends exactly at a 64 KiB boundary. */
        word(1, add16(CPU.d[1], CPU.d[1]));
        CPU.d[5] = swap_words(add32(CPU.d[4], (uint16_t)CPU.d[1]));
        CPU.d[4] = swap_words(CPU.d[4]);
        cmp16(CPU.d[5], CPU.d[4]);
        return resume(46, CPU.z ? 0x40e : 0x3e6);
    case 0x3e6:
        CPU.d[5] = swap_words(CPU.d[5]);
        word(1, sub16(CPU.d[1], CPU.d[5]));
        word(4, CPU.d[1]);
        CPU.a[0] += sx16(CPU.d[4]);
        CPU.d[1] = swap_words(CPU.d[1]);
        word(1, add16(CPU.d[1], CPU.d[4]));
        CPU.d[1] = swap_words(CPU.d[1]);
        word(5, lsr16(CPU.d[5], 1));
        word(1, CPU.d[5]);
        word(4, lsr16(CPU.d[4], 1));
        m68k_write16(CPU.a[1] + 8, CPU.d[4]);
        m68k_write16(TAIL, CPU.d[2]);
        flags_logic16(CPU.d[2]);
        return resume(98, 0x396);
    case 0x404:
        m68k_write8(READY, 255);
        return call(26, 0xfd4, 0x40c);
    case 0x40c:
        return resume(10, 0x396);
    case 0x40e:
        m68k_write16(TAIL, CPU.d[2]);
        m68k_write8(READY, CPU.d[6]);
        flags_logic8(CPU.d[6]);
        for (int i = 2; i <= 6; ++i) CPU.d[i] = restore();
        return return_to_caller(92);
    default: abort();
    }
}

/* One poll per block. VBlank increments the frame word and consumes
 * ready transfers between polls. Keep the entry snapshot in D0 across
 * interrupts. A full queue waits for a new frame, not a specific head. */
static uint32_t wait_for_frame(void) {
    switch (m68k_cur_block) {
    case 0xfd4:
        save(CPU.d[0]);
        move_word(0, m68k_read16(0xffe006));
        return resume(26, 0xfda);
    case 0xfda:
        cmp16(CPU.d[0], m68k_read16(0xffe006));
        return resume(22, CPU.z ? 0xfda : 0xfe0);
    case 0xfe0:
        result(restore());
        return return_to_caller(28);
    case 0xfe4:
        push_word(CPU.d[0]);
        m68k_write8(READY, 255);
        move_word(0, m68k_read16(TAIL));
        return resume(30, 0xfee);
    case 0xfee:
        cmp16(CPU.d[0], m68k_read16(HEAD));
        return resume(22, CPU.z ? 0xff4 : 0xfee);
    case 0xff4:
        m68k_write16(HEAD, 0);
        m68k_write16(TAIL, 0);
        move_word(0, m68k_read16(CPU.a[7]));
        CPU.a[7] += 2;
        return return_to_caller(48);
    default: abort();
    }
}

native_fn transfer_lookup(uint32_t pc) {
    if (pc >= 0x38e && pc <= 0x40e) return enqueue;
    if (pc >= 0xfd4 && pc <= 0xff4) return wait_for_frame;
    return NULL;
}
