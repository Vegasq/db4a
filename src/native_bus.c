/* Compare accesses at the 68000 bus boundary. The hardware sees only
 * the reference block. Its read results drive the speculative execution.
 * Record work RAM and status-register writes too: a DMA command must
 * see the same RAM contents and interrupt mask at the same cycle. */
#include "native_bus.h"
#include "hal.h"
#include "m68k.h"
#include <stdio.h>
#include <stdlib.h>

/* Explicit opt-in. Other native replacements continue to fail on
 * speculative device access, even in an otherwise successful check. */
bool native_bus_block(uint32_t pc) {
    switch (pc) {
    case 0x1766: case 0x1770: case 0x1784:
    case 0x472a: case 0x473e: case 0x4748:
    case 0xa4e: case 0xafe: case 0xb36: case 0xb48:
    case 0xb8e: case 0xbc6: case 0xbd8:
    case 0x5bce: case 0x5c1c: case 0x5d0e: case 0x5d5c:
    case 0x1fe94: case 0x1ff16: case 0x22040:
    case 0x1e36:
    case 0x72be: case 0x7308: case 0x73a8: case 0x73f2:
    case 0x7b20: case 0x7b6a: case 0x7bec: case 0x7c36:
    case 0x4f14: case 0x7d00: case 0x7d66: case 0x7e04:
    case 0x2208a: case 0x220d2: case 0x2212e: case 0x22250: /* options */
    case 0x8eec: case 0x90f0: case 0x910e: case 0x913e: /* starport */
    case 0x13120: case 0x13134: case 0x131a4: case 0x131b6: /* tutorial */
    case 0x131c0: case 0x131d0: case 0x429ae: case 0x429c0:
    case 0x429e4: case 0x429f6: case 0x41a78: case 0x41a88:
    case 0x41aaa: case 0x41aba:
    case 0x4208: case 0x42c4: case 0x1ff9e: /* title */
    case 0x17d58: case 0x17d88: case 0x17d8e:
    case 0x26d38: case 0x26d64: case 0x26d84: case 0x26d9c: /* mission statistics */
    case 0x26da6: case 0x26dae: case 0x26dd2: case 0x26de2:
    case 0x26dea: case 0x26e14: case 0x26e1e:
    case 0x27034: case 0x2707a: case 0x270c6:
    case 0x2711c: case 0x27142: case 0x2714c: case 0x2716c: case 0x27180:
    case 0x271a6: case 0x271de: case 0x2731a:
    case 0x8190: case 0x83e6: case 0x8404: case 0x8434:  /* offer details */
    case 0x7ef8: case 0x7f00: case 0x7f0e:  /* catalog miniature */
    case 0x2006e: case 0x2009e: case 0x200a4:
    case 0x117d2: case 0x117e6: case 0x1180c: case 0x11856: /* campaign end */
    case 0x11870: case 0x118b4: case 0x1fe14:
    case 0x200f6: case 0x2010e: case 0x2011c: case 0x20134:
    case 0x5ae0: case 0x5b06: case 0x5b28: case 0x5b2e: /* plane clear */
    case 0x5b48: case 0x5b4e:
    case 0x48c8: case 0x491e:                        /* house picker */
    case 0x261f4: case 0x26214: case 0x26220: case 0x2623c: /* territory zoom */
    case 0x26248: case 0x26280: case 0x26298: case 0x262b6: case 0x262ea:
    case 0x26316: case 0x26328: case 0x26338: case 0x26350: case 0x26364:
    case 0x2643c: case 0x26454: case 0x2649a:
    case 0x259d4: case 0x25a14: case 0x25afe: case 0x25b5c: /* briefing */
    case 0x25b76: case 0x25b82: case 0x25b90: case 0x25b9e:
    case 0x25d5a: case 0x25d78: case 0x25d86: case 0x25dae: case 0x25dd2:
    case 0x25de0: case 0x25e02: case 0x25e0c: case 0x25e1c: case 0x25e3a:
    case 0x25e44: case 0x25e5e:
    case 0x2603a: case 0x264d8:
    case 0x23fbe: case 0x23fd0: case 0x23fe8: case 0x2400a: /* territory map */
    case 0x24022: case 0x24036: case 0x24440: case 0x24466: case 0x2449c:
    case 0x24916: case 0x24938: case 0x24942:
    case 0x2572c: case 0x25744: case 0x257b0: case 0x257c8:
    case 0xc7e58: case 0xc7e70: case 0xc7e82:          /* window plane */
    case 0x200: case 0x208: case 0x210: case 0x226: case 0x22e: /* reset */
    case 0x238: case 0x242: case 0x24a: case 0x250: case 0x256:
    case 0x262: case 0x268: case 0x26e: case 0x272: case 0x27a:
    case 0x282: case 0x2fa: case 0xd6a: case 0xd84: case 0x17a4:
    case 0x17b2: case 0x17e4: case 0x41dc:
    case 0x263e: case 0x2662: case 0x266a: case 0x26ba: /* region */
    case 0x27e2: case 0x27fc: case 0x2806: case 0x2822:
    case 0x282a: case 0x2836: case 0x2840: case 0x284e: case 0x2860:
    case 0x2928: case 0x2948: case 0x294c:             /* ROM sum */
    case 0x630: case 0x650: case 0x65a: case 0xa9a:  /* palette reads and fade */
    case 0x41c: case 0x42c: case 0x434: case 0x452: case 0x458:
    case 0x4e8: case 0x4fe: case 0x506: case 0x522: case 0x52a:
    case 0x536: case 0x546: case 0x54e: case 0x56e: case 0x574:
    case 0xfa2: case 0x4320: case 0x4330: case 0x4342: case 0x4352:
    case 0x43b2: case 0x4430: case 0x4448: case 0x4466: case 0x4484:
    case 0x44a2: case 0x44c0: case 0x44f0: case 0x44f8:
    case 0x4612: case 0x4792:                        /* VBlank handler */
    case 0x856: case 0x87c: case 0x89a: case 0x8fc:   /* transfer queue */
    case 0x952: case 0x95a: case 0x9a0: case 0x9fa: case 0xa20:
    case 0x6716: case 0x6774: case 0x677c: case 0x6804: /* VBlank uploads */
    case 0x60c8: case 0x611c: case 0x6124: case 0x6d44: case 0x6d98: case 0x6da0:
    case 0x6854: case 0x68a4: case 0x68fa: case 0x6902:
    case 0x47d8: case 0x47e0: case 0x47f8:           /* GETC, PUTC and UNIT diagnostics */
    case 0x4c96: case 0x4cc8: case 0x4d20:          /* input and VBlank handoff */
    case 0xee2: case 0xf00: case 0xf0a:             /* controller request */
    case 0xf78: case 0x4504: case 0x4562: case 0x456a: case 0x4572:
    case 0x17b68: case 0x17b90: case 0x17ba0: case 0x17bc6: /* scroll */
    case 0x2472c: case 0x2474e: case 0x24784: case 0x247e8: case 0x247f4:
    case 0x24812: case 0x2482a: case 0x2484c: case 0x2489c: case 0x24900: case 0x2490c:
    case 0x5064:                                     /* radar line */
    case 0xb4a4: case 0xb512:                        /* building flag */
    case 0x5f9a: case 0x6014: case 0x6020: case 0x606e:  /* redraw one cell */
    case 0x7468: case 0x74a2: case 0x74d0: case 0x7504:   /* columns */
    case 0x7556: case 0x757c:
    case 0x75b0: case 0x75f0: case 0x761c: case 0x764e:   /* rows */
    case 0x76a6: case 0x76ca: case 0x79bc:
    case 0x14b6: case 0x14be: case 0x14c8: case 0x14fa: /* Z80 handshake */
    case 0x150c: case 0x1514: case 0x1520:
    case 0x152a: case 0x1556: case 0x155c: case 0x156e: case 0x1582: /* upload and reset */
    case 0x1596: case 0x15bc: case 0x15c6: case 0x15cc: /* command ring */
    case 0x15de: case 0x15ea:
        return true;
    default:
        return false;
    }
}

