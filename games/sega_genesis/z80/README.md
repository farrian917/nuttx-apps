Source: https://github.com/superzazu/z80 at `d64fe10a2274e5e40019b1086bf7d8990cbc5f23` (MIT).

Local changes: repeated DD/FD prefixes resume on the next step to bound stack use; unsupported opcodes do not log to the embedded console.

`BIT n,(HL)` no longer writes back to memory, which would shift the Genesis
bank latch at `0x6000`. IM 0 adds two T-states to the supplied opcode and
lets its fetch increment R once (`RST 38h` takes 13 T-states). `OTDR` takes
21 T-states on a repeat and 16 on the final iteration.
