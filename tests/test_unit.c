/* Drive the real guest ABI with synthetic world state. The shadow checker
 * compares one cartridge block at a time, including scratch registers,
 * flags, cycle counts, stack writes and the PC at each possible interrupt. */
#include "unit_fixture.h"
#include "fixture_edges.h"
#include "script.h"
#include <string.h>

enum { BASE_SIZE = 1024 * 1024 };
static uint8_t rom[2 * BASE_SIZE], hit[BASE_SIZE / 2];
uint32_t self, other, building;
unsigned last_sound;
static unsigned steps, context_steps;
static bool scripted_spawn;

void prepare(void) {
    hal_reset_ram();
    CPU = (m68k_t){ .super = true, .imask = 3, .cycles = 500,
                    .x = 1, .c = 1, .v = 1, .usp = 0xfff000, .ssp = SP };
    for (int i = 0; i < 8; i++) {
        CPU.d[i] = 0xdead8880u + i;
        CPU.a[i] = 0xffb000u + i * 4;
    }
    self = m68k_read32(UNIT_TABLE + 4);
    other = m68k_read32(UNIT_TABLE + 8);
    building = m68k_read32(BUILDING_TABLE);
    m68k_write32(CURRENT_UNIT, self);
    m68k_write32(SCRIPT_OBJECT, self);
    m68k_write32(UNIT_TYPE_INFO, INFO);
    /* The visibility routines use both dense records and an active
     * list. Keep them above the last building and below the contexts. */
    m68k_write32(HOUSE_TABLE, HOUSE_BASE);
    m68k_write32(0xffc278, HOUSE_BASE);
    m68k_write16(0xffdc08, 4);
    for (unsigned i = 0; i < 4; ++i) {
        uint32_t house = HOUSE_BASE + 70*i;
        m68k_write32(0xffdc0c + 4*i, house);
        m68k_write16(house, i);
        m68k_write16(house + OBJECT_FLAGS, 1);
    }
    m68k_write16(self + OBJECT_ID, 1);
    m68k_write16(self + OBJECT_FLAGS, 3);
    m68k_write8(self + HOUSE, 2);
    m68k_write32(self + POSITION, 0x11800a80);
    m68k_write16(other + OBJECT_ID, 2);
    m68k_write16(other + OBJECT_FLAGS, 3);
    m68k_write32(other + POSITION, 0x14800e80);
    m68k_write16(building + OBJECT_FLAGS, 1);
    m68k_write32(building + POSITION, 0x20001200);
}

uint32_t unit_test_step(uint32_t pc) {
    if (pc == 0xa7d8 || pc == 0xa8de) last_sound = m68k_read16(CPU.a[7] + 4);
    if (pc == 0x12aae && scripted_route) return action_callee(pc);
    if (pc == 0x468b2 && scripted_spawn) return action_callee(pc);
    if (pc == 0xa934 && scripted_spawn) return action_callee(pc);
    if (pc == 0x46ba6 && capture_damage) return damage_callee(pc);
    if (unit_lookup(pc)) {
        assert(pc / 2 < sizeof hit && native_lookup(pc) == unit_lookup(pc));
        hit[pc / 2] = 1;
        steps++;
    } else if (script_lookup(pc)) {
        /* The tick can execute an entire EMC timeslice. Attribute the
         * interpreter and script leaves to their dedicated suite. */
        assert(native_lookup(pc) == script_lookup(pc));
        context_steps++;
    } else {
        return action_callee(pc);
    }
    uint32_t next = fixture_step(pc);
    assert(!native_mismatches && !m68k_last_unknown);
    return next;
}

uint32_t run(uint32_t pc) {
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    unsigned guard = 0;
    while (pc != BACK) {
        assert(++guard < 300000);
        pc = unit_test_step(pc);
    }
    assert(CPU.a[7] == SP + 4 && native_checks == steps + context_steps);
    return CPU.d[0];
}

uint16_t callback(uint32_t pc, uint16_t value) {
    int index = (value & 1) ? -1 : 9;
    m68k_write32(SP + 4, CTX);
    m68k_write8(CTX + 11, index);
    m68k_write16(CTX + 22 + 2 * index, value);
    return run(pc);
}

uint32_t words(uint32_t pc, uint16_t a, uint16_t b) {
    m68k_write16(SP + 4, a);
    m68k_write16(SP + 6, b);
    return run(pc);
}

