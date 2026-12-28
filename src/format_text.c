/* $491C2 sprintf and $4935C its format engine. Every variadic
 * argument occupies a long, including the width and precision from
 * '*'. The five output loops can each suspend at the console call. */
#include "unit_internal.h"

enum {
    COUNT = 40, PREFIX_LEN = 44, CONVERSION = 48, NUMBER = 52,
    DIGITS = 56, PREFIX = 59, BUFFER = 81, NEXT = 0x49942, END = 0x4994c,
    PLUS = 1, LEFT = 2, SPACE = 4, ALT = 8, ZERO = 16, SHORT_ARG = 32,
    LONG_ARG = 64, FLOATING = 128, HEX = 256, UPPER = 512, POINTER = 1024,
    OCTAL = 2048, UNSIGNED_DEC = 4096, SIGNED_DEC = 8192, STRING = 16384,
    INTEGER = HEX | UPPER | POINTER | OCTAL | UNSIGNED_DEC | SIGNED_DEC
};

static void add_count(uint32_t n) {
    uint32_t addr = CPU.a[6] - COUNT;
    m68k_write32(addr, add32(m68k_read32(addr), n));
}

static uint32_t argument(unsigned reg) {
    uint32_t ptr = CPU.a[6] + 16;
    m68k_write32(ptr, add32(m68k_read32(ptr), 4));
    CPU.a[reg] = m68k_read32(ptr) - 4;
    return m68k_read32(CPU.a[reg]);
}

static void set_option(unsigned mask) {
    CPU.z = !(CPU.d[3] & mask);
    CPU.d[3] |= mask;
}

static uint32_t option(unsigned mask, uint32_t yes, uint32_t no) {
    CPU.z = !(CPU.d[3] & mask);
    return resume(18, CPU.z ? no : yes);
}

/* The stream lives on the guest stack. Store the final NUL separately
 * from the body so the returned count excludes it. */
static uint32_t to_buffer(void) {
    uint32_t pc = m68k_cur_block, fp = CPU.a[6];
    bool supplied_list = pc >= 0x49268;
    unsigned start = supplied_list ? 32 : 36;
    switch (pc) {
    /* Four stream adapters supply either a pointer to the remaining
     * stack arguments or the caller's list. Two use the default stream. */
    case 0x491a4: case 0x49230: case 0x4924c: case 0x492ca: {
        fp = link_frame(4);
        bool standard = pc == 0x491a4 || pc == 0x4924c;
        uint32_t format = fp + (standard ? 8 : 12);
        if (pc == 0x491a4 || pc == 0x49230) {
            CPU.a[0] = format + 4;
            push_long(CPU.a[0]);
        } else {
            push_long(m68k_read32(format + 4));
        }
        push_long(m68k_read32(format));
        if (standard) save(0xffdec0);
        else push_long(m68k_read32(fp + 8));
        unsigned cycles = pc == 0x491a4 ? 132 : pc == 0x49230 ? 130 : pc == 0x4924c ? 128 : 126;
        return call(cycles, 0x4935c, pc + (pc == 0x491a4 ? 26 : pc == 0x492ca ? 22 : 24));
    }
    case 0x491be: case 0x49248: case 0x49264: case 0x492e0:
        return leave_frame(28);
    case 0x49268:
        fp = link_frame(36);
        m68k_write32(fp - 4, CPU.d[3]);
        m68k_write32(fp - 24, 0x7fffffff);
        m68k_write32(fp - 32, m68k_read32(fp + 8));
        slot_long(m68k_read32(fp + 16));
        push_long(m68k_read32(fp + 12));
        save(fp - 32);
        return call(190, 0x4935c, 0x49290);
    case 0x491c2:
        fp = link_frame(40);
        m68k_write32(fp - 8, CPU.d[3]);
        m68k_write32(fp - 4, CPU.a[2]);
        m68k_write16(fp - 12, 0x42);
        m68k_write32(fp - 28, 0x7fffffff);
        m68k_write32(fp - 36, m68k_read32(fp + 8));
        CPU.a[2] = fp + 16;
        slot_long(CPU.a[2]);
        push_long(m68k_read32(fp + 12));
        save(fp - 36);
        return call(222, 0x4935c, 0x491f4);
    case 0x491f4: case 0x49290:
        CPU.a[7] += 8;
        CPU.d[3] = CPU.d[0];
        flags_logic32(CPU.d[3]);
        return resume(30, pc + (CPU.n ? 48 : 6));
    case 0x491fa: case 0x49296:
        CPU.a[0] = fp - start + 8;
        CPU.d[0] = m68k_read32(CPU.a[0]);
        m68k_write32(CPU.a[0], sub32(CPU.d[0], 1));
        flags_logic32(CPU.d[0]);
        return resume(66, pc + (cond_le() ? 26 : 12));
    case 0x49206: case 0x492a2:
        CPU.a[0] = fp - start;
        CPU.a[1] = m68k_read32(CPU.a[0]);
        m68k_write32(CPU.a[0], add32(CPU.a[1], 1));
        m68k_write8(CPU.a[1], 0);
        flags_logic8(0);
        return resume(74, pc + 30);
    case 0x49214: case 0x492b0:
        CPU.a[1] = fp - start;
        slot_long(CPU.a[1]);
        push_word(0);
        return call(70, 0x49a8c, pc + 16);
    case 0x492c0:
        CPU.d[0] = CPU.d[3];
        CPU.d[3] = m68k_read32(fp - 4);
        flags_logic32(CPU.d[3]);
        return leave_frame(48);
    case 0x49224:
        result(CPU.d[3]);
        CPU.d[3] = m68k_read32(fp - 8);
        CPU.a[2] = m68k_read32(fp - 4);
        return leave_frame(60);
    default: abort();
    }
}

