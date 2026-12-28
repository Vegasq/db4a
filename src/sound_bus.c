/* 68000 side of the sound driver. BUSREQ is a word register, but
 * the acknowledgement tests bit 0 of its even byte. */
#include "unit_internal.h"

enum { BUSREQ = 0xa11100 };

static uint32_t arbitrate(void) {
    switch (m68k_cur_block) {
    case 0x150c:
        CPU.cycles += 20;
        flags_logic16(0x100);
        m68k_write16(BUSREQ, 0x100);
        return 0x1514;
    case 0x1514:
        CPU.cycles += 30;
        CPU.z = !(m68k_read8(BUSREQ) & 1);
        return CPU.z ? 0x151e : 0x1514;
    case 0x151e:
        return return_to_caller(16);
    case 0x1520:
        CPU.cycles += 36;
        flags_logic16(0);
        m68k_write16(BUSREQ, 0);
        return restore();
    default: abort();
    }
}

/* $14B0 asks the driver to stop fetching data before the 68k uses
 * the shared bus. If the driver is busy, grant it time before the next
 * attempt. $14EE clears the request. Both save the original mask. */
enum { HOLD = 0xa01b20, BUSY = HOLD + 1, RESET = 0xa11200 };

static uint32_t hold_driver(void) {
    switch (m68k_cur_block) {
    case 0x14b0:
        mask_interrupts();
        return resume(22, 0x14b6);
    case 0x14b6:
        CPU.cycles += 20;
        flags_logic16(0x100);
        m68k_write16(BUSREQ, 0x100);
        return 0x14be;
    case 0x14be:
        CPU.cycles += 30;
        CPU.z = !(m68k_read8(BUSREQ) & 1);
        return CPU.z ? 0x14c8 : 0x14be;
    case 0x14c8:
        CPU.cycles += 70;
        m68k_write8(HOLD, 1);
        byte(0, m68k_read8(BUSY));
        m68k_write16(BUSREQ, 0);
        flags_logic8(CPU.d[0]);
        return CPU.z ? 0x14ea : 0x14e2;
    case 0x14e2:
        result(68);
        return resume(8, 0x14e4);
    case 0x14e4:
        word(0, CPU.d[0] - 1);
        return resume(10, (uint16_t)CPU.d[0] == 0xffff ? 0x14e8 : 0x14e4);
    case 0x14e8:
        return resume(10, 0x14b6);
    case 0x14ee:
        mask_interrupts();
        return call(50, 0x150c, 0x14fa);
    case 0x14fa:
        CPU.cycles += 48;
        flags_logic8(0);
        m68k_write8(HOLD, 0);
        return call(0, 0x1520, 0x1508);
    case 0x14ea: case 0x1508:
        restore_sr();
        return return_to_caller(24);
    default: abort();
    }
}

/* $152A copies the guest's Z80 driver to its 8 KiB RAM. The caller
 * still holds BUSREQ on return and pulses RESET separately at $156E. */
static uint32_t load_driver(void) {
    switch (m68k_cur_block) {
    case 0x152a:
        CPU.cycles += 80;
        push_long(CPU.a[1]);
        mask_interrupts();
        flags_logic16(0x100);
        m68k_write16(RESET, 0x100);
        return call(0, 0x150c, 0x153e);
    case 0x153e:
        CPU.a[0] = 0x294e;
        CPU.d[0] = 0x41d8 - CPU.a[0];
        word(0, sub16(CPU.d[0], 1));
        CPU.a[1] = 0xa00000;
        return resume(80, 0x1556);
    case 0x1556: {
        CPU.cycles += 22;
        uint8_t value = m68k_read8(CPU.a[0]++);
        flags_logic8(value);
        m68k_write8(CPU.a[1]++, value);
        word(0, CPU.d[0] - 1);
        return (uint16_t)CPU.d[0] == 0xffff ? 0x155c : 0x1556;
    }
    case 0x155c:
        CPU.cycles += 36;
        m68k_write8(CPU.a[1]++, 0);
        cmp32(CPU.a[1], 0xa02000);
        return CPU.z ? 0x1568 : 0x155c;
    case 0x1568:
        restore_sr();
        CPU.a[1] = restore();
        return return_to_caller(36);
    case 0x156e:
        CPU.cycles += 50;
        mask_interrupts();
        m68k_write16(RESET, 0);
        result(15);
        return 0x157e;
    case 0x157e:
        CPU.d[0] = sub32(CPU.d[0], 1);
        return resume(26, CPU.z ? 0x1582 : 0x157e);
    case 0x1582:
        CPU.cycles += 64;
        m68k_write16(BUSREQ, 0);
        m68k_write16(RESET, 0x100);
        restore_sr();
        return restore();
    default: abort();
    }
}