static void selectors(void) {
    static const uint16_t expected[2][20] = {
        {128, 0, 0x300, 1, 0, 0x4002, 0x8001, 0xfffd, 0x4001, 0xee,
         255, 0, 1, 0, 2, 0, 0, 255, 0, 0},
        {128, 0x4002, 0x300, 1, 255, 0x4002, 0xc000 | (35 << 7) | 21, 3, 0x4001, 0xee,
         255, 1, 0, 4, 2, 1, 200, 180, 1, 1}
    };
    for (int i = 0; i < 2; i++) {
        prepare();
        m68k_write16(self + HIT_POINTS, 128);
        m68k_write16(INFO + MAX_HIT_POINTS, 256);
        m68k_write16(INFO + 0x52, 3);
        m68k_write16(self + MOVE_TARGET, i ? 0x4002 : 0);
        m68k_write16(self + ATTACK_TARGET, 0x4002);
        m68k_write16(self + ORIGIN, i ? 0 : 0x8001);
        m68k_write8(self + OBJECT_TYPE, i ? 3 : -3);
        m68k_write8(self + 0x71, 0xee);
        m68k_write8(self + BODY_GOAL, i ? 0 : 255);
        m68k_write8(self + BODY_DIRECTION, i ? 255 : 0);
        m68k_write32(self + DESTINATION, i);
        m68k_write8(self + 0x56, i);
        m68k_write16(INFO + 0x38, i ? 7 : 3);
        m68k_write16(self + OBJECT_FLAGS, i ? 0x203 : 3);
        m68k_write16(INFO + TYPE_FLAGS, i ? TURRET_FLAG : 0);
        m68k_write8(self + TURRET_GOAL, 20);
        m68k_write8(self + TURRET_DIRECTION, 200);
        m68k_write8(self + VISIBILITY, 4);
        m68k_write16(PLAYER_HOUSE, i ? 2 : 3);
        for (int which = 0; which < 20; which++)
            assert(callback(0x4500c, which) == expected[i][which]);
    }
    assert(callback(0x4500c, 20) == 0);
    assert(callback(0x4500c, -1) == 0);
    assert(callback(0x4500c, 0x7fff) == 0);
    assert(words(0x199f6, 0, 42) == 0xffff);
    assert(words(0x199f6, 1024, 512) == 128);
    assert(words(0x199f6, 65535, 65535) == 0xffff);
}

static void handles(void) {
    prepare();
    for (unsigned i = 0; i < 2; i++) {
        uint32_t pc = i ? 0x43656 : 0xbafe;
        unsigned count = i ? 102 : 73;
        words(pc, count - 1, 0);
        assert(CPU.a[0] != 0);
        words(pc, count, 0);
        assert(!CPU.a[0]);
        words(pc, -1, 0);
        assert(!CPU.a[0]);
    }
    assert(!words(0x2e17c, 0, 0));
    assert((uint16_t)words(0x2e17c, 4095, 3) == 0xffff);
    assert(words(0x2e256, 0xffff, 0) == 0x3f803f80);
    assert(words(0x2e256, 0xc000, 0) == 0);
    assert(words(0x2e256, 0, 0) == 0);
    assert(words(0x2e256, 0x4002, 0) == 0x14800e80);
    words(0x2e38c, 0x8000, 0);
    assert(!CPU.a[0]);
    assert(!words(0x2e2fa, 0x4066, 0));
    for (int flags = 0; flags < 4; flags++) {
        m68k_write16(other + OBJECT_FLAGS, flags);
        m68k_write16(building + OBJECT_FLAGS, flags);
        assert((uint16_t)words(0x2e17c, 2, 1) == ((flags & 2) ? 0x4002 : 0));
        assert(words(0x2e2fa, 0x4002, 0) == (unsigned)(flags == 3));
        assert(words(0x2e2fa, 0x8000, 0) == (unsigned)(flags & 1));
    }
    assert(!callback(0x113ac, 0) && !callback(0x113ac, 0xc081));
    for (int i = 0; i < 2; i++) {
        m68k_write8(other + HOUSE, 2 + i);
        m68k_write8(building + HOUSE, 2 + i);
        assert(callback(0x113ac, 0x4002) == i);
        assert(callback(0x113ac, 0x8000) == i);
    }
    assert(callback(0x11152, 0) == 0xffff);
    assert(callback(0x11152, 0x4002) == 0x580);
    for (int type = 0; type <= 17; type++) {
        m68k_write8(building + OBJECT_TYPE, type);
        assert(callback(0x11152, 0x8000) != 0xffff);
    }
}

