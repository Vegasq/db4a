/* $0C32. The stream uses little-endian lengths and absolute offsets.
 * A2 reads commands, A3 advances through output and A4 can trail it by
 * just one byte. Each copy is interruptible even on overlapping runs. */
#include "unit_internal.h"

static uint16_t load_pair(uint8_t high, uint32_t low_address) {
    /* MOVE.B -(A7) reserves two bytes. The high byte remains visible
     * below SP even after MOVE.W (A7)+ and the low-byte replacement. */
    m68k_write8(CPU.a[7] - 2, high);
    return ((uint16_t)high << 8) | m68k_read8(low_address);
}

static uint16_t read_le(uint32_t address) {
    return load_pair(m68k_read8(address + 1), address);
}

static uint32_t emit_byte(uint8_t value, unsigned cycles, uint32_t next) {
    m68k_write8(CPU.a[3]++, value);
    flags_logic8(value);
    word(1, CPU.d[1] - 1);
    return resume(cycles, (uint16_t)CPU.d[1] == 0xffff ? next : m68k_cur_block);
}

static uint32_t unpack(void) {
    switch (m68k_cur_block) {
    case 0xc32:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        save(CPU.d[3]);
        save(CPU.d[2]);
        CPU.a[2] = CPU.a[0];
        CPU.a[3] = CPU.a[1];
        return resume(60, 0xc3a);
    case 0xc3a:
        CPU.d[2] = 0;
        CPU.d[1] = m68k_read8(CPU.a[2]++);
        flags_logic8(CPU.d[1]);
        return resume(34, CPU.n ? 0xc42 : 0xc84);
    case 0xc42:
        CPU.z = !(CPU.d[1] & 0x40);
        return resume(18, CPU.z ? 0xca0 : 0xc48);
    case 0xc48:
        cmp8(CPU.d[1], 0xfe);
        return resume(22, CPU.z ? 0xcb0 : 0xc4e);
    case 0xc4e:
        cmp8(CPU.d[1], 0xff);
        return resume(22, CPU.z ? 0xc6a : 0xc54);
    case 0xc54: /* short absolute copy */
        word(2, read_le(CPU.a[2]));
        CPU.a[2] += 2;
        word(1, add16(CPU.d[1] & 63, 3));
        CPU.a[4] = CPU.a[1] + CPU.d[2];
        return resume(84, 0xc96);
    case 0xc6a: /* long absolute copy */
        word(1, read_le(CPU.a[2]));
        word(2, read_le(CPU.a[2] + 2));
        flags_logic8(CPU.d[2]);
        CPU.a[2] += 4;
        CPU.a[4] = CPU.a[1] + CPU.d[2];
        return resume(102, 0xc96);
    case 0xc84: /* 3..10 bytes from the preceding 4 KiB */
        word(2, load_pair(CPU.d[1] & 255, CPU.a[2]++) & 0xfff);
        word(1, add16((uint16_t)CPU.d[1] >> 4, 3));
        CPU.a[4] = CPU.a[3] - CPU.d[2];
        return resume(72, 0xc96);
    case 0xc96:
        word(1, sub16(CPU.d[1], 1));
        return resume(8, 0xc98);
    case 0xc98: return emit_byte(m68k_read8(CPU.a[4]++), 22, 0xc9e);
    case 0xc9e: return resume(10, 0xc3a);
    case 0xca0:
        cmp8(CPU.d[1], 0x80);
        return resume(22, CPU.z ? 0xcca : 0xca6);
    case 0xca6: /* literal */
        byte(1, CPU.d[1] & 63);
        flags_logic8(CPU.d[1]);
        CPU.a[4] = CPU.a[2];
        CPU.a[2] += sx16(CPU.d[1]);
        return resume(34, 0xc96);
    case 0xcb0: /* repeat a byte */
        word(1, read_le(CPU.a[2]));
        byte(2, m68k_read8(CPU.a[2] + 2));
        CPU.a[2] += 3;
        word(1, sub16(CPU.d[1], 1));
        return resume(62, 0xcc0);
    case 0xcc0: return emit_byte(CPU.d[2], 18, 0xcc6);
    case 0xcc6: return resume(10, 0xc3a);
    case 0xcca:
        CPU.d[0] = sub16(CPU.d[0], CPU.d[3]);
        CPU.d[2] = restore();
        CPU.d[3] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(96);
    default: abort();
    }
}

/* $0CD8 consumes (pattern count, source pointer) descriptors. Raw data
 * can stay queued. For compressed data, drain pending transfers before
 * reusing the buffer and again before giving it back to the caller. */
static uint32_t queue_patterns(void) {
    switch (m68k_cur_block) {
    case 0x7d2:
        CPU.d[1] = (CPU.a[1] << 16) | asl16(CPU.d[0], 4);
        result(2);
        return resume(50, 0x38e);
    case 0xcd8:
        save(CPU.a[3]);
        save(CPU.a[2]);
        for (int i = 5; i >= 2; --i) save(CPU.d[i]);
        CPU.a[3] = CPU.a[0];
        move_word(3, CPU.a[1]);
        return resume(68, 0xce0);
    case 0xce0:
        byte(5, 0);
        move_word(4, m68k_read16(CPU.a[3]));
        CPU.a[3] += 2;
        return resume(22, CPU.z ? 0xd1a : 0xce6);
    case 0xce6:
        CPU.a[0] = m68k_read32(CPU.a[3]);
        CPU.a[3] += 4;
        return resume(22, CPU.n ? 0xcea : 0xd04);
    case 0xcea: return call(18, 0xfe4, 0xcee);
    case 0xcee:
        move_word(4, CPU.d[4] & 0x7fff);
        CPU.a[1] = 0xffff0000;
        return call(56, 0xc32, 0xcfc);
    case 0xcfc:
        byte(5, 255);
        CPU.a[0] = 0xffff0000;
        return resume(28, 0xd04);
    case 0xd04:
        move_word(0, CPU.d[4]);
        CPU.a[1] = sx16(CPU.d[3]);
        return call(26, 0x7d2, 0xd0c);
    case 0xd0c:
        word(4, CPU.d[4] << 5);
        word(3, add16(CPU.d[3], CPU.d[4]));
        flags_logic8(CPU.d[5]);
        return resume(32, CPU.z ? 0xce0 : 0xd14);
    case 0xd14: return call(18, 0xfe4, 0xd18);
    case 0xd18: return resume(10, 0xce0);
    case 0xd1a:
        for (int i = 2; i <= 5; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(76);
    case 0xd20: /* one compressed stream, byte length in D0 */
        save(CPU.d[3]);
        save(CPU.d[2]);
        return call(46, 0xfe4, 0xd28);
    case 0xd28:
        word(2, CPU.a[1]);
        move_word(3, CPU.d[0]);
        CPU.a[1] = 0xffff0000;
        return call(52, 0xc32, 0xd36);
    case 0xd36:
        CPU.d[0] = 2;
        CPU.a[0] = 0xffff0000;
        word(3, lsr16(CPU.d[3], 1));
        CPU.d[1] = (CPU.d[2] << 16) | (uint16_t)CPU.d[3];
        flags_logic16(CPU.d[1]);
        return call(72, 0x38e, 0xd4a);
    case 0xd4a: return call(18, 0xfe4, 0xd4e);
    case 0xd4e:
        CPU.d[2] = restore();
        CPU.d[3] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

native_fn unpack_lookup(uint32_t pc) {
    if (pc >= 0xc32 && pc <= 0xcca) return unpack;
    if (pc == 0x7d2 || (pc >= 0xcd8 && pc <= 0xd4e)) return queue_patterns;
    return NULL;
}
