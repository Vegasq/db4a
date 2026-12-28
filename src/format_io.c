/* Guest C library used by the credits, briefing and status strings.
 * These functions use 32-bit pointers and 16-bit int arguments unless
 * the caller has explicitly widened a value. */
#include "unit_internal.h"

/* $49978 builds a digit string backwards. Zero returns an empty string
 * so the formatter can decide when to emit a leading zero. */
static uint32_t integer_text(void) {
    uint32_t pc = m68k_cur_block, fp = CPU.a[6];
    switch (pc) {
    case 0x49978:
        fp = link_frame(32);
        for (unsigned i = 3; i <= 5; ++i) m68k_write32(fp - 28 + 4*(i-3), CPU.d[i]);
        for (unsigned i = 2; i <= 5; ++i) m68k_write32(fp - 16 + 4*(i-2), CPU.a[i]);
        CPU.d[3] = m68k_read32(fp + 8);
        CPU.a[4] = m68k_read32(fp + 12);
        CPU.a[5] = m68k_read32(fp + 16);
        CPU.d[4] = m68k_read32(fp + 20);
        flags_logic32(CPU.d[3]);
        return resume(166, CPU.z ? 0x49996 : 0x499a0);
    case 0x49996:
        m68k_write8(CPU.a[5], CPU.d[3]);
        m68k_write32(CPU.a[4], CPU.a[5]);
        result(CPU.d[3]);
        return resume(34, 0x49a34);
    case 0x499a0:
        CPU.a[2] = CPU.a[5] + 21;
        CPU.d[5] = 0;
        m68k_write8(CPU.a[2], 0);
        flags_logic8(0);
        CPU.z = !(CPU.d[4] & 0x2000);
        return resume(50, CPU.z ? 0x499b6 : 0x499ae);
    case 0x499ae:
        flags_logic32(CPU.d[3]);
        return resume(14, CPU.n ? 0x499b2 : 0x499b6);
    case 0x499b2:
        CPU.d[5] = 1;
        CPU.d[3] = sub32(0, CPU.d[3]);
        return resume(14, 0x499b6);
    case 0x499b6:
        move_word(0, CPU.d[4] & 0x3000);
        return resume(26, CPU.z ? 0x499e2 : 0x499be);
    case 0x499be:
        CPU.d[1] = CPU.d[3];
        save(CPU.d[0]);
        result(10);
        return call(54, 0x49bfc, 0x499ca);
    case 0x499ca:
        CPU.d[0] = restore();
        byte(1, add8(CPU.d[1], '0'));
        m68k_write8(--CPU.a[2], CPU.d[1]);
        CPU.d[1] = CPU.d[3];
        result(10);
        return call(74, 0x49b18, 0x499dc);
    case 0x499dc:
        CPU.d[3] = CPU.d[1];
        flags_logic32(CPU.d[3]);
        return resume(14, CPU.z ? 0x49a20 : 0x499e0);
    case 0x499e0: return resume(10, 0x499be);
    case 0x499e2:
        CPU.z = !(CPU.d[4] & 0x800);
        return resume(18, CPU.z ? 0x499fc : 0x499e8);
    case 0x499e8:
        CPU.d[2] = '0';
        CPU.d[1] = 7;
        flags_logic32(7);
        return resume(16, 0x499ec);
    case 0x499ec:
        byte(0, add8(CPU.d[3] & CPU.d[1], CPU.d[2]));
        m68k_write8(--CPU.a[2], CPU.d[0]);
        CPU.d[3] = lsr32(CPU.d[3], 3);
        flags_logic32(CPU.d[3]);
        return resume(52, CPU.z ? 0x49a20 : 0x499fa);
    case 0x499fa: return resume(10, 0x499ec);
    case 0x499fc:
        CPU.z = !(CPU.d[4] & 0x200);
        return resume(18, CPU.z ? 0x49a08 : 0x49a02);
    case 0x49a02: case 0x49a08:
        CPU.a[0] = pc == 0x49a02 ? 0x49967 : 0x49956;
        return resume(pc == 0x49a02 ? 26 : 16, 0x49a0c);
    case 0x49a0c:
        CPU.a[3] = CPU.a[0];
        CPU.d[1] = 15;
        flags_logic32(15);
        return resume(12, 0x49a10);
    case 0x49a10:
        word(0, sx8(CPU.d[3] & CPU.d[1]));
        m68k_write8(--CPU.a[2], m68k_read8(CPU.a[3] + sx16(CPU.d[0])));
        CPU.d[3] = lsr32(CPU.d[3], 4);
        flags_logic32(CPU.d[3]);
        return resume(62, CPU.z ? 0x49a20 : 0x49a10);
    case 0x49a20:
        flags_logic32(CPU.d[5]);
        return resume(14, CPU.z ? 0x49a28 : 0x49a24);
    case 0x49a24:
        m68k_write8(--CPU.a[2], '-');
        flags_logic8('-');
        return resume(14, 0x49a28);
    case 0x49a28:
        m68k_write32(CPU.a[4], CPU.a[2]);
        CPU.a[5] -= CPU.a[2];
        CPU.d[0] = add32(CPU.a[5], 21);
        return resume(48, 0x49a34);
    case 0x49a34:
        for (unsigned i = 3; i <= 5; ++i) CPU.d[i] = m68k_read32(fp - 28 + 4*(i-3));
        for (unsigned i = 2; i <= 5; ++i) CPU.a[i] = m68k_read32(fp - 16 + 4*(i-2));
        return leave_frame(96);
    default: abort();
    }
}