/* Read the flags, minimum width, precision and optional length. */
static uint32_t read_field(void) {
    uint32_t pc = m68k_cur_block, fp = CPU.a[6];
    switch (pc) {
    case 0x4935c:
        fp = link_frame(88);
        for (int i = 3; i <= 7; ++i) m68k_write32(fp - 36 + 4*(i-3), CPU.d[i]);
        for (int i = 2; i <= 5; ++i) m68k_write32(fp - 16 + 4*(i-2), CPU.a[i]);
        CPU.a[2] = m68k_read32(fp + 8);
        CPU.a[5] = m68k_read32(fp + 12);
        result(0);
        m68k_write32(fp - COUNT, 0);
        return resume(170, NEXT);
    case 0x49378:
        cmp8(m68k_read8(CPU.a[5]), '%');
        return resume(26, CPU.z ? 0x493c0 : 0x4937e);
    case 0x493c0:
        CPU.d[3] = CPU.d[7] = 0;
        CPU.d[6] = CPU.d[5] = UINT32_MAX;
        m68k_write32(fp - PREFIX_LEN, 0);
        flags_logic32(0);
        return resume(40, 0x493cc);
    case 0x493cc:
        CPU.d[2] = '#';
        CPU.d[1] = ' ';
        flags_logic32(CPU.d[1]);
        return resume(16, 0x493d0);
    case 0x493d0:
        byte(0, m68k_read8(++CPU.a[5]));
        cmp8(CPU.d[0], CPU.d[1]);
        return resume(38, CPU.z ? 0x493f6 : 0x493d8);
    case 0x493d8:
        cmp8(CPU.d[0], CPU.d[2]);
        return resume(14, CPU.z ? 0x493fc : 0x493dc);
    case 0x493dc: case 0x493e2:
        cmp8(CPU.d[0], pc == 0x493dc ? '+' : '-');
        return resume(22, pc + (CPU.z ? 14 : 6));
    case 0x493e8: return resume(10, 0x49402);
    case 0x493ea: case 0x493f0: case 0x493f6: case 0x493fc:
        set_option(1u << ((pc - 0x493ea) / 6));
        return resume(22, pc == 0x493fc ? 0x493d0 : 0x493cc);
    case 0x49402:
        cmp8(m68k_read8(CPU.a[5]), '0');
        return resume(26, CPU.z ? 0x49408 : 0x4940e);
    case 0x49408:
        set_option(ZERO);
        ++CPU.a[5];
        return resume(28, 0x4940e);
    case 0x4940e:
        cmp8(m68k_read8(CPU.a[5]), '*');
        return resume(26, CPU.z ? 0x49414 : 0x4942a);
    case 0x49414:
        CPU.d[5] = argument(1);
        flags_logic32(CPU.d[5]);
        return resume(68, CPU.n ? 0x49420 : 0x49426);
    case 0x49420:
        set_option(LEFT);
        CPU.d[5] = sub32(0, CPU.d[5]);
        return resume(18, 0x49426);
    case 0x49426:
        ++CPU.a[5];
        return resume(26, 0x49468);
    case 0x4942a:
        move_word(2, sx8(m68k_read8(CPU.a[5])));
        CPU.a[1] = 0x49f39;
        CPU.z = !(m68k_read8(CPU.a[1] + sx16(CPU.d[2])) & 4);
        return resume(60, CPU.z ? 0x4943e : 0x4943c);
    case 0x4943c:
        CPU.d[5] = 0;
        flags_logic32(0);
        return resume(8, 0x4943e);
    case 0x4943e: case 0x49484:
        if (pc == 0x49484) CPU.d[6] = 0;
        CPU.a[4] = 0x49f38;
        CPU.d[1] = 2;
        CPU.a[0] = '0';
        flags_logic32(2);
        return pc == 0x4943e ? resume(46, 0x4945e) : resume(54, 0x494a6);
    case 0x4944c: case 0x49494: {
        unsigned reg = pc == 0x4944c ? 5 : 6;
        CPU.d[0] = sx8(m68k_read8(CPU.a[5]++));
        CPU.d[reg] = sub32(10 * CPU.d[reg] + CPU.d[0], CPU.a[0]);
        return resume(68, pc + 18);
    }
    case 0x4945e: case 0x494a6:
        move_word(0, sx8(m68k_read8(CPU.a[5])));
        CPU.z = !(m68k_read8(CPU.a[4] + 1 + sx16(CPU.d[0])) & (1 << (CPU.d[1] & 7)));
        return resume(42, CPU.z ? pc + 10 : pc - 18);
    case 0x49468:
        cmp8(m68k_read8(CPU.a[5]), '.');
        return resume(26, CPU.z ? 0x4946e : 0x494b0);
    case 0x4946e:
        cmp8(m68k_read8(++CPU.a[5]), '*');
        return resume(42, CPU.z ? 0x49476 : 0x49484);
    case 0x49476:
        CPU.d[6] = argument(1);
        flags_logic32(CPU.d[6]);
        ++CPU.a[5];
        return resume(84, 0x494b0);
    case 0x494b0:
        byte(0, m68k_read8(CPU.a[5]));
        cmp8(CPU.d[0], 'L');
        return resume(30, CPU.z ? 0x494d0 : 0x494b8);
    case 0x494b8: case 0x494be:
        cmp8(CPU.d[0], pc == 0x494b8 ? 'h' : 'l');
        return resume(22, pc + (CPU.z ? 14 : 6));
    case 0x494c4: return resume(10, 0x494d2);
    case 0x494c6: case 0x494cc:
        set_option(pc == 0x494c6 ? SHORT_ARG : LONG_ARG);
        return resume(pc == 0x494c6 ? 22 : 12, 0x494d0);
    case 0x494d0:
        ++CPU.a[5];
        return resume(16, 0x494d2);
    default: abort();
    }
}