struct event {
    uint64_t cycle;
    uint32_t address;
    uint16_t value, control;
    enum bus_event op;
};

/* Only one block is live at a time. Fail on overflow so a truncated
 * recording can never be mistaken for a successful comparison. */
static struct event events[256];
static unsigned count, cursor;
static bool failed;
enum trace_mode native_bus_mode;

void native_bus_begin(void) {
    if (native_bus_mode != BUS_OFF) abort();
    count = cursor = 0;
    failed = false;
    native_bus_mode = BUS_CAPTURE;
}

void native_bus_replay(void) {
    if (native_bus_mode != BUS_CAPTURE) abort();
    native_bus_mode = BUS_REPLAY;
}

uint16_t native_bus_event(enum bus_event op, uint32_t address, uint16_t value) {
    uint16_t control = get_sr() & 0xff00;
    if (native_bus_mode == BUS_CAPTURE) {
        if (count == sizeof events / sizeof *events) {
            fprintf(stderr, "[native] %06X bus capture overflow\n", m68k_cur_block);
            abort();
        }
        events[count++] = (struct event){CPU.cycles, address, value, control, op};
        return value;
    }
    if (native_bus_mode != BUS_REPLAY) abort();
    if (cursor >= count) {
        if (!failed) fprintf(stderr, "[native] %06X extra bus access at %06X\n", m68k_cur_block, address);
        failed = true;
        return 0;
    }
    const struct event *ref = &events[cursor++];
    if (ref->op != op || ref->address != address || ref->cycle != CPU.cycles ||
        ref->control != control || (op != READ_BYTE && op != READ_WORD && ref->value != value)) {
        if (!failed)
            fprintf(stderr, "[native] %06X bus event %u differs "
                    "(kind/address/value/control/cycle C=%u/%06X/%04X/%04X/%llu "
                    "ROM=%u/%06X/%04X/%04X/%llu)\n", m68k_cur_block, cursor, op, address,
                    value, control, (unsigned long long)CPU.cycles, ref->op, ref->address,
                    ref->value, ref->control, (unsigned long long)ref->cycle);
        failed = true;
    }
    return ref->value;
}

bool native_bus_end(void) {
    if (native_bus_mode != BUS_REPLAY) abort();
    native_bus_mode = BUS_OFF;
    if (cursor != count) {
        if (!failed) fprintf(stderr, "[native] %06X missing %u bus events\n", m68k_cur_block, count - cursor);
        failed = true;
    }
    return !failed;
}