/* strlen, strncpy, strcat and strcmp. The comparison subtracts bytes
 * first, then sign extends the wrapped difference. */
static uint32_t strings(void) {
    uint32_t fp = CPU.a[6];
    switch (m68k_cur_block) {
    case 0x49a40:
        fp = link_frame(4);
        CPU.a[1] = m68k_read32(fp + 8);
        CPU.a[0] = CPU.a[1];
        return resume(40, 0x49a4a);
    case 0x49a4a:
        flags_logic8(m68k_read8(CPU.a[0]++));
        return resume(18, CPU.z ? 0x49a4e : 0x49a4a);
    case 0x49a4e:
        CPU.a[0] -= 1 + CPU.a[1];
        result(CPU.a[0]);
        return leave_frame(56);
    case 0x49a58:
        fp = link_frame(8);
        m68k_write32(fp - 4, CPU.a[2]);
        CPU.a[1] = m68k_read32(fp + 8);
        CPU.a[2] = m68k_read32(fp + 12);
        CPU.d[2] = CPU.a[1];
        CPU.d[1] = m68k_read32(fp + 16);
        flags_logic32(CPU.d[1]);
        return resume(88, 0x49a6e);
    case 0x49a6e:
        CPU.d[1] = sub32(CPU.d[1], 1);
        return resume(26, CPU.n ? 0x49a76 : 0x49a72);
    case 0x49a72: case 0x49ae2: {
        uint8_t c = m68k_read8(CPU.a[2]++);
        m68k_write8(CPU.a[1]++, c);
        flags_logic8(c);
        if (m68k_cur_block == 0x49a72) return resume(22, CPU.z ? 0x49a76 : 0x49a6e);
        return resume(22, CPU.z ? 0x49ae6 : 0x49ae2);
    }
    case 0x49a76:
        result(0);
        return resume(18, 0x49a7c);
    case 0x49a7a:
        m68k_write8(CPU.a[1]++, CPU.d[0]);
        flags_logic8(CPU.d[0]);
        return resume(8, 0x49a7c);
    case 0x49a7c:
        CPU.d[1] = sub32(CPU.d[1], 1);
        return resume(26, CPU.n ? 0x49a80 : 0x49a7a);
    case 0x49a80:
        CPU.a[0] = CPU.d[2];
        CPU.a[2] = m68k_read32(fp - 4);
        return leave_frame(48);
    case 0x49acc:
        fp = link_frame(4);
        CPU.d[1] = CPU.a[2];
        CPU.a[1] = m68k_read32(fp + 8);
        CPU.a[2] = m68k_read32(fp + 12);
        result(CPU.a[1]);
        return resume(60, 0x49adc);
    case 0x49adc:
        flags_logic8(m68k_read8(CPU.a[1]++));
        return resume(18, CPU.z ? 0x49ae0 : 0x49adc);
    case 0x49ae0:
        --CPU.a[1];
        return resume(16, 0x49ae2);
    case 0x49ae6:
        CPU.a[0] = CPU.d[0];
        CPU.a[2] = CPU.d[1];
        return leave_frame(36);
    case 0x49af0:
        fp = link_frame(4);
        CPU.a[0] = m68k_read32(fp + 8);
        CPU.a[1] = m68k_read32(fp + 12);
        return resume(62, 0x49b08);
    case 0x49afe:
        cmp8(CPU.d[1], m68k_read8(CPU.a[0]++));
        return resume(18, CPU.z ? 0x49b08 : 0x49b02);
    case 0x49b02:
        byte(0, sub8(m68k_read8(--CPU.a[0]), CPU.d[1]));
        return resume(24, 0x49b0e);
    case 0x49b08:
        byte(1, m68k_read8(CPU.a[1]++));
        flags_logic8(CPU.d[1]);
        return resume(18, CPU.z ? 0x49b0c : 0x49afe);
    case 0x49b0c:
        byte(0, m68k_read8(CPU.a[0]));
        flags_logic8(CPU.d[0]);
        return resume(8, 0x49b0e);
    case 0x49b0e:
        result(sx8(CPU.d[0]));
        return leave_frame(36);
    default: abort();
    }
}

/* REA did not recover the console fallback at $49A8C. The ROM sends
 * CR before LF via the PUTC diagnostic and resets the stream count.
 * Keep the reference HAL's ILLEGAL event and fall-through at $47E8. */