/* The compiler emitted a binary search on the conversion byte. Each
 * equality branch reuses the comparison flags of the preceding block. */
static uint32_t conversion(void) {
    uint32_t pc = m68k_cur_block, fp = CPU.a[6];
    switch (pc) {
    case 0x494d2:
        CPU.d[0] = sx8(m68k_read8(CPU.a[5]++));
        m68k_write32(fp - CONVERSION, CPU.d[0]);
        cmp32(CPU.d[0], 32767);
        return resume(64, cond_gt() ? 0x495e6 : 0x494e6);
    case 0x494e6:
        cmp32(CPU.d[0], -32768);
        return resume(32, cond_lt() ? 0x495e6 : 0x494f0);
    case 0x494f0: cmp16(CPU.d[0], 'g'); return resume(22, cond_gt() ? 0x4953a : 0x494f6);
    case 0x494f6: return resume(10, CPU.z ? 0x49576 : 0x494f8);
    case 0x494f8: cmp16(CPU.d[0], 'c'); return resume(22, cond_gt() ? 0x4951e : 0x494fe);
    case 0x494fe: return resume(10, CPU.z ? 0x495d6 : 0x49502);
    case 0x49502: cmp16(CPU.d[0], 'G'); return resume(22, cond_gt() ? 0x49514 : 0x49508);
    case 0x49508: return resume(10, CPU.z ? 0x49576 : 0x4950a);
    case 0x4950a: cmp16(CPU.d[0], 'E'); return resume(22, CPU.z ? 0x49512 : 0x495e6);
    case 0x49512: return resume(10, 0x4957c);
    case 0x49514: cmp16(CPU.d[0], 'X'); return resume(22, CPU.z ? 0x4951c : 0x495e6);
    case 0x4951c: return resume(10, 0x49582);
    case 0x4951e: cmp16(CPU.d[0], 'e'); return resume(22, cond_gt() ? 0x49530 : 0x49524);
    case 0x49524: return resume(10, CPU.z ? 0x4957c : 0x49526);
    case 0x49526: cmp16(CPU.d[0], 'd'); return resume(22, CPU.z ? 0x4952e : 0x495e6);
    case 0x4952e: return resume(10, 0x495a0);
    case 0x49530: cmp16(CPU.d[0], 'f'); return resume(22, CPU.z ? 0x49538 : 0x495e6);
    case 0x49538: return resume(10, 0x4957c);
    case 0x4953a: cmp16(CPU.d[0], 'p'); return resume(22, cond_gt() ? 0x4955e : 0x49540);
    case 0x49540: return resume(10, CPU.z ? 0x4958e : 0x49542);
    case 0x49542: cmp16(CPU.d[0], 'n'); return resume(22, cond_gt() ? 0x49554 : 0x49548);
    case 0x49548: return resume(10, CPU.z ? 0x495ac : 0x4954a);
    case 0x4954a: cmp16(CPU.d[0], 'i'); return resume(22, CPU.z ? 0x49552 : 0x495e6);
    case 0x49552: return resume(10, 0x495a0);
    case 0x49554: cmp16(CPU.d[0], 'o'); return resume(22, CPU.z ? 0x4955c : 0x495e6);
    case 0x4955c: return resume(10, 0x49594);
    case 0x4955e: cmp16(CPU.d[0], 'u'); return resume(22, cond_gt() ? 0x4956e : 0x49564);
    case 0x49564: return resume(10, CPU.z ? 0x4959a : 0x49566);
    case 0x49566: cmp16(CPU.d[0], 's'); return resume(22, CPU.z ? 0x4956c : 0x495e6);
    case 0x4956c: return resume(10, 0x495a6);
    case 0x4956e: cmp16(CPU.d[0], 'x'); return resume(22, CPU.z ? 0x49588 : 0x49574);
    case 0x49574: return resume(10, 0x495e6);
    case 0x49576:
        flags_logic32(CPU.d[6]);
        return resume(14, CPU.z ? 0x4957a : 0x4957c);
    case 0x4957a:
        CPU.d[6] = 1;
        flags_logic32(1);
        return resume(8, 0x4957c);
    case 0x4957c: case 0x49582: case 0x49588: case 0x4958e:
    case 0x49594: case 0x4959a: case 0x495a0: case 0x495a6: {
        static const unsigned kinds[] = {
            FLOATING, UPPER, HEX, POINTER, OCTAL, UNSIGNED_DEC, SIGNED_DEC, STRING
        };
        set_option(kinds[(pc - 0x4957c) / 6]);
        return resume(22, 0x495f8);
    }
    case 0x495ac: return option(SHORT_ARG, 0x495b2, 0x495c4);
    case 0x495b2: case 0x495c4:
        CPU.a[1] = argument(1);
        if (pc == 0x495b2) {
            uint16_t n = m68k_read16(fp - COUNT + 2);
            m68k_write16(CPU.a[1], n);
            flags_logic16(n);
        } else {
            uint32_t n = m68k_read32(fp - COUNT);
            m68k_write32(CPU.a[1], n);
            flags_logic32(n);
        }
        return resume(pc == 0x495b2 ? 84 : 92, NEXT);
    case 0x495d6:
        CPU.d[0] = argument(1);
        m68k_write8(fp - PREFIX, CPU.d[0]);
        flags_logic8(CPU.d[0]);
        return resume(80, 0x495ec);
    case 0x495e6: {
        uint8_t c = m68k_read8(fp - CONVERSION + 3);
        m68k_write8(fp - PREFIX, c);
        flags_logic8(c);
        return resume(20, 0x495ec);
    }
    case 0x495ec:
        m68k_write8(fp - PREFIX + 1, 0);
        CPU.a[3] = fp - PREFIX;
        CPU.d[4] = 1;
        flags_logic32(1);
        return resume(40, 0x495f8);
    default: abort();
    }
}

