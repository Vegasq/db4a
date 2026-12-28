/* Entry addresses and shared RAM cells used by the European driver. */
enum {
    RESET_AND_TICK = 0x0000,
    CONSUME_TICK = 0x0041,
    PSG_ENVELOPES = 0x0066,
    DEQUEUE = 0x01d1,
    BANKED_COPY = 0x01f9,
    BANK_AND_TRANSFER = 0x023d,
    SERVICE_DAC = 0x02b7,
    REFILL_DAC = 0x0302,
    INITIAL_REFILL = 0x0310,
    NEXT_BYTE = 0x03ef,
    ADVANCE_TRACKS = 0x0458,
    TRACK_EVENT = 0x04b4,
    AGE_VOICES = 0x0806,
    AGE_LIST = 0x0828,
    SELECT_TRACK = 0x08a5,
    SOUND_LOOP = 0x08c3,
    POLL = 0x08f7,
    HANDLE_COMMAND = 0x0950,
    TRACK_FLAGS = 0x0ab1,
    LOAD_TRACKS = 0x0bdf,
    FIND_TRACKS = 0x0ca0,
    SILENCE_VOICES = 0x0cfb,
    SCALE_AND_ASSIGN = 0x0e1d,
    ADVANCE_MODULATION = 0x0eca,
    APPLY_MODULATION = 0x0fc8,
    ADJUST_PITCH = 0x10aa,
    MULTIPLY = 0x1153,
    MULTIPLY_ZERO = 0x115b,
    START_VOICE = 0x1208,
    CONFIGURE_FM = 0x1431,
    FM_PARAMETERS = 0x15d2,
    SET_DURATION = 0x165b,
    STOP_VOICE = 0x16a0,
    SAMPLE_MODE = 0x1714,
    LOAD_PATCH = 0x172a,
    COPY_PATCH = 0x1739,
    REFRESH_PATCHES = 0x176a,
    CHOOSE_VOICE = 0x17e2,
    CHECK_VOICE = 0x1845,
    LOOKUP_VOICE = 0x185c,
};

enum {
    QUEUE_IN = 0x0036,
    QUEUE_OUT = 0x0037,
    IRQ_SP = 0x003e,
    IRQ_PENDING = 0x003f,
    VBLANK_TICKS = 0x0040,
    SOURCE_LOW = 0x01f7,
    SOURCE_HIGH = 0x01f8,
    SAVED_ENTRY = 0x02b3,
    SAVED_JUMP = 0x02b4,
    SAVED_DECODER = 0x02b5,
    DAC_ENTRY = 0x02b7,
    DAC_JUMP = 0x02b8,
    DECODER = 0x02c4,
    DAC_EXIT = 0x02cf,
    FILL_HALF = 0x02fb,
    SAMPLE_LOW = 0x02fc,
    SAMPLE_HIGH = 0x02fe,
    SAMPLE_LEFT = 0x02ff,
    REFILL_SIZE = 0x0301,
    REFILL_ENTRY = 0x0302,
    CACHE_POINTER = 0x0454,
    PATCH_POINTER = 0x0456,
    TEMPO_INCREMENT = 0x08be,
    CLOCK_PHASE = 0x08c0,
    TEMPO_TICKS = 0x08c1,
    ACTIVE_CLOCKS = 0x08c2,
    MOD_SLOTS = 0x0ead,
    MOD_CHANGED = 0x0f77,
    MOD_VALUES = 0x0f78,
    SAMPLE_FLAGS = 0x1423,
    OPERATOR_LEVEL = 0x15fb,
    OPERATOR_VALUE = 0x1618,
    FM_VOICES = 0x1795,
    PSG_VOICES = 0x17c0,
    LAST_VOICE_LIST = 0x17d6,
    PATCHES = 0x188a,
    BUS_HOLD = 0x1b20,
    STATUS_BASE = 0x1b22,
    QUEUE_BASE = 0x1b40,
    TRACKS = 0x1b80,
    TRACK_CACHE = 0x1d80,
    YM_ADDRESS = 0x4000,
    YM_DATA = 0x4001,
    BANK_PORT = 0x6000,
    PSG_PORT = 0x7f11,
};

#include "startup.h"
#include "psg.h"
#include "bank.h"
#include "samples.h"
#include "sequence.h"
#include "voices.h"
#include "commands.h"
#include "tracks.h"
#include "modulation.h"
#include "trigger.h"
#include "fm.h"
#include "patches.h"

static unsigned driver(void) {
    if (Z80.pc < 0x0066) return reset_and_tick();
    if (Z80.pc < 0x01d1) return psg_envelopes();
    if (Z80.pc < 0x01f9) return dequeue();
    if (Z80.pc < 0x023d) return banked_copy();
    if (Z80.pc < 0x02b7) return bank_and_transfer();
    if (Z80.pc < 0x0302) return service_dac();
    if (Z80.pc < 0x03ef) return refill_dac();
    if (Z80.pc < 0x0458) return next_byte();
    if (Z80.pc < 0x04b4) return advance_tracks();
    if (Z80.pc < 0x0806) return track_event();
    if (Z80.pc < 0x08a5) return age_voices();
    if (Z80.pc < 0x08c3) return select_track();
    if (Z80.pc < 0x0950) return sound_loop();
    if (Z80.pc < 0x0ab1) return handle_command();
    if (Z80.pc < 0x0bdf) return track_flags();
    if (Z80.pc < 0x0ca0) return load_tracks();
    if (Z80.pc < 0x0cfb) return find_tracks();
    if (Z80.pc < 0x0e1d) return silence_voices();
    if (Z80.pc < 0x0eca) return scale_and_assign();
    if (Z80.pc < 0x0fc8) return advance_modulation();
    if (Z80.pc < 0x10aa) return apply_modulation();
    if (Z80.pc < 0x1153) return adjust_pitch();
    if (Z80.pc < 0x1208) return multiply();
    if (Z80.pc < 0x1431) return start_voice();
    if (Z80.pc < 0x15d2) return configure_fm();
    if (Z80.pc < 0x165b) return fm_parameters();
    if (Z80.pc < 0x16a0) return set_duration();
    if (Z80.pc < 0x1714) return stop_voice();
    if (Z80.pc < 0x172a) return sample_mode();
    if (Z80.pc < 0x176a) return load_patch();
    if (Z80.pc < 0x17e2) return refresh_patches();
    if (Z80.pc < 0x185c) return choose_voice();
    if (Z80.pc < 0x188a) return lookup_voice();
    fail("outside sound program");
}
