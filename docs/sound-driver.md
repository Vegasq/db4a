# Native sound driver

The default headless and SDL builds run the 68000 game and both Z80
programs in C. Their executables include the sound banks and initial
Z80 RAM data. Use `make port` to build both and `make play-port ART=art`
to run the game with artwork overrides. [Asset build instructions](assets.md)
cover the initial extraction and the checked index of 12,442 entries.

The reference builds retain generated 68000 code and the Z80 decoder.
Their 68000 and Z80 settings
are independent. To compare the reference with the C driver headlessly,
use the following commands from the project root.

```sh
make build-assets
DB4A_DRIVER=check DB4A_AUDIO_CHECK=1 DB4A_DRIVER_LOG=build/driver.log \
  ./build/db4a build/db4a-stock.bin 6300
```

| Setting | Behaviour |
|---|---|
| `DB4A_DRIVER=stock` | Execute the reference Z80 decoder. Default for the regular builds |
| `DB4A_DRIVER=check` | Run the reference once, replay its data bus accesses in the C driver and compare the processor state at every instruction |
| `DB4A_DRIVER=native` | Run the C driver directly. The standalone builds only support this mode |
| `DB4A_DRIVER_LOG=path` | Record native or checked steps, chip and bus counts and separate histograms for the two programs |
| `DB4A_AUDIO_CHECK=1` | Print per-chip sample counts and checksums including frame lengths in the headless build |

## Layout and timing

[The mapper](../tools/driver_map.py) starts at the reset and interrupt
vectors in the uploaded RAM image. The two programs overlap at address
zero. The first byte distinguishes them during power-on. The retrieved
addresses describe the supplied European cartridge.

| ROM | Z80 RAM | Bytes | Distinct instruction addresses | Forms | Other bytes |
|---|---|---:|---:|---:|---:|
| `$0002C4` | `$0000–0025` | 38 | 25 | 26 | 0 |
| `$00294E` | `$0000–1889` | 6,282 | 2,551 | 2,556 | 555 |

`make driver-map` writes `build/driver/sites.csv` and `data.csv`. Data
ranges include tables and mutable state. The power-on clear can finish by
writing a jump at zero. In the six routes the 68000 interrupts the clear
while it is still copying. The separate test lets it finish.

The C routines use the original registers and RAM for resumable state.
They were lifted at instruction granularity. A switch arm can finish on
any interrupt boundary or when the 68000 requests the bus. Each step
updates the PC, refresh register and clock, including individual iterations
of a repeating copy. [The scheduler](../src/z80_clock.c) delivers the
same level-sensitive IM 1 interrupt to either implementation. The native
path has no instruction decoder and rejects unknown PCs. It still uses
the uploaded data, stack and mutable patch cells in the original 8 KiB
address space. This is a low-level implementation. Further simplification
must preserve the yield points and state layout.

| Entry or RAM address | Operation |
|---|---|
| [`$0038`, `$0041`](../src/driver/startup.h) | Record SP on interrupt. Consume the nonzero high byte as a tick, advance the VBlank counter and add the tempo increment to the phase |
| [`$0066`](../src/driver/psg.h) | Advance four PSG envelopes and write to `$7F11` |
| [`$01D1`](../src/driver/bank.h) | Read a command byte at `$1B40 + RAM[$37]`. Wait for the write index at `$36` to move while servicing samples. Wrap the index at 64 |
| `$01F9`, `$023D` | Split reads across 32 KiB banks, clock nine bits into `$6000`, transfer up to six bytes before checking the hold flag again. Hold and busy live at `$1B20` and `$1B21` |
| [`$02B7`, `$0302`](../src/driver/samples.h) | Poll Timer A, transfer samples and refill the buffer. Entry `$02B7` selects return, jump or register exchange. `$02C4` selects the decoder. `$02CF` and `$0302` switch between return and continuation |
| [`$03EF`, `$0458`, `$04B4`](../src/driver/sequence.h) | Read from 16-byte caches, advance the sixteen 32-byte track descriptors at `$1B80` and interpret events after a delay expires |
| [`$08C3`, `$08F7`, `$0950`](../src/driver/commands.h) | Initialize, poll the two clocks and dispatch 24 command selectors after FF. The order of comparisons affects timing |
| [`$1208`](../src/driver/trigger.h), [`$1431`, `$15D2`](../src/driver/fm.h) | Choose a channel, set up samples or program FM parameters. `$15FB` and `$1618` hold signed IX offsets for successive operators |
| [`$172A`](../src/driver/patches.h), [`$17E2`, `$185C`](../src/driver/voices.h) | Load a patch, allocate a voice and search the seven-byte voice records |

## Verification

- `make check-driver` compares 256 inputs for each of the 2,582 forms.
  This includes every value of each variable IX displacement. It finishes
  the full RAM clear, exercises 64 ring starts, an empty queue and 63
  transfers across several banks with a hold and release. It compares the
  individual chip checksums and the serialized state at frame 6,200 of
  a 6,300-frame replay in stock, comparison and standalone modes.
- `make check-driver-routes` runs the six fixed routes twice and checks
  the existing 68000 edge and Z80 instruction-count hashes. In comparison
  mode only the reference performs I/O. The driver must consume each
  access at the same cycle with the same address, direction and written
  byte. Every register, flag, interrupt field and elapsed cycle count must
  agree. The second pass runs without either reference processor. The
  per-program instruction counts are in `build/driver/coverage.csv`.
- `make check-port` includes both checks, the original fourteen recordings,
  save exchange in both directions and a build of both frontends. The
  audit binaries keep the faithful cursor even for recorded mouse events.

The six routes check 1,323,776,008 steps and 1,188,895,319 data accesses.
They reach 2,141 driver addresses and seven boot addresses. There are
21,697,839 YM reads, 20,517,457 YM writes, 112,917 PSG writes,
772,890 serial bank writes and 11,451 ring reads. The bus totals omit
opcode fetches and interrupt entry, which is shared.

The reference here is the project's current core and hardware layer.
For example, this core charges 11 cycles for a simple indexed byte load,
and performs two data reads for some indexed bit operations. The C path
preserves these behaviours for comparison. Accuracy against hardware,
audio balance and the known rendering differences remain separate work.
See [audio investigations](audio-plan.md).