static uint32_t fetch_value(void) {
    uint32_t pc = m68k_cur_block, fp = CPU.a[6];
    switch (pc) {
    case 0x495f8: return option(FLOATING, 0x495fe, 0x4961e);
    /* The cartridge has no floating point support. Issue the linker
     * diagnostic to the console stream, then call the reset stub. */
    case 0x495fe:
        slot_long(0xffdedc);
        save(0x492e4);
        return call(72, 0x49c70, 0x4960e);
    case 0x4960e:
        CPU.a[7] += 4;
        CPU.d[0] = 1;
        slot_long(1);
        return call(64, 0x4a00, 0x4961a);
    case 0x4961a: return resume(10, 0x49708);
    case 0x4961e:
        move_word(2, CPU.d[3] & INTEGER);
        return resume(26, CPU.z ? 0x496e4 : 0x49628);
    case 0x49628: return option(POINTER, 0x4962e, 0x49648);
    case 0x4962e:
        m68k_write32(fp - NUMBER, argument(0));
        set_option(ALT);
        CPU.d[6] = 8;
        result('x');
        m68k_write32(fp - CONVERSION, CPU.d[0]);
        return resume(124, 0x496be);
    case 0x49648: return option(SIGNED_DEC, 0x4964e, 0x49682);
    case 0x4964e: return option(LONG_ARG, 0x49654, 0x49662);
    case 0x49654: case 0x49688: {
        uint32_t n = argument(0);
        m68k_write32(fp - NUMBER, n);
        flags_logic32(n);
        return resume(80, 0x496be);
    }
    case 0x49662: return option(SHORT_ARG, 0x49668, 0x49676);
    case 0x49668: case 0x49676: case 0x496b0:
        CPU.d[2] = argument(0);
        if (pc == 0x49668) CPU.d[2] = sx16(CPU.d[2]);
        flags_logic32(CPU.d[2]);
        return resume(pc == 0x49668 ? 72 : pc == 0x49676 ? 68 : 58, 0x496ba);
    case 0x49682: return option(LONG_ARG, 0x49688, 0x49696);
    case 0x49696: return option(SHORT_ARG, 0x4969c, 0x496b0);
    case 0x4969c:
        CPU.d[2] = argument(0);
        CPU.d[0] = (uint16_t)CPU.d[2];
        m68k_write32(fp - NUMBER, CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return resume(96, 0x496be);
    case 0x496ba:
        m68k_write32(fp - NUMBER, CPU.d[2]);
        flags_logic32(CPU.d[2]);
        return resume(16, 0x496be);
    case 0x496be:
        flags_logic32(CPU.d[6]);
        return resume(14, CPU.n ? 0x496c2 : 0x496c4);
    case 0x496c2:
        CPU.d[6] = 1;
        flags_logic32(1);
        return resume(8, 0x496c4);
    case 0x496c4:
        slot_long(CPU.d[3]);
        save(fp - BUFFER);
        save(fp - DIGITS);
        push_long(m68k_read32(fp - NUMBER));
        return call(114, 0x49978, 0x496d8);
    case 0x496d8:
        CPU.a[7] += 12;
        CPU.d[4] = CPU.d[0];
        flags_logic32(CPU.d[4]);
        CPU.a[3] = m68k_read32(fp - DIGITS);
        return resume(46, 0x49708);
    case 0x496e4: return option(STRING, 0x496ea, 0x49708);
    case 0x496ea:
        CPU.a[3] = argument(3);
        slot_long(CPU.a[3]);
        return call(98, 0x49a40, 0x496fc);
    case 0x496fc:
        CPU.d[4] = CPU.d[0];
        flags_logic32(CPU.d[6]);
        return resume(18, CPU.n ? 0x49708 : 0x49702);
    case 0x49702:
        cmp32(CPU.d[6], CPU.d[4]);
        return resume(16, cond_ge() ? 0x49708 : 0x49706);
    case 0x49706:
        CPU.d[4] = CPU.d[6];
        flags_logic32(CPU.d[4]);
        return resume(4, 0x49708);
    default: abort();
    }
}

/* Prefix length is separate from the magnitude. Zero-fill applies
 * after the prefix, including the pointer's 0x and any sign. */
static uint32_t measure_field(void) {
    uint32_t pc = m68k_cur_block, fp = CPU.a[6];
    switch (pc) {
    case 0x49708:
        move_word(2, CPU.d[3] & (SIGNED_DEC | FLOATING | OCTAL | POINTER | HEX | UPPER));
        return resume(26, CPU.z ? 0x4977a : 0x49710);
    case 0x49710:
        CPU.a[4] = fp - PREFIX;
        move_word(2, CPU.d[3] & (SIGNED_DEC | FLOATING));
        return resume(42, CPU.z ? 0x49740 : 0x4971c);
    case 0x4971c:
        cmp8(m68k_read8(CPU.a[3]), '-');
        return resume(26, CPU.z ? 0x49722 : 0x49728);
    case 0x49722:
        m68k_write8(CPU.a[4]++, m68k_read8(CPU.a[3]++));
        CPU.d[4] = sub32(CPU.d[4], 1);
        return resume(38, 0x4976c);
    case 0x49728: return option(PLUS, 0x4972e, 0x49734);
    case 0x49734: return option(SPACE, 0x4973a, 0x4976c);
    case 0x4972e: case 0x4973a: case 0x49768: {
        uint8_t c = pc == 0x4972e ? '+' : pc == 0x4973a ? ' ' : '0';
        m68k_write8(CPU.a[4]++, c);
        flags_logic8(c);
        return resume(pc == 0x49768 ? 12 : 22, 0x4976c);
    }
    case 0x49740: return option(ALT, 0x49746, 0x4976c);
    case 0x49746:
        flags_logic32(m68k_read32(fp - NUMBER));
        return resume(26, CPU.z ? 0x4976c : 0x4974c);
    case 0x4974c:
        move_word(2, CPU.d[3] & (HEX | UPPER | POINTER));
        return resume(26, CPU.z ? 0x4975e : 0x49754);
    case 0x49754: {
        m68k_write8(CPU.a[4]++, '0');
        uint8_t c = m68k_read8(fp - CONVERSION + 3);
        m68k_write8(CPU.a[4]++, c);
        flags_logic8(c);
        return resume(38, 0x4976c);
    }
    case 0x4975e: return option(OCTAL, 0x49764, 0x4976c);
    case 0x49764:
        cmp32(CPU.d[6], CPU.d[4]);
        return resume(16, cond_gt() ? 0x4976c : 0x49768);
    case 0x4976c:
        m68k_write8(CPU.a[4], 0);
        CPU.a[1] = fp - PREFIX;
        CPU.a[4] -= CPU.a[1];
        m68k_write32(fp - PREFIX_LEN, CPU.a[4]);
        flags_logic32(CPU.a[4]);
        return resume(52, 0x4977a);
    case 0x4977a:
        move_word(2, CPU.d[3] & INTEGER);
        return resume(26, CPU.z ? 0x4978a : 0x49782);
    case 0x49782:
        cmp32(CPU.d[6], CPU.d[4]);
        return resume(16, cond_le() ? 0x4978a : 0x49786);
    case 0x49786:
        CPU.d[7] = CPU.d[6] = sub32(CPU.d[6], CPU.d[4]);
        flags_logic32(CPU.d[7]);
        return resume(12, 0x4978a);
    case 0x4978a:
        CPU.d[5] -= m68k_read32(fp - PREFIX_LEN) + CPU.d[7];
        CPU.d[5] = sub32(CPU.d[5], CPU.d[4]);
        flags_logic32(CPU.d[5]);
        return resume(50, cond_le() ? 0x497f0 : 0x49796);
    case 0x49796: return option(LEFT, 0x497f0, 0x4979c);
    case 0x4979c: return option(ZERO, 0x497a2, 0x497a8);
    case 0x497a2:
        CPU.d[7] = add32(CPU.d[7], CPU.d[5]);
        CPU.d[5] = 0;
        flags_logic32(0);
        return resume(26, 0x497f0);
    default: abort();
    }
}

/* DBRA acts only on a word. The subsequent subtraction continues
 * the loop if there is still a nonzero high word. */
static uint32_t repeat_byte(unsigned reg, uint32_t body) {
    word(reg, CPU.d[reg] - 1);
    return resume(10, (uint16_t)CPU.d[reg] == 65535 ? m68k_cur_block + 4 : body);
}

static uint32_t high_word(unsigned reg, uint32_t body) {
    CPU.d[reg] = sub32(CPU.d[reg], 65536);
    cmp32(CPU.d[reg], UINT32_MAX);
    return resume(56, CPU.z ? m68k_cur_block + 14 : body);
}

static uint32_t emit_field(void) {
    uint32_t pc = m68k_cur_block, fp = CPU.a[6], stream = CPU.a[2];
    switch (pc) {
    case 0x4937e: case 0x497ae: case 0x49804: case 0x4984c: case 0x49898: case 0x498fa: {
        unsigned a = pc == 0x497ae || pc == 0x4984c || pc == 0x498fa;
        unsigned d = pc == 0x4937e ? 0 : 2;
        CPU.a[a] = stream + 8;
        CPU.d[d] = m68k_read32(CPU.a[a]);
        m68k_write32(CPU.a[a], sub32(CPU.d[d], 1));
        flags_logic32(CPU.d[d]);
        if (!cond_le()) return resume(70, pc + 12);
        return resume(70, pc + (pc == 0x498fa ? 26 : a ? 22 : 28));
    }
    case 0x4938a: case 0x49810: case 0x498a4: {
        unsigned src = pc == 0x4938a ? 5 : pc == 0x49810 ? 4 : 3;
        uint8_t c = m68k_read8(CPU.a[src]++);
        byte(pc == 0x4938a ? 0 : 2, c);
        CPU.a[1] = m68k_read32(stream);
        m68k_write32(stream, add32(CPU.a[1], 1));
        m68k_write8(CPU.a[1], c);
        CPU.d[2] = sx8(m68k_read8(CPU.a[1]));
        flags_logic32(CPU.d[2]);
        return resume(78, pc + 36);
    }
    case 0x497ba: case 0x49858: case 0x49906:
        CPU.a[0] = m68k_read32(stream);
        m68k_write32(stream, add32(CPU.a[0], 1));
        if (pc == 0x49906) {
            m68k_write8(CPU.a[0], CPU.d[3]);
            CPU.d[2] = sx8(m68k_read8(CPU.a[0]));
            flags_logic32(CPU.d[2]);
            return resume(70, 0x49928);
        }
        CPU.d[2] = pc == 0x497ba ? ' ' : '0';
        m68k_write8(CPU.a[0], CPU.d[2]);
        flags_logic8(CPU.d[2]);
        return resume(62, pc + 26);
    case 0x4939a: case 0x49820: case 0x498b4: case 0x49914: {
        slot_long(stream);
        unsigned src = pc == 0x4939a ? 5 : pc == 0x49820 ? 4 : 3;
        word(2, pc == 0x49914 ? (uint8_t)CPU.d[3] : m68k_read8(CPU.a[src]++));
        push_word(CPU.d[2]);
        return call(pc == 0x49914 ? 66 : 70, 0x49a8c, pc + 16);
    }
    case 0x497c4: case 0x49862:
        slot_long(stream);
        push_word(pc == 0x497c4 ? ' ' : '0');
        return call(54, 0x49a8c, pc + 12);
    case 0x493aa: case 0x497d0: case 0x49830: case 0x4986e: case 0x498c4: case 0x49924:
        CPU.a[7] += 2;
        CPU.d[2] = CPU.d[0];
        flags_logic32(CPU.d[2]);
        return resume(20, pc + 4);
    case 0x493ae: case 0x497d4: case 0x49834: case 0x49872: case 0x498c8: case 0x49928:
        CPU.d[0] = UINT32_MAX;
        cmp32(CPU.d[2], CPU.d[0]);
        return resume(24, pc + (CPU.z ? 6 : pc >= 0x498c8 ? 8 : 10));
    case 0x493b4: case 0x497da: case 0x4983a: case 0x49878: case 0x498ce: case 0x4992e:
        return resume(10, END);
    case 0x493b8:
        add_count(1);
        return resume(38, NEXT);
    case 0x497a8: case 0x49846: case 0x49892:
        add_count(CPU.d[pc == 0x497a8 ? 5 : pc == 0x49846 ? 7 : 4]);
        return resume(30, pc == 0x497a8 ? 0x497de : pc == 0x49846 ? 0x4987c : 0x498d0);
    case 0x497de: return repeat_byte(5, 0x497ae);
    case 0x497e2: return high_word(5, 0x497ae);
    case 0x497f0:
        flags_logic32(m68k_read32(fp - PREFIX_LEN));
        return resume(26, CPU.z ? 0x49842 : 0x497f6);
    case 0x497f6:
        CPU.d[0] = m68k_read32(fp - PREFIX_LEN);
        add_count(CPU.d[0]);
        CPU.a[4] = fp - PREFIX;
        return resume(62, 0x4983e);
    case 0x4983e:
        flags_logic8(m68k_read8(CPU.a[4]));
        return resume(18, CPU.z ? 0x49842 : 0x49804);
    case 0x49842:
        flags_logic32(CPU.d[7]);
        return resume(14, CPU.z ? 0x4988e : 0x49846);
    case 0x4987c: return repeat_byte(7, 0x4984c);
    case 0x49880: return high_word(7, 0x4984c);
    case 0x4988e:
        flags_logic32(CPU.d[4]);
        return resume(14, CPU.z ? 0x498e2 : 0x49892);
    case 0x498d0: return repeat_byte(4, 0x49898);
    case 0x498d4: return high_word(4, 0x49898);
    case 0x498e2:
        flags_logic32(CPU.d[5]);
        return resume(14, cond_le() ? NEXT : 0x498e6);
    case 0x498e6:
        add_count(CPU.d[5]);
        CPU.z = !(CPU.d[3] & ZERO);
        return resume(38, CPU.z ? 0x498f4 : 0x498f0);
    case 0x498f0: case 0x498f4:
        CPU.d[2] = pc == 0x498f0 ? '0' : ' ';
        flags_logic32(CPU.d[2]);
        return resume(pc == 0x498f0 ? 18 : 8, 0x498f6);
    case 0x498f6:
        CPU.d[3] = CPU.d[2];
        flags_logic32(CPU.d[3]);
        return resume(14, 0x49930);
    case 0x49930: return repeat_byte(5, 0x498fa);
    case 0x49934: return high_word(5, 0x498fa);
    case 0x49942:
        flags_logic8(m68k_read8(CPU.a[5]));
        return resume(18, CPU.z ? 0x49948 : 0x49378);
    case 0x49948:
        result(m68k_read32(fp - COUNT));
        return resume(16, END);
    case 0x4994c:
        for (int i = 3; i <= 7; ++i) CPU.d[i] = m68k_read32(fp - 36 + 4*(i-3));
        for (int i = 2; i <= 5; ++i) CPU.a[i] = m68k_read32(fp - 16 + 4*(i-2));
        return leave_frame(112);
    default: abort();
    }
}

native_fn format_text_lookup(uint32_t pc) {
    if (pc >= 0x491a4 && pc <= 0x492e0) return to_buffer;
    if (pc < 0x4935c || pc > END) return NULL;
    if (pc >= 0x4937e && pc <= 0x493b8) return emit_field;
    if (pc < 0x494d2) return read_field;
    if (pc < 0x495f8) return conversion;
    if (pc < 0x49708) return fetch_value;
    if (pc < 0x497a8) return measure_field;
    return emit_field;
}
