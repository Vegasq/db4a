/* VBlank transfer handlers. Preserve VDP control-word ordering, work RAM
 * scratch space and status polling in the cartridge's original blocks. */
#include "unit_internal.h"

enum {
    MODE = 0xffe00c, AUTO_INC = 0xffe00e, HEAD = 0xffe2aa, TAIL = 0xffe2ac,
    COMMAND = 0xffe2ae, CONTROL = 0xc00004, DATA = 0xc00000,
    SPRITES = 0xffffe428, TILES = 0xffbf04, FLAGS = 0xffbf0c
};

/* A VRAM command splits the address after bit 13. */
static uint32_t vram_write(uint16_t dest) {
    return 0x40000000u | ((uint32_t)(dest & 0x3fff) << 16) | (dest >> 14);
}

static void upload_source(uint32_t address) {
    uint32_t words = address >> 1;
    for (int reg = 0x9500; reg <= 0x9700; reg += 0x100) {
        word(1, reg | (uint8_t)words);
        m68k_write16(CONTROL, CPU.d[1]);
        words >>= 8;
    }
}

static void start_dma(uint16_t dest) {
    CPU.d[0] = vram_write(dest) | 0x80;
    save(CPU.d[0]);
    m68k_write16(CONTROL, CPU.d[0] >> 16);
    m68k_write16(CONTROL, CPU.d[0]);
    CPU.a[7] += 4;
    CPU.x = 0;
    flags_logic16(CPU.d[0]);
}

static uint32_t poll_status(uint32_t next) {
    CPU.cycles += 26;
    move_word(0, m68k_read16(CPU.a[1]));
    CPU.z = !(CPU.d[0] & 2);
    return CPU.z ? next : m68k_cur_block;
}

/* $6712 publishes all 80 hardware sprite entries, then the two scroll
 * pairs. Cursor tiles are latched for one refresh before transfer. */
