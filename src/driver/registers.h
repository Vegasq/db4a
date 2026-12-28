/* Register operations used by this cartridge. The driver has to yield
 * between consecutive writes. A VBlank may arrive after any instruction.
 * Match the current z80_step accounting, including its refresh behavior. */
static inline unsigned finish(uint16_t next, unsigned ticks) {
    Z80.pc = next;
    Z80.cycles += ticks;
    return ticks;
}

static inline void refresh(unsigned n) {
    Z80.r = (Z80.r & 128) | ((Z80.r + n) & 127);
}

static inline unsigned step(uint16_t next, unsigned ticks) {
    refresh(1);
    return finish(next, ticks);
}

static inline unsigned indexed(uint16_t next, unsigned ticks) {
    refresh(2);
    return finish(next, ticks);
}

static inline uint16_t af(void) { return (Z80.a << 8) | Z80.f; }
static inline uint16_t bc(void) { return (Z80.b << 8) | Z80.c; }
static inline uint16_t de(void) { return (Z80.d << 8) | Z80.e; }
static inline uint16_t hl(void) { return (Z80.h << 8) | Z80.l; }
static inline void set_af(uint16_t v) { Z80.a = v >> 8; Z80.f = v; }
static inline void set_bc(uint16_t v) { Z80.b = v >> 8; Z80.c = v; }
static inline void set_de(uint16_t v) { Z80.d = v >> 8; Z80.e = v; }
static inline void set_hl(uint16_t v) { Z80.h = v >> 8; Z80.l = v; }

static inline uint16_t read16(uint16_t addr) {
    uint8_t lo = read8(addr);
    return lo | (read8(addr+1) << 8);
}

static inline void write16(uint16_t addr, uint16_t v) {
    write8(addr, v);
    write8(addr+1, v >> 8);
}

/* The current reference performs both the (HL) operand read using the
 * selected index and an explicit indexed CB read. Preserve the two bus
 * observations in the parity path, including reads of YM status. */
static inline uint8_t indexed_bit_byte(uint16_t addr) {
    (void)read8(addr);
    return read8(addr);
}

static inline void push(uint16_t v) {
    write8(--Z80.sp, v >> 8);
    write8(--Z80.sp, v);
}

static inline uint16_t pop(void) {
    uint16_t value = read16(Z80.sp);
    Z80.sp += 2;
    return value;
}

static inline unsigned call(uint16_t target, uint16_t back) {
    push(back);
    return step(target, 17);
}

static inline unsigned ret(void) { return step(pop(), 10); }

static inline unsigned ret_if(bool test, uint16_t next) {
    return test ? step(pop(), 11) : step(next, 5);
}

static inline unsigned branch(bool test, uint16_t yes, uint16_t no) {
    return test ? step(yes, 12) : step(no, 7);
}

static inline unsigned loop(uint16_t target, uint16_t next) {
    return --Z80.b ? step(target, 13) : step(next, 8);
}

static inline void exchange(uint8_t *a, uint8_t *b) {
    uint8_t tmp = *a;
    *a = *b;
    *b = tmp;
}

static inline void swap_af(void) {
    exchange(&Z80.a, &Z80.a_);
    exchange(&Z80.f, &Z80.f_);
}

static inline void swap_pairs(void) {
    exchange(&Z80.b, &Z80.b_);
    exchange(&Z80.c, &Z80.c_);
    exchange(&Z80.d, &Z80.d_);
    exchange(&Z80.e, &Z80.e_);
    exchange(&Z80.h, &Z80.h_);
    exchange(&Z80.l, &Z80.l_);
}

static inline bool zero(void) { return (Z80.f & ZF_Z) != 0; }
static inline bool carry(void) { return (Z80.f & ZF_C) != 0; }
static inline bool negative(void) { return (Z80.f & ZF_S) != 0; }

static inline unsigned xy(uint8_t v) { return v & (ZF_X | ZF_Y); }
static inline unsigned sz(uint8_t v) { return v == 0 ? ZF_Z : v & ZF_S; }
static inline unsigned parity_flag(uint8_t v) {
    v ^= v >> 4;
    return (0x9669 >> (v & 15)) & 1 ? ZF_P : 0;
}

static inline void logic(uint8_t v, unsigned extra) {
    Z80.a = v;
    Z80.f = sz(v) | xy(v) | parity_flag(v) | extra;
}

