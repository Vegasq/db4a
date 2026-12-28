/* Internal API for the single-block hardware equivalence test.
 * The reference pass is the sole owner of real device effects. */
#ifndef DB4A_NATIVE_BUS_H
#define DB4A_NATIVE_BUS_H
#include <stdbool.h>
#include <stdint.h>

enum bus_event { READ_BYTE, READ_WORD, WRITE_BYTE, WRITE_WORD, RAM_BYTE, RAM_WORD, WRITE_SR, ILLEGAL };
enum trace_mode { BUS_OFF, BUS_CAPTURE, BUS_REPLAY };
extern enum trace_mode native_bus_mode;

/* While armed, capture each page on the first write by either pass.
 * 64 pages span the entire RAM. Writable views mark all pages. */
enum { CHECK_PAGE = 1024 };
extern uint8_t *native_ram_checkpoint;
extern uint64_t native_ram_pages;

bool native_bus_block(uint32_t pc);
void native_bus_begin(void);
void native_bus_replay(void);
uint16_t native_bus_event(enum bus_event op, uint32_t address, uint16_t value);
bool native_bus_end(void);
#endif
