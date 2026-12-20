# ZOT changes in the EvoSD build

[Build the example](README.md) · [SMS implementation](sms.c) · [Build flags](build.py)

The baseline for this comparison is Salvatore Sanfilippo's
[ZOT commit 1cb85ab](https://github.com/antirez/ZOT/tree/1cb85abbbd1b5e00d9e2b7c6c2ab87b3f8c11cf3).
We compared its [z80.h](https://github.com/antirez/ZOT/blob/1cb85abbbd1b5e00d9e2b7c6c2ab87b3f8c11cf3/z80.h)
and [z80.c](https://github.com/antirez/ZOT/blob/1cb85abbbd1b5e00d9e2b7c6c2ab87b3f8c11cf3/z80.c)
with the files used to build the EvoSD launcher. This guide describes the
differences. The [optional patch](zot-evosd.patch) contains the changes to
both files. Follow the [application and reversal steps](README.md#apply-the-evosd-patch)
to switch between stock and patched builds.

## What the example uses

**You can build with stock ZOT.** The launcher uses the ordinary ZOT callbacks,
`z80_step`, `z80_interrupt` and `z80_nmi`. The one extra CPU field the
example reads directly is `io_clock` when the supplied header provides it.
Always compile matching copies of `z80.c` and `z80.h`. Our additions change
the layout of `Z80`.

[build.py](build.py) checks for the `uint64_t io_clock` declaration and sets
`SMS_HAS_IO_CLOCK` for that build. In [sms.c](sms.c), `sms_io_clock` uses
this timestamp for the vertical scanline counter and horizontal counter
latch. With the public core it uses `cpu.clocks` at the instruction boundary.
The vertical counter divides the timestamp by 228 and wraps at 262 lines.
If a port read straddles a line boundary, the two cores can return different
values. The horizontal latch uses the timestamp within that 228-state line.

The example leaves extra M1 waits at zero, keeps the normal memory callbacks
and leaves the RETI hook unset. It benefits from the fork's instruction
changes automatically when that fork is linked. It uses no firmware memory
overlay and needs no private firmware headers.

## Changes to CPU timing and execution

### 1. Track opcode fetches and wait states

We added `uint8_t m1_wait_tstates`, `uint32_t m1_fetches` and
`uint64_t io_clock` to `Z80`. An M1 cycle is the Z80's opcode fetch or
interrupt acknowledge cycle. The fork resets the count at each step or
accepted interrupt and increments it with the refresh register. Instruction
and interrupt costs include `m1_fetches * m1_wait_tstates`. HALT refresh
cycles count too. A machine can set one extra T-state per M1 to model the
ColecoVision bus. The emulated Master System uses zero.

### 2. Timestamp the I/O strobe

Before invoking a read or write callback, `io_read_at` or `io_write_at`
records the modeled start of the I/O request in `cpu.io_clock`. The callback
signatures stay the same. A T-state is one emulated CPU clock cycle.

| Operation | Base offset in T-states | Base M1 count |
| --- | ---: | ---: |
| Immediate `IN A,(n)` and `OUT (n),A` | 8 | 1 |
| ED register `IN` and `OUT` through `(C)` | 9 | 2 |
| `INI`, `IND`, `INIR`, `INDR` | 10 | 2 |
| `OUTI`, `OUTD`, `OTIR`, `OTDR` | 13 | 2 |

```text
extra prefixes = max(0, m1_fetches - base M1 count)
io_clock = clocks + base offset + 4 * extra prefixes
           + m1_fetches * m1_wait_tstates
```

For example, an ordinary `OUTI` starting at clock 100 reaches the port
callback at modeled clock 113 with zero waits. One extra wait per M1
moves it to 115. These are emulated timestamps.

### 3. Handle interrupts and returns

- IM 0 temporarily advances the base clock by two T-states during opcode
  execution so any I/O callback includes the acknowledge extension. It then
  restores the boundary clock and returns the total elapsed time.
- IM 1 and IM 2 return 13 and 19 T-states respectively, plus any M1 waits.
  NMI now increments the refresh register, counts the acknowledge cycle and
  returns 11 T-states plus waits. The machine adds interrupt return values
  to `cpu.clocks`. Ordinary `z80_step` already advances that counter.
- We added the optional `void (*reti)(void *ctx)` hook. The RETI group
  (`ED 4D`, `5D`, `6D`, `7D`) calls it after restoring the program counter.
  RETN leaves it alone. This lets a daisy-chained interrupt controller
  observe the end of service.

### 4. Preserve memory access order and prefix fetches

- `PUSH` decrements SP and writes the high byte, then decrements SP again
  and writes the low byte. The final word is still little-endian.
- `EX (SP),HL` and its IX/IY forms read the old word, write the high byte
  at SP + 1, then write the low byte at SP. Mapped devices can observe order.
- For repeated DD/FD prefixes, `exec_ddfd_with_opcode` receives the already
  fetched terminal opcode and uses the last effective prefix. The fork avoids
  rewinding PC and R and reading that opcode twice. Ignored prefixes still
  cost four T-states each before waits. An optional `Z80_PREFIX_FETCH_LIMIT`
  hook can bound a prefix run. The SMS build leaves it disabled.

### 5. Compute block I/O flags

The eight block I/O instructions in the table above share `block_io_flags`.
For input, read the port using the old BC, move HL and decrement B. For
output, decrement B before the port write and move HL after the write.
Compute a nine-bit sum for each transfer.

| Direction | Sum |
| --- | --- |
| Incrementing input | Transferred byte plus the low eight bits of C + 1 |
| Decrementing input | Transferred byte plus the low eight bits of C − 1 |
| Either output direction | Transferred byte plus L after moving HL |

S, Z and the undocumented X/Y bits come from the new B. N takes bit 7 of
the transferred byte. H and C take bit 8 of the sum. P/V is the even parity
of `(sum & 7) ^ B` using the new B. Upstream used the flags from decrementing B.

## Execution and build options

| Change | Use in this example |
| --- | --- |
| `z80_step_prefetched(cpu, op)` executes a byte already read at PC. It handles HALT, EI delay, refresh, waits and a fast path for NOP. | The launcher calls `z80_step`. In the fork this fetches the opcode once and delegates to the prefetched path. |
| `Z80_HOT` selects optimization level O3 and a configurable section on Arm GCC when `EVO_PLATFORM_APP` is unset. | The example sets `Z80_HOT_SECTION` to `.text.z80` so the hot code links into the application's ordinary text. The firmware's default section is `.itcm_overlay.coleco`. |
| `Z80_MEMORY_ACCESS_HEADER` allows compile-time `Z80_READ_BYTE` and `Z80_READ_WORD` bindings. Writes continue through callbacks. | Disabled. The example supplies its own memory map via callbacks. |
| `Z80_INDEXED_REG8` selects indexed access to B, C, D, E, H and L with compile-time layout checks. Register codes 6 and 7 retain memory and A handling. | Disabled. The normal register switch remains in use. |

## Verification

With the same SMS application sources and Arm GCC 14.3.1, the host comparison
used 1,200 idle frames and 1,200 gameplay frames per core.

| Observation | Public ZOT | EvoSD fork |
| --- | ---: | ---: |
| Launcher size | 29,128 bytes | 29,960 bytes |
| Final idle PC | `04D1` | `04D1` |
| Final gameplay PC | `038B` | `038A` |
| Displayed pixel stream digest | `f8566ea6` | `f8566ea6` |

Both passed the host mapper, video, input, snapshot, pacing, startup and
simulated download tests. The different final program counters show why a
matching display digest alone cannot establish identical execution. The
fork also passed focused M1, interrupt, bus-order and I/O timestamp tests.
The fork build matched the existing launcher byte for byte.

**HOST PASS - HARDWARE UNVERIFIED**