/* $1596 takes its caller's return address off the stack, builds a
 * frame for the entire command, then puts the continuation back on
 * top. $15CC closes that frame. D1.w is the signed producer index. */
static void put_byte(uint8_t value) {
    m68k_write8(CPU.a[1] + sx16(CPU.d[1]), value);
    byte(1, add8(CPU.d[1], 1) & 63);
    flags_logic8(CPU.d[1]);
}

static uint32_t command_bus(void) {
    switch (m68k_cur_block) {
    case 0x1596:
        CPU.cycles += 156;
        CPU.a[0] = restore();
        save(CPU.a[6]);
        CPU.a[6] = CPU.a[7];
        save(CPU.a[1]);
        save(CPU.d[1]);
        CPU.a[7] -= 2;
        m68k_write16(CPU.a[7], get_sr());
        push_long(CPU.a[0]);
        CPU.a[0] = 0xa00036;
        CPU.a[1] = 0xa01b40;
        set_sr(get_sr() | 0x700);
        flags_logic16(0x100);
        m68k_write16(BUSREQ, 0x100);
        return 0x15bc;
    case 0x15bc:
        CPU.cycles += 30;
        CPU.z = !(m68k_read8(BUSREQ) & 1);
        return CPU.z ? 0x15c6 : 0x15bc;
    case 0x15c6:
        CPU.cycles += 28;
        move_word(1, sx8(m68k_read8(CPU.a[0])));
        return restore();
    case 0x15cc:
        CPU.cycles += 84;
        m68k_write16(BUSREQ, 0);
        restore_sr();
        CPU.d[1] = restore();
        CPU.a[1] = restore();
        CPU.a[7] = CPU.a[6];
        CPU.a[6] = restore();
        return restore();
    case 0x15de:
        CPU.cycles += 38;
        put_byte(0xff);
        return 0x15ea;
    case 0x15ea:
        CPU.cycles += 58;
        put_byte(CPU.d[0]);
        m68k_write8(CPU.a[0], CPU.d[1]);
        return restore();
    default: abort();
    }
}

/* $15F8 sends one byte, $1608 sends three low-byte first. The
 * command wrappers add the prefix FF and the required command ID. */