static inline void test_bit(uint8_t v, unsigned bit, bool in_memory) {
    uint8_t value = v & (1u << bit);
    Z80.f = (Z80.f & ZF_C) | ZF_H | (in_memory ? 0 : xy(v))
          | (value ? value & ZF_S : ZF_Z | ZF_P);
}

static inline uint8_t inc(uint8_t v) {
    uint8_t n = v + 1;
    Z80.f = sz(n) | xy(n) | (v == 127 ? ZF_P : 0)
          | ((v & 15) == 15 ? ZF_H : 0) | (Z80.f & ZF_C);
    return n;
}

static inline uint8_t dec(uint8_t v) {
    uint8_t n = v - 1;
    Z80.f = sz(n) | xy(n) | ZF_N | (v == 128 ? ZF_P : 0)
          | ((v & 15) == 0 ? ZF_H : 0) | (Z80.f & ZF_C);
    return n;
}

static inline void add(uint8_t v, unsigned c) {
    unsigned a = Z80.a, sum = a + v + c;
    uint8_t n = sum;
    Z80.f = sz(n) | xy(n) | (sum >> 8)
          | ((a & 15) + (v & 15) + c > 15 ? ZF_H : 0)
          | ((~(a ^ v) & (a ^ n) & 128) ? ZF_P : 0);
    Z80.a = n;
}

static inline void subtract(uint8_t v, unsigned c, bool compare) {
    unsigned a = Z80.a;
    uint8_t n = a - v - c;
    Z80.f = sz(n) | xy(compare ? v : n) | ZF_N | (a < v + c)
          | ((a & 15) < (v & 15) + c ? ZF_H : 0)
          | (((a ^ v) & (a ^ n) & 128) ? ZF_P : 0);
    if (!compare) Z80.a = n;
}

static inline void cmp(uint8_t v) { subtract(v, 0, true); }

static inline void negate(void) {
    uint8_t v = Z80.a;
    Z80.a = 0;
    subtract(v, 0, false);
}

static inline void complement(void) {
    Z80.a = ~Z80.a;
    Z80.f = (Z80.f & (ZF_S | ZF_Z | ZF_P | ZF_C)) | xy(Z80.a) | ZF_H | ZF_N;
}

static inline uint16_t add_pair(uint16_t a, uint16_t b) {
    unsigned r = a + b;
    Z80.f = (Z80.f & (ZF_S | ZF_Z | ZF_P)) | xy(r >> 8) | (r >> 16)
          | ((a & 4095) + (b & 4095) > 4095 ? ZF_H : 0);
    return r;
}

static inline void subtract_pair(uint16_t b) {
    unsigned a = hl(), c = carry();
    uint16_t r = a - b - c;
    Z80.f = (r ? (r >> 8) & ZF_S : ZF_Z) | xy(r >> 8) | ZF_N | (a < b+c)
          | ((a & 4095) < (b & 4095) + c ? ZF_H : 0)
          | (((a ^ b) & (a ^ r) & 0x8000) ? ZF_P : 0);
    set_hl(r);
}

static inline void set_carry(void) {
    Z80.f = (Z80.f & (ZF_S | ZF_Z | ZF_P)) | xy(Z80.a) | ZF_C;
}

static inline void invert_carry(void) {
    Z80.f = (Z80.f & (ZF_S | ZF_Z | ZF_P)) | xy(Z80.a) | (carry() ? ZF_H : ZF_C);
}

static inline uint8_t shifted(uint8_t n, unsigned c, bool accumulator) {
    unsigned flags = accumulator ? Z80.f & (ZF_S | ZF_Z | ZF_P) : sz(n) | parity_flag(n);
    Z80.f = flags | xy(n) | c;
    return n;
}

static inline uint8_t left(uint8_t v, unsigned in, bool accumulator) {
    return shifted((v << 1) | in, v >> 7, accumulator);
}

static inline uint8_t right(uint8_t v, unsigned in, bool accumulator) {
    return shifted((v >> 1) | (in << 7), v & 1, accumulator);
}

/* One iteration of a forward copy. The caller may stop at each byte. */
static unsigned block_copy(uint16_t next) {
    uint8_t v = read8(hl());
    write8(de(), v);
    set_de(de()+1);
    set_hl(hl()+1);
    set_bc(bc()-1);
    unsigned sum = Z80.a + v;
    Z80.f = (Z80.f & (ZF_S | ZF_Z | ZF_C)) | (bc() ? ZF_P : 0)
          | ((sum & 2) << 4) | (sum & ZF_X);
    return bc() ? step(Z80.pc, 25) : step(next, 20);
}