static uint32_t publish_sprites(void) {
    uint32_t pc = m68k_cur_block;
    bool second = pc >= 0x685c;
    uint32_t flags = FLAGS + second;
    switch (pc) {
    /* Every eighth gameplay VBlank updates a 64-word pattern. */
    case 0x60c8: case 0x6d44:
        CPU.cycles += 308;
        CPU.a[1] = CONTROL;
        m68k_write16(CONTROL, m68k_read16(MODE) | 16);
        m68k_write16(CONTROL, 0x8f02);
        m68k_write16(CONTROL, 0x9340);
        m68k_write16(CONTROL, 0x9400);
        upload_source(CPU.a[0]);
        start_dma(0x57c0);
        return pc + 84;
    case 0x611c: case 0x6d98: return poll_status(pc + 8);
    case 0x6124: case 0x6da0: {
        CPU.cycles += 34;
        uint16_t mode = m68k_read16(MODE);
        m68k_write16(CPU.a[1], mode);
        flags_logic16(mode);
        return call(0, 0x14ee, pc + 8);
    }
    case 0x13144: return resume(20, 0x4500);
    case 0x4500: case 0x6712: return call(18, 0x14b0, pc + 4);
    case 0x4504: case 0x6716:
        CPU.cycles += 356;
        CPU.a[1] = CONTROL;
        m68k_write16(CONTROL, m68k_read16(MODE) | 16);
        m68k_write16(CONTROL, 0x8f02);
        m68k_write16(CONTROL, 0x9340);
        m68k_write16(CONTROL, 0x9401);
        CPU.a[0] = SPRITES;
        upload_source(SPRITES & 0xffffff);
        start_dma(m68k_read16(0xffe020));
        return pc == 0x4504 ? 0x4562 : 0x6774;
    case 0x4562: return poll_status(0x456a);
    case 0x4572: {
        CPU.cycles += 126;
        CPU.a[0] = SPRITES;
        CPU.x = 0;
        CPU.d[0] = vram_write(m68k_read16(0xffe020));
        m68k_write32(CPU.a[1], CPU.d[0]);
        uint16_t first = m68k_read16(SPRITES);
        m68k_write16(CPU.a[1] - 4, first);
        flags_logic16(first);
        return restore();
    }
    case 0x6774: return poll_status(0x677c);
    case 0x677c:
        CPU.cycles += 298;
        CPU.a[0] = SPRITES;
        m68k_write32(CPU.a[1], vram_write(m68k_read16(0xffe020)));
        m68k_write16(CPU.a[1] - 4, m68k_read16(SPRITES));
        CPU.d[1] = vram_write(m68k_read16(0xffe026));
        CPU.x = 0;
        m68k_write32(CPU.a[1], CPU.d[1]);
        m68k_write32(CPU.a[1] - 4, m68k_read32(0xffe3b6));
        m68k_write32(CPU.a[1], 0x40000010);
        m68k_write32(CPU.a[1] - 4, m68k_read32(0xffe3ba));
        result(m68k_read32(TILES));
        return CPU.z ? 0x685c : 0x67c6;
    case 0x67c6: case 0x6866:
        CPU.z = !(m68k_read8(flags) & 1);
        return resume(30, pc + (CPU.z ? 12 : 24));
    case 0x67d2: case 0x6872: {
        uint8_t old = m68k_read8(flags);
        CPU.z = !(old & 1);
        m68k_write8(flags, old | 1);
        return resume(34, second ? 0x6902 : 0x685c);
    }
    case 0x67de: case 0x687e:
        CPU.z = !(m68k_read8(flags) & 2);
        return resume(30, pc + (CPU.z ? 38 : 12));
    case 0x67ea: case 0x688a:
        m68k_write8(flags, m68k_read8(flags) & ~2);
        move_word(1, m68k_read16(second ? 0xffbf60 : 0xffbf18));
        return resume(52, pc + (CPU.z ? 26 : 18));
    case 0x67fc: case 0x689c: {
        CPU.a[0] = sx16(CPU.d[1]);
        uint8_t status = m68k_read8(CPU.a[0] + 7);
        m68k_write8(CPU.a[0] + 7, status & 127);
        CPU.z = !(status & 128);
        return resume(26, pc + 8);
    }
    case 0x6804: case 0x68a4:
        CPU.cycles += second ? 318 : 302;
        m68k_write16(CPU.a[1], 0x8f02);
        m68k_write16(CPU.a[1], 0x9380);
        m68k_write16(CPU.a[1], 0x9400);
        upload_source(CPU.d[0]);
        m68k_write32(TILES + 4 * second, 0);
        m68k_write8(flags, m68k_read8(flags) & ~1);
        if (second) m68k_write8(0xffbf7e, 0);
        start_dma(second ? 0xf880 : 0xf780);
        return second ? 0x68fa : 0x6854;
    case 0x6854: return poll_status(0x685c);
    case 0x685c:
        result(m68k_read32(TILES + 4));
        return resume(30, CPU.z ? 0x6902 : 0x6866);
    case 0x68fa: return poll_status(0x6902);
    case 0x456a: case 0x6902: {
        CPU.cycles += 34;
        uint16_t mode = m68k_read16(MODE);
        flags_logic16(mode);
        m68k_write16(CPU.a[1], mode);
        return call(0, 0x14ee, pc + 8);
    }
    case 0x690a: return return_to_caller(16);
    default: abort();
    }
}
/* With display enabled the queue gets $1188 bytes per refresh. Source
 * transfers count words, fill/copy count bytes. A partial entry remains
 * at the head with its source, destination and residual count updated. */
static uint32_t partial_transfer(uint32_t pc) {
    bool upload = pc == 0x8da;
    if (pc != 0x996)
        m68k_write32(CPU.a[0] + 2, add32(m68k_read32(CPU.a[0] + 2), CPU.d[7]));
    uint32_t dest = CPU.a[0] + 6;
    m68k_write16(dest, add16(m68k_read16(dest), CPU.d[7]));
    if (upload) {
        word(7, lsr16(CPU.d[7], 1));
        word(0, lsr16(CPU.d[0], 1));
    }
    m68k_write16(dest + 2, CPU.d[0]);
    flags_logic16(CPU.d[0]);
    byte(1, 0xff);
    if (upload) return resume(80, 0x8ec);
    return pc == 0x996 ? resume(32, 0x9a0) : resume(52, 0x9fa);
}