static uint32_t send_command(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x15f8: case 0x1608: case 0x1664: case 0x167a: case 0x16a6:
    case 0x1682: case 0x168a: case 0x1698: case 0x16b4: case 0x16bc:
    case 0x16c4: case 0x16e2: case 0x16ea: case 0x16f2: case 0x16fa:
    case 0x171e: case 0x1726: case 0x172e:
    case 0x175c: case 0x1788:
        return call(24, 0x1596, pc + 4);
    case 0x15fc: case 0x160c: case 0x166e:
        result(m68k_read32(CPU.a[6] + 8));
        return call(40, 0x15ea, pc + 8);
    case 0x1614: case 0x161a: case 0x1714:
        CPU.d[0] = asr32(CPU.d[0], 8);
        return call(40, 0x15ea, pc + 6);
    case 0x1604: case 0x1620: case 0x1676: case 0x16b0:
    case 0x1694: case 0x16a2: case 0x16de: case 0x171a: case 0x1758:
        return resume(16, 0x15cc);
    case 0x1668: case 0x167e: case 0x1686: case 0x16b8: case 0x16c0:
        result(pc == 0x1668 ? 0x10 : pc == 0x167e ? 0x12 :
               pc == 0x1686 ? 5 : pc == 0x16b8 ? 0x1c : 0x1d);
        return resume(pc == 0x1668 ? 8 : 18, 0x166a);
    case 0x166a:
        return call(24, 0x15de, 0x166e);
    case 0x168e: case 0x169c: case 0x16aa: case 0x16fe:
        result(pc == 0x168e ? 12 : pc == 0x169c ? 13 : pc == 0x16aa ? 22 : 5);
        return call(32, 0x15de, pc + 6);
    case 0x16c8:
        result(2);
        return resume(8, 0x16ca);
    case 0x16e6: case 0x16ee: case 0x16f6:
        result(pc == 0x16e6 ? 0 : pc == 0x16ee ? 1 : 20);
        return resume(18, 0x16ca);
    case 0x1722: case 0x172a: case 0x1732:
        result(pc == 0x1722 ? 6 : pc == 0x172a ? 7 : 14);
        return resume(18, 0x16ca);
    case 0x1760: case 0x178c:
        result(pc == 0x1760 ? 0x1b : 0x1a);
        return resume(18, 0x16ca);
    case 0x16ca: return call(24, 0x15de, 0x16ce);
    case 0x16ce: case 0x16d6: case 0x1704: case 0x170c:
        result(m68k_read32(CPU.a[6] + (pc == 0x16ce || pc == 0x1704 ? 8 : 12)));
        return call(40, 0x15ea, pc + 8);
    case 0x1736: return call(24, 0x1596, 0x173a);
    case 0x173a:
        result(0x17);
        return call(32, 0x15de, 0x1740);
    case 0x1740: case 0x1748: case 0x1750:
        result(m68k_read32(CPU.a[6] + 8 + (pc - 0x1740)/2));
        return call(40, 0x15ea, pc + 8);
    case 0x2ddbe: return resume(16, 0x16a6);
    case 0x2dc8c: return resume(16, 0x168a);
    case 0x2dc92: return resume(16, 0x1698);
    default: abort();
    }
}

/* The third word argument selects a byte of shared driver state. */
static uint32_t read_status(void) {
    switch (m68k_cur_block) {
    case 0x1766:
        CPU.cycles += 46;
        mask_interrupts();
        return call(0, 0x150c, 0x1770);
    case 0x1770:
        CPU.cycles += 54;
        CPU.a[0] = 0xa01b22;
        CPU.d[0] = m68k_read8(CPU.a[0] + m68k_read8(CPU.a[7] + 11));
        flags_logic8(CPU.d[0]);
        return 0x1780;
    case 0x1780: return call(24, 0x1520, 0x1784);
    case 0x1784:
        CPU.cycles += 24;
        restore_sr();
        return restore();
    default: abort();
    }
}

static uint32_t init_driver(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1624:
        save(CPU.a[6]);
        CPU.a[6] = CPU.a[7];
        return call(44, 0x152a, 0x162c);
    case 0x162c:
        return call(24, 0x156e, 0x1630);
    case 0x1630: case 0x1638:
        CPU.d[0] = pc == 0x1630 ? UINT32_MAX : 11;
        push_long(CPU.d[0]);
        return call(46, 0x15f8, pc + 8);
    case 0x1640: case 0x1648: case 0x1650: case 0x1658:
        push_long(m68k_read32(CPU.a[6] + 8 + (pc - 0x1640) / 2));
        return call(50, 0x1608, pc + 8);
    case 0x1660:
        CPU.a[7] = CPU.a[6];
        CPU.a[6] = restore();
        return return_to_caller(28);
    default: abort();
    }
}

native_fn sound_bus_lookup(uint32_t pc) {
    if (pc >= 0x14b0 && pc < 0x150c) return hold_driver;
    if (pc >= 0x150c && pc <= 0x1520) return arbitrate;
    if (pc >= 0x152a && pc <= 0x1582) return load_driver;
    if (pc >= 0x1596 && pc <= 0x15ea) return command_bus;
    if (pc >= 0x1624 && pc <= 0x1660) return init_driver;
    if ((pc >= 0x15f8 && pc <= 0x1760) || pc == 0x1788 || pc == 0x178c ||
        pc == 0x2ddbe || pc == 0x2dc8c || pc == 0x2dc92)
        return send_command;
    if (pc >= 0x1766 && pc <= 0x1784) return read_status;
    return NULL;
}