static uint32_t console_output(void) {
    uint32_t fp = CPU.a[6];
    switch (m68k_cur_block) {
    case 0x47d8:
        CPU.cycles += 50;
        CPU.a[1] = 0x47455443;
        m68k_illegal(0x47de);
        return 0x47e0;
    case 0x47e0:
        CPU.cycles += 50;
        CPU.a[1] = 0x50555443;
        m68k_illegal(0x47e6);
        return 0x47e8;
    case 0x47e8:
        m68k_write16(0xffc050, 0);
        flags_logic16(0);
        return return_to_caller(32);
    case 0x47f0: return return_to_caller(16);
    case 0x4a00: return resume(16, 0x200);
    case 0x49a8c:
        fp = link_frame(8);
        m68k_write32(fp - 4, CPU.d[3]);
        byte(3, m68k_read8(fp + 9));
        CPU.a[0] = m68k_read32(fp + 10);
        CPU.d[0] = 0;
        m68k_write32(CPU.a[0] + 8, 0);
        cmp8(CPU.d[3], 10);
        return resume(110, CPU.z ? 0x49aa8 : 0x49ab4);
    case 0x49aa8:
        CPU.d[0] = 13;
        push_long(13);
        return call(50, 0x47e0, 0x49ab2);
    case 0x49ab2:
        CPU.a[7] += 4;
        return resume(16, 0x49ab4);
    case 0x49ab4:
        CPU.d[0] = (uint8_t)CPU.d[3];
        push_long(CPU.d[0]);
        return call(54, 0x47e0, 0x49ac0);
    case 0x49ac0:
        result((uint8_t)CPU.d[3]);
        CPU.d[3] = m68k_read32(fp - 4);
        flags_logic32(CPU.d[3]);
        return leave_frame(56);
    default: abort();
    }
}

static uint32_t put_string(void) {
    uint32_t fp = CPU.a[6], stream = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x49c70:
        fp = link_frame(16);
        m68k_write32(fp - 12, CPU.d[3]);
        m68k_write32(fp - 8, CPU.a[2]);
        m68k_write32(fp - 4, CPU.a[3]);
        CPU.a[3] = m68k_read32(fp + 8);
        CPU.a[2] = m68k_read32(fp + 12);
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(106, 0x49cb6);
    case 0x49c86:
        CPU.a[0] = stream + 8;
        CPU.d[0] = m68k_read32(CPU.a[0]);
        m68k_write32(CPU.a[0], sub32(CPU.d[0], 1));
        flags_logic32(CPU.d[0]);
        return resume(70, cond_le() ? 0x49ca0 : 0x49c92);
    case 0x49c92:
        CPU.a[1] = m68k_read32(stream);
        m68k_write32(stream, add32(CPU.a[1], 1));
        m68k_write8(CPU.a[1], CPU.d[1]);
        CPU.d[2] = sx8(m68k_read8(CPU.a[1]));
        flags_logic32(CPU.d[2]);
        return resume(70, 0x49cb4);
    case 0x49ca0:
        push_long(stream);
        word(2, (uint8_t)CPU.d[1]);
        push_word(CPU.d[2]);
        return call(68, 0x49a8c, 0x49cb0);
    case 0x49cb0:
        CPU.a[7] += 6;
        CPU.d[2] = CPU.d[0];
        flags_logic32(CPU.d[2]);
        return resume(20, 0x49cb4);
    case 0x49cb4:
        CPU.d[3] = CPU.d[2];
        flags_logic32(CPU.d[3]);
        return resume(4, 0x49cb6);
    case 0x49cb6:
        CPU.d[1] = sx8(m68k_read8(CPU.a[3]++));
        flags_logic32(CPU.d[1]);
        return resume(26, CPU.z ? 0x49cbe : 0x49c86);
    case 0x49cbe:
        CPU.d[0] = UINT32_MAX;
        cmp32(CPU.d[3], CPU.d[0]);
        return resume(24, CPU.z ? 0x49cc6 : 0x49cc4);
    case 0x49cc4:
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(8, 0x49cc6);
    case 0x49cc6:
        result(CPU.d[3]);
        CPU.d[3] = m68k_read32(fp - 12);
        CPU.a[2] = m68k_read32(fp - 8);
        CPU.a[3] = m68k_read32(fp - 4);
        return leave_frame(68);
    default: abort();
    }
}

native_fn format_io_lookup(uint32_t pc) {
    if (pc >= 0x49978 && pc <= 0x49a34) return integer_text;
    if ((pc >= 0x49a40 && pc <= 0x49a80) || (pc >= 0x49acc && pc <= 0x49b0e))
        return strings;
    if (pc >= 0x49c70 && pc <= 0x49cc6) return put_string;
    if ((pc >= 0x49a8c && pc <= 0x49ac0) || pc == 0x47d8 || pc == 0x47e0 || pc == 0x47e8 ||
        pc == 0x47f0 || pc == 0x4a00) return console_output;
    return NULL;
}