static void dma_length(void) {
    m68k_write16(CPU.a[5], CPU.a[2]);
    word(0, 0x9300 | (uint8_t)CPU.d[7]);
    m68k_write16(CPU.a[5], CPU.d[0]);
    word(7, 0x9400 | lsr16(CPU.d[7], 8));
    m68k_write16(CPU.a[5], CPU.d[7]);
}

static void dma_command(uint32_t code) {
    uint16_t dest = CPU.d[6];
    word(6, dest >> 14);
    CPU.d[0] = ((uint32_t)(dest & 0x3fff) << 16) | (uint16_t)CPU.d[6] | code;
    flags_logic32(CPU.d[0]);
}

static uint32_t consume_queue(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x82e: return call(28, 0x14b0, 0x834);
    case 0x834:
        CPU.d[1] = CPU.d[2] = CPU.d[7] = 0;
        CPU.a[1] = 0xffffe02a;
        word(0, m68k_read16(MODE) | 16);
        CPU.a[2] = sx16(CPU.d[0]);
        CPU.a[3] = 0x1188;
        move_word(3, m68k_read16(HEAD));
        return resume(88, 0x850);
    case 0x850:
        cmp16(CPU.d[3], m68k_read16(TAIL));
        return resume(22, CPU.z ? 0x89a : 0x856);
    case 0x856:
        CPU.cycles += 142;
        CPU.a[0] = CPU.a[1] + sx16(CPU.d[3]);
        word(4, m68k_read16(CPU.a[0]));
        CPU.d[5] = m68k_read32(CPU.a[0] + 2);
        word(6, m68k_read16(CPU.a[0] + 6));
        word(7, m68k_read16(CPU.a[0] + 8));
        word(0, 0x8f00 | (uint8_t)CPU.d[4]);
        m68k_write16(CPU.a[5], CPU.d[0]);
        word(4, lsr16(CPU.d[4] & 0xff00, 6));
        CPU.a[4] = m68k_read32(0x8ac + sx16(CPU.d[4]));
        return CPU.a[4];
    case 0x87c: case 0x952:
        CPU.cycles += 30;
        move_word(0, m68k_read16(CPU.a[5]) & 2);
        return CPU.z ? pc + 8 : pc;
    case 0x884:
        flags_logic8(CPU.d[1]);
        return resume(14, CPU.z ? 0x888 : 0x89a);
    case 0x888:
        word(3, add16(CPU.d[3], 10));
        cmp16(CPU.d[3], 640);
        return resume(34, cond_lt() ? 0x894 : 0x892);
    case 0x892:
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(8, 0x894);
    case 0x894:
        m68k_write16(HEAD, CPU.d[3]);
        flags_logic16(CPU.d[3]);
        return resume(22, 0x850);
    case 0x89a: {
        CPU.cycles += 64;
        m68k_write16(HEAD, CPU.d[3]);
        m68k_write16(CPU.a[5], m68k_read16(MODE));
        uint16_t increment = m68k_read16(AUTO_INC);
        m68k_write16(CPU.a[5], increment);
        flags_logic16(increment);
        return 0x14ee;
    }
    case 0x8c0: case 0x97e: case 0x9d4:
        CPU.z = !(m68k_read8(MODE + 1) & 64);
        if (!CPU.z) return resume(26, pc + 8);
        return resume(26, pc == 0x8c0 ? 0x8ec : pc == 0x97e ? 0x9a0 : 0x9fa);
    case 0x8c8: case 0x986: case 0x9dc:
        if (pc == 0x8c8) word(2, add16(CPU.d[2], CPU.d[7]));
        word(2, add16(CPU.d[2], CPU.d[7]));
        cmp16(CPU.d[2], CPU.a[3]);
        if (pc == 0x8c8) return resume(22, cond_ls() ? 0x8ec : 0x8d0);
        if (pc == 0x986) return resume(18, cond_ls() ? 0x9a0 : 0x98c);
        return resume(18, cond_ls() ? 0x9fa : 0x9e2);
    case 0x8d0: case 0x98c: case 0x9e2:
        word(0, sub16(CPU.d[2], CPU.a[3]));
        if (pc == 0x8d0) word(7, add16(CPU.d[7], CPU.d[7]));
        word(7, sub16(CPU.d[7], CPU.d[0]));
        return resume(pc == 0x8d0 ? 26 : 22, CPU.z ? 0x89a : pc + 10);
    case 0x8da: case 0x996: case 0x9ec:
        return partial_transfer(pc);
    case 0x8ec:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.z ? 0x8f2 : 0x8fc);
    case 0x8f2:
        CPU.a[4] = CPU.d[5] &= 0xfffffe;
        push_word(CPU.d[6]);
        return resume(38, 0x8fc);
    case 0x8fc:
        CPU.cycles += 302;
        dma_length();
        CPU.d[5] >>= 1;
        m68k_write16(CPU.a[5], 0x9500 | (uint8_t)CPU.d[5]);
        CPU.d[5] >>= 8;
        m68k_write16(CPU.a[5], 0x9600 | (uint8_t)CPU.d[5]);
        word(5, lsr16(CPU.d[5], 8));
        m68k_write16(CPU.a[5], 0x9700 | (uint8_t)CPU.d[5]);
        dma_command(m68k_read32(0x972 + sx16(CPU.d[4])));
        m68k_write32(COMMAND, CPU.d[0]);
        m68k_write16(CPU.a[5], CPU.d[0] >> 16);
        m68k_write16(CPU.a[5], CPU.d[0]);
        flags_logic16(CPU.d[4]);
        return CPU.z ? 0x952 : 0x87c;
    case 0x95a: { /* VRAM uploads repeat the first source word explicitly. */
        CPU.cycles += 100;
        CPU.d[0] = vram_write(m68k_read16(CPU.a[7]));
        CPU.a[7] += 2;
        CPU.x = 0;
        m68k_write32(CPU.a[5], CPU.d[0]);
        uint16_t first = m68k_read16(CPU.a[4]);
        flags_logic16(first);
        m68k_write16(CPU.a[5] - 4, first);
        return 0x884;
    }
    case 0x9a0:
        CPU.cycles += 178;
        dma_length();
        m68k_write16(CPU.a[5], 0x9780);
        dma_command(0x40000080);
        m68k_write32(CPU.a[5], CPU.d[0]);
        flags_logic16(CPU.d[5]);
        m68k_write16(CPU.a[6], CPU.d[5]);
        return 0x87c;
    case 0x9fa:
        CPU.cycles += 128;
        dma_length();
        word(0, 0x9500 | (uint8_t)CPU.d[5]);
        m68k_write16(CPU.a[5], CPU.d[0]);
        word(5, 0x9600 | lsr16(CPU.d[5], 8));
        m68k_write16(CPU.a[5], CPU.d[5]);
        m68k_write16(CPU.a[5], 0x97c0);
        flags_logic16(0x97c0);
        return 0xa20;
    case 0xa20:
        CPU.cycles += 96;
        dma_command(0xc0);
        m68k_write32(CPU.a[5], CPU.d[0]);
        return 0x87c;
    default: abort();
    }
}

native_fn dma_lookup(uint32_t pc) {
    if ((pc >= 0x60c8 && pc <= 0x6124) || (pc >= 0x6d44 && pc <= 0x6da0))
        return publish_sprites;
    if (pc == 0x13144 || (pc >= 0x4500 && pc <= 0x4572)) return publish_sprites;
    if (pc >= 0x82e && pc <= 0xa20) return consume_queue;
    if (pc >= 0x6712 && pc <= 0x690a) return publish_sprites;
    return NULL;
}
