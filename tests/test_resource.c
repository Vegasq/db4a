#include "unit_fixture.h"
#include "script.h"

enum { DIRECTORY = 0x52c2c, TEXT = 0x54455854, ORDR = 0x4f524452,
       DATA = 0x44415441, TEMP = 0xffc5b0 };

static void catalogue(void) {
    prepare();
    for (unsigned i = 0; i < 37; ++i) {
        uint32_t entry = DIRECTORY + 8*i;
        m68k_write32(SP + 4, m68k_read32(entry));
        assert(run(0x46a4) == m68k_read32(entry+4) && CPU.a[0] == CPU.d[0]);
        assert(run(0x16078) == i + 1);
    }
    assert(!m68k_read32(DIRECTORY + 8*37));
    m68k_write32(CTX, 0x78790000);
    m68k_write32(SP + 4, CTX);
    assert(!run(0x4a30));
    assert(!run(0x46a4) && !CPU.a[0]);
}

static void scripts(void) {
    static const struct {
        const char *name;
        uint32_t orders, data, callbacks;
        uint16_t order_words, data_words;
    } files[] = {
        { "BUILD", 0x4db3c, 0x4db6a, 0x6b998, 19, 502 },
        { "PLAYER", 0x4df6e, 0x4df88, 0, 9, 75 },
        { "TEAM", 0x4e036, 0x4e04a, 0xfece4, 6, 153 },
        { "UNIT", 0x4e194, 0x4e1d2, 0xfed20, 27, 2676 }
    };
    for (unsigned i = 0; i < 4; ++i) {
        prepare();
        const char *s = files[i].name;
        for (unsigned j = 0; s[j]; ++j) m68k_write8(CTX+j, s[j]);
        m68k_write32(SP + 4, CTX);
        m68k_write32(SP + 8, INFO);
        m68k_write32(SP + 12, files[i].callbacks);
        m68k_write32(SP + 16, i & 1);
        assert((uint16_t)run(0x16d30) == 2*(files[i].order_words + files[i].data_words));
        script_descriptor d = script_read_descriptor(INFO);
        assert(!d.text && d.data == files[i].data && d.order == files[i].orders);
        assert(d.order_words == files[i].order_words && d.data_words == files[i].data_words);
        assert(d.callbacks == files[i].callbacks && d.flag == !(i & 1));
        m68k_write32(SP + 4, TEMP);
        assert(run(0x4a30) == i + 1);
        m68k_write16(SP + 4, i + 1);
        m68k_write32(SP + 6, TEXT);
        assert(!run(0x4a6c));
        assert(run(0x46d8) == UINT32_MAX && CPU.a[0] == UINT32_MAX);
        m68k_write32(SP + 6, ORDR);
        assert(run(0x4a6c) == 2*files[i].order_words);
        m68k_write32(SP + 6, DATA);
        assert(run(0x46d8) == d.data && CPU.a[0] == d.data);
    }
}

static void absent(void) {
    prepare();
    assert(!run(0x16d68));
    m68k_write32(SP + 4, CTX);
    assert(!run(0x16d7e));
    m68k_write32(SP + 4, 0);
    m68k_write32(SP + 8, INFO);
    assert(!run(0x16d7e));
    m68k_write32(SP + 4, CTX);
    assert(!run(0x16d7e));

    /* No shipped script has TEXT or an odd length. Use RAM for the
     * chunk walk and exercise the conditional loader tails separately. */
    m68k_write32(CTX, TEXT);
    m68k_write32(CTX + 4, 5);
    m68k_write32(CTX + 14, DATA);
    m68k_write32(CTX + 18, 9);
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    CPU.d[1] = DATA;
    CPU.a[0] = CTX;
    uint32_t pc = 0x4a88;
    for (int i = 0; pc != BACK; ++i) {
        assert(i < 12);
        pc = unit_test_step(pc);
    }
    assert(CPU.d[0] == 10 && CPU.a[0] == CTX+22);
    CPU.a[7] = SP;
    CPU.a[3] = INFO;
    CPU.d[4] = 1;
    assert(unit_test_step(0x16dee) == 0x46d8);
    assert(m68k_read32(CPU.a[7]+6) == TEXT);
    CPU.a[7] += 4;
    CPU.a[0] = CTX + 8;
    assert(unit_test_step(0x16dfc) == 0x16e00 && m68k_read32(INFO) == CTX + 8);
    CPU.d[0] = 0;
    pc = unit_test_step(0x16e0e);
    assert(pc == 0x16e66);
    for (int i = 0; pc != 0x16e70; ++i) {
        assert(i < 12);
        pc = unit_test_step(pc);
    }
    assert(!m68k_read32(INFO) && !CPU.d[5]);
}

void script_resource_tests(void) {
    catalogue();
    scripts();
    absent();
}