static void target_properties(void) {
    prepare();
    assert(callback(0x1110c, 0) == 0xffff);
    assert(callback(0x1110c, 0x4002) == 0x580);
    assert(callback(0x11292, 0) == 0xffff);
    assert(callback(0x11292, 0x4002) == 1);
    assert(callback(0x11292, 0x8000) == 2);
    assert(callback(0x11292, 0xc081) == 3);
    m68k_write8(other + BODY_DIRECTION, 231);
    assert(callback(0x111e6, UNIT_TAG | 2) == 231);
    assert(callback(0x111e6, BUILDING_TAG) == 128);
    m68k_write8(self + LINKED_UNIT, 0xff);
    assert(run(0x112c4) == UINT32_MAX);
    m68k_write8(self + LINKED_UNIT, 2);
    m68k_write8(other + OBJECT_TYPE, 12);
    assert((uint16_t)run(0x112c4) == 12);
    assert(callback(0x11358, 0xc081) == 0);
    assert(callback(0x11358, BUILDING_TAG) == 0);
    m68k_write8(building + HOUSE, 2);
    assert(callback(0x11358, BUILDING_TAG) == 1);
    m68k_write16(building + OBJECT_FLAGS, 5);
    assert(callback(0x11358, BUILDING_TAG) == 0);
    assert(callback(0x1118a, 0) == 1);
    assert(callback(0x1118a, 0x4066) == 1);
    assert(callback(0x1118a, 0x4002) == 0);
    assert(callback(0x1118a, BUILDING_TAG) == 0);
    /* At $111BA a negative sign-extended building handle cannot equal
     * its zero-extended encoding. Check the orphaned block in isolation. */
    assert(unit_test_step(0x111c8) == 0x111e0 && CPU.d[0] == 1);
}

static void geometry(void) {
    prepare();
    uint32_t pos = m68k_read32(self + POSITION);
    const int deltas[] = {-256, -1, 0, 1, 256};
    for (unsigned i = 0; i < 5; i++) {
        for (unsigned j = 0; j < 5; j++) {
            int dx = deltas[i], dy = deltas[j];
            m68k_write32(SP + 4, pos);
            m68k_write32(SP + 8, pos + dy * 65536 + dx);
            unsigned x = dx < 0 ? -dx : dx, y = dy < 0 ? -dy : dy;
            assert((uint16_t)run(0x115ce) == (x > y ? x + y/2 : y + x/2));
            assert((uint16_t)run(0x115f4) < 256);
        }
    }
    m68k_write32(SP + 4, 0);
    run(0x47e1c);
    m68k_write32(SP + 4, self);
    const int turns[][2] = {
        {0,0}, {0,128}, {128,0}, {0,255}, {255,0}, {40,39}, {39,40}
    };
    for (unsigned i = 0; i < sizeof turns / sizeof *turns; i++) {
        m68k_write8(self + BODY_DIRECTION, turns[i][0]);
        m68k_write16(SP + 8, turns[i][1]);
        m68k_write32(SP + 10, 0);
        run(0x47e1c);
        assert(m68k_read8(self + BODY_GOAL) == turns[i][1]);
        int rate = (int8_t)m68k_read8(self + BODY_TURN);
        int delta = (turns[i][1] - turns[i][0] + 256) % 256;
        assert(!delta ? !rate : (delta <= 128 ? rate > 0 : rate < 0));
    }
    m68k_write16(SP + 10, 1);
    m68k_write16(SP + 12, 1);
    run(0x47e1c);
    assert(m68k_read8(self + TURRET_DIRECTION) == 40);

    m68k_write32(SP + 4, pos);
    m68k_write32(SP + 8, m68k_read32(other + POSITION));
    uint8_t angle = run(0x115f4);
    for (int turret = 0; turret < 2; turret++) {
        prepare();
        unsigned turn = self + (turret ? TURRET_TURN : BODY_TURN);
        m68k_write16(INFO + TYPE_FLAGS, turret ? TURRET_FLAG : 0);
        m68k_write32(self + DESTINATION, 1);
        assert(run(0x44c78) == 1);
        m68k_write16(INFO + 0x3e, 4);
        assert(run(0x44c78) == 0);
        m68k_write8(turn, 1);
        assert(run(0x44c78) == 1);
        m68k_write8(turn, 0);
        m68k_write16(self + ATTACK_TARGET, UNIT_TAG | 2);
        m68k_write8(turn + 2, angle);
        assert(run(0x44c78) == 0);
        m68k_write8(turn + 2, angle + 1);
        assert(run(0x44c78) == 1);
        assert(m68k_read8(turn + 1) == angle);
    }
}

