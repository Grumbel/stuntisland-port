# STUNT.EXE startup map

These addresses apply to `StuntIsl/STUNT.EXE` from the Stunt Island 1.0
English archive. The packed executable has SHA-256
`cbd07081cd65bf8c987836d7a9feca0237035dc95e8d6367fbe1440838f89a50`.

The packed MZ entry is image-relative `2152:000e` (file offset
`0x2154e`). It enters the LZEXE 0.91 loader. The loader restores the
original entry `0000:61e0` and stack `2e3a:eeec`. The decoded load image
contains 248,460 bytes and 248 segment relocations.

Ghidra 12.0.4 analyzed the reconstructed executable with the Old-style DOS
Executable loader and `x86:LE:16:Real Mode`. Its load segment is `1000`,
so the original entry appears at `1000:61e0`. The table uses Ghidra
addresses. Observations are from static analysis.

| Address | Observed behavior |
| --- | --- |
| `1000:61e0` | Startup. Resizes the DOS memory block and reads the command tail from the PSP. |
| `1000:6216` | Executes `install.exe` through DOS. Reached for a leading `?` or a failed `game.cfg` load. |
| `1000:624e` | Loads `game.cfg`, then reads its device and option bytes. |
| `1000:62b9` | Reads the BIOS tick counter at `0040:006c`. |
| `1000:633a` | Starts loading `game.var` and `pfont.bin`. |
| `1000:63a3` | Passes the `res\*.res` path pattern to the routine at `1000:0c5d`. |
| `1000:6406` | Startup jumps to `1000:af3e` after initialization. |
| `1000:6427` | Resets and probes the DOS mouse driver with `INT 33h`. |
| `1000:646a` | Shutdown path. Restores interrupt vectors and hardware state, switches to text mode, and exits through DOS. |
| `1000:9c70`, `1000:9c7b`, `1000:9cb0` | DOS file open, close, and read wrappers. |
| `1000:9d77` | Open/read/close helper used for the config, variable, and font files. |
| `1000:af3e` | Post-startup dispatch loop. Calls `1000:a189` and polls and reads keys through `INT 16h`. The Ctrl+Esc branch can reach shutdown. |

The startup path also accesses the interrupt vector table and checks free
disk space. The keyboard dispatch loop is the first confirmed post-startup
entry. Its per-iteration call at `1000:a189` and the graphics setup still
need identification. No runtime trace was used to validate this map.