static void origins(void) {
    prepare();
    m68k_write8(self + OBJECT_TYPE, 16);
    assert(callback(0x4500c, 6) == 0);
    m68k_write16(self + ORIGIN, 0xc081);
    assert(callback(0x4500c, 6) == 0xc081);
    /* Three excluded entries followed by a closer nonpreferred building
     * and three preferred ones. Check both minima and the first-pass bias. */
    const unsigned distance[] = {1, 1, 1, 1, 5, 3, 4};
    m68k_write16(0xffd318, 7);
    for (unsigned i = 0; i < 7; i++) {
        uint32_t obj = m68k_read32(BUILDING_TABLE + 4 * i);
        m68k_write32(0xffd31c + 4 * i, obj);
        m68k_write16(obj + OBJECT_ID, i);
        m68k_write8(obj + OBJECT_TYPE, i == 2 ? 11 : 12);
        m68k_write8(obj + HOUSE, i == 1 ? 3 : 2);
        m68k_write16(obj + OBJECT_FLAGS, i == 0 ? 5 : 1);
        m68k_write32(obj + POSITION, m68k_read32(self + POSITION) + distance[i] * 256);
    }
    assert(callback(0x4500c, 6) == (BUILDING_TAG | 3));
    for (int i = 4; i < 7; i++)
        m68k_write16(m68k_read32(BUILDING_TABLE + 4 * i) + 0x5c, 1);
    assert(callback(0x4500c, 6) == (BUILDING_TAG | 5));
    assert(callback(0x45a16, 12) == 0);
    uint32_t candidate = m68k_read32(BUILDING_TABLE + 3 * 4);
    m68k_write8(candidate + LINKED_UNIT, 0xff);
    m68k_write16(candidate + 0x2a, 1);
    assert(callback(0x45a16, 12) == 0);
    m68k_write16(candidate + 0x2a, 0);
    assert(callback(0x45a16, 12) == (BUILDING_TAG | 3));
    m68k_write16(0xffc148, 1);
    m68k_write32(SP + 4, CTX);
    m68k_write32(SP + 8, UINT32_MAX);
    run(0xb850);
    assert(CPU.a[0] == building);
    for (int i = 0; i < 8; i++) run(0xb87a);
    assert(!CPU.a[0] && m68k_read16(CTX + 4) == 7);
}

/* Drive the jump instruction's own block, including any sign extension,
 * register saves and index scaling. The caller validates the returned
 * PC against the ROM table and the checker compares the whole step. */
static void dispatch_vectors(void) {
    unsigned source, site, index, table, count = 0;
    while (scanf("%x%x%u%x", &source, &site, &index, &table) == 4) {
        prepare();
        CPU.a[7] = SP;
        CPU.a[2] = CTX;
        switch (site) {
        case 0x87a:
            CPU.a[1] = CTX;
            CPU.a[5] = 0xc00004;
            CPU.d[3] = 0;
            m68k_write16(CTX, (index << 8) | 2);
            break;
        case 0x847a: case 0x9184: m68k_write8(0xffe41a, index); break;
        case 0x852a: case 0x921e: CPU.d[4] = 2*index; break;
        case 0x9786: CPU.d[0] = 0; CPU.d[1] = 4*index; break;
        case 0x16f40: CPU.d[4] = index; break;
        case 0x171e0:
            m68k_write32(CTX + 4, INFO);
            m68k_write32(INFO + 16, table);
            CPU.d[1] = 0x1234ff00 | index;
            break;
        case 0x1729c: CPU.d[1] = index; break;
        case 0x19fe4: CPU.a[2] = m68k_read32(table + 4*index); break;
        case 0x41900: CPU.d[0] = 2*index; break;
        case 0x2e186: m68k_write16(SP + 6, index); break;
        case 0x2e206: case 0x2e266: case 0x2e30a: case 0x2e35e:
            m68k_write16(SP + 4, (index << 14) | 1);
            break;
        default: CPU.d[0] = index; break;
        }
        uint32_t target = unit_test_step(source);
        assert(printf("%06X %u %06X\n", site, index, target) > 0);
        count++;
    }
    assert(count && feof(stdin) && count == steps + context_steps);
}

int main(int argc, char **argv) {
    static const struct { const char *option; void (*capture)(void); } fixtures[] = {
        {"--scenes", scene_snapshots}, {"--campaign-art", campaign_snapshots},
        {"--startup", startup_snapshots},
        {"--zoom", zoom_snapshots},
        {"--mission-art", mission_snapshots}, {"--cards", card_snapshots},
        {"--battlefield", battlefield_snapshots}, {"--score", score_snapshots},
        {"--tutorial-art", tutorial_snapshots},
        {"--interface-art", interface_snapshots},
        {"--dispatch", dispatch_vectors}
    };
    void (*snapshot)(void) = NULL;
    for (unsigned i = 0; argc == 3 && i < sizeof fixtures / sizeof *fixtures; ++i)
        if (!strcmp(argv[2], fixtures[i].option)) snapshot = fixtures[i].capture;
    assert((argc == 2 || snapshot || (argc == 3 && !strcmp(argv[2], "--campaign"))) && native_checking());
    FILE *f = fopen(argv[1], "rb");
    assert(f);
    size_t bytes = fread(rom, 1, sizeof rom, f);
    assert(bytes >= BASE_SIZE && (snapshot || bytes == BASE_SIZE));
    assert(fgetc(f) == EOF && !ferror(f));
    fclose(f);
    hal_set_rom(rom, bytes);
    if (snapshot) {
        snapshot();
        assert(!native_mismatches && native_checks == steps + context_steps);
        return 0;
    }
    if (argc == 3) {
        campaign_tests();
        assert(!native_mismatches && native_checks == steps + context_steps);
        printf("Campaign: 27 wins and 27 losses, %u checked steps + %u VM steps\n",
               steps, context_steps);
        return 0;
    }
    selectors();
    handles();
    target_properties();
    geometry();
    origins();
    /* Keep success/failure injection in the caller tests. The unit
     * pool suite drives the actual allocator, including via launch. */
    scripted_spawn = true;
    action_tests();
    search_tests();
    activity_tests();
    building_tests();
    team_tests();
    order_tests();
    service_tests();
    scripted_spawn = false;
    world_tests();
    control_tests();
    animation_tests();
    sprite_list_tests();
    video_tests();
    blast_tests();
    radar_tests();
    entry_tests();
    site_tests();
    production_tests();
    construction_tests();
    motion_tests();
    unit_tick_tests();
    unpack_tests();
    dma_tests();
    building_sprite_tests();
    building_update_tests();
    special_tests();
    building_tick_tests();
    scroll_tests();
    frame_input_tests();
    team_tick_tests();
    reinforcement_tests();
    house_tick_tests();
    mission_input_tests();
    player_orders_tests();
    hud_sprite_tests();
    hud_status_tests();
    order_feedback_tests();
    building_menu_tests();
    mission_command_tests();
    format_io_tests();
    format_text_tests();
    credits_tests();
    script_resource_tests();
    video_setup_tests();
    mission_start_tests();
    mission_loop_tests();
    boot_tests();
    screen_assets_tests();
    territory_draw_tests();
    briefing_tests();
    portrait_tests();
    house_picker_tests();
    mission_exit_tests();
    scenario_map_tests();
    scenario_roster_tests();
    scenario_tests();
    catalog_tests();
    mission_stats_tests();
    title_tests();
    tutorial_tests();
    options_tests();
    script_queries_tests();
    video_fragments_tests();
    static_services_tests();
    action_names_tests();
    static_video_tests();
    unsigned blocks = 0, missing = 0;
    for (unsigned i = 0; i < BLOCK_COUNT; i++) {
        uint32_t pc = BLOCK_ADDR[i];
        if (!unit_lookup(pc)) continue;
        if (pc / 2 >= sizeof hit || !hit[pc / 2]) {
            fprintf(stderr, "untested UNIT block %06X\n", pc);
            missing++;
        }
        blocks++;
    }
    assert(blocks == 12325 && !missing && !native_mismatches && context_steps);
    assert(native_checks == steps + context_steps);
    fixture_dump();
    printf("UNIT: %u distinct blocks, %u checked steps + %u VM steps\n", blocks, steps, context_steps);
    return 0;
}
