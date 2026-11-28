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

## Startup reference run

DOSBox-X 2026.05.02 ran the packed executable with the archive's original
configuration and host audio muted. It displayed the Disney Intro Reel
countdown and then played the 3D intro. In a second run, Escape during
the countdown reached the island menu with the original manual-question
dialog. The run stopped at that dialog.

The DOSBox-X file and video log showed the following order.

1. Open `GAME.CFG`, look up `PILOTS`, and read `GAME.VAR` and `PFONT.BIN`.
2. Switch to VGA mode 13h and enumerate `RES\*.RES`.
3. Inspect and load resources, including `DRIVER1.BIN`, the `.XMM` music
   files, and the `.SMP` sample banks. Host audio muting still exercises
   these paths.
4. Open `VAULT\INTRO.FLM` and display the intro countdown and film.

The following locations come from disassembly. The reference log
confirmed the mode switch, and the remaining locations were identified
by their instructions.

| Ghidra address | Observed behavior |
| --- | --- |
| `1000:e6cb` | Sets `AX=0013h` and invokes BIOS video interrupt `10h`. |
| `1000:e6e1` | Swaps two buffer pointers, compares 64,000 bytes, and copies changed runs to VGA segment `A000h`. |
| `1000:eec5` | Selects DAC index zero via port `3C8h`, waits on retrace via `3DAh`, and streams palette bytes to `3C9h`. |
| `1000:a189` | Checks two state words and uses a table of indirect callbacks when either is active. Callback roles still need confirmation. |

The countdown is the first screen to use as a video fixture. It
exercises the 320×200 indexed framebuffer before the intro starts
rendering 3D. The current log covers selected file and video events.
An instruction trace and runtime breakpoints at the VGA routines would
tie those routines to individual frames.

Alberto Marnetto traced the detail multiplier through `CS:680Ch` and a
render-time consumer near `CS:76E8h`. Those are useful landmarks for the
flight milestone. His write-up also identifies a later executable
variant, so match instruction signatures before reusing offsets across
releases. The reference run used the unmodified archive.
[800% detail](https://marnetto.net/2024/11/20/tweaking-stunt-island)

### Reproduce the reference capture

From the repository root, compile the SDL2 capture shim, extract the
archive into a scratch directory, and run DOSBox-X there. The shim
samples the emulator's software window surface twice per second and
writes BMPs. It requires SDL2 development headers and a dynamically
linked SDL2 DOSBox-X build.

```sh
repo="$PWD"
run="$(mktemp -d)"
cc -shared -fPIC $(pkg-config --cflags sdl2) \
    -o "$run/capture.so" tools/capture-reference.c $(pkg-config --libs sdl2) -ldl
unzip -q ../Stunt_Island_1992.zip -d "$run"
cd "$run"
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy LD_PRELOAD="$run/capture.so" \
    dosbox-x -conf "$repo/tools/reference.conf" -fastlaunch -nomenu \
    -time-limit 35 > startup.log 2>&1
```

For the Escape run, add `STUNT_REFERENCE_ESCAPE=1` to the environment
and use a fresh scratch directory for the frames. This injects Escape
at seven seconds of host time. The precise captured frames can vary
with host timing.

## Nix build and launchers

`nix build` builds the capture library and all three reference launchers.
`nix build .#capture-reference` builds just the library and its DOSBox-X
configuration. The launchers start the original executables in DOSBox-X.
The game files are supplied at runtime and stay outside the Nix store.

From the repository root, extract the archive to a writable directory,
then pass the extracted `StuntIsl` directory to the chosen app.

```sh
run="$(mktemp -d)"
unzip -q ../Stunt_Island_1992.zip -d "$run"
nix run . -- "$run/StuntIsl"
nix run .#playone -- "$run/StuntIsl"
nix run .#makeone -- "$run/StuntIsl"
```

`nix run .#stunt` is also available. All three apps default to
`./StuntIsl` when no directory is given. Arguments after the directory
are passed to the DOS executable as simple DOS tokens. Use a persistent
extraction directory to keep changes made by the game or film tools.

## Native SDL3 video

`nix build .#frame-viewer` builds the native framebuffer viewer.
It accepts a 64,768-byte file with 64,000 row-major pixel indices
followed by 256 RGB triples of 6-bit VGA DAC values. The viewer uses
nearest-neighbor scaling and opens at 640×480 for the original 4:3
display aspect. Press Alt+Enter to toggle fullscreen. With an output path
it renders directly to a 320×200 BMP.

To compare with a reference BMP from the DOSBox-X capture, sample it
at native resolution and reconstruct an indexed palette. The packer
requires exact VGA colors. It preserves displayed colors and assigns
fresh palette indices.

```sh
magick capture.bmp -sample '320x200!' -depth 8 RGB:capture.rgb
python3 tools/pack-vga-frame.py capture.rgb capture.frame
nix run .#frame-viewer -- capture.frame
SDL_VIDEODRIVER=dummy nix run .#frame-viewer -- capture.frame rendered.bmp
magick rendered.bmp -depth 8 RGB:rendered.rgb
cmp capture.rgb rendered.rgb
```

Both the intro countdown and a 3D intro frame matched pixel-for-pixel.
This verifies the SDL3 presentation path in isolation. The executable
host still needs to supply framebuffer and DAC writes at runtime.

## SDL3 startup host

See [Controls](CONTROLS.md) for keyboard shortcuts and gamepad mappings.

From the repository root, run the original executable from an extracted
copy of the archive.

```sh
nix run .#stunt-sdl3 -- /path/to/StuntIsl/STUNT.EXE
```

The host loads and relocates the LZEXE 0.91 image at segment `1000h`.
Unicorn executes the original 16-bit code. Linux handles early DOS
memory and file services, including resource searches. The SDL3 host
writes `GAME.VAR` to the XDG configuration directory described in the
[README](README.md). SDL3 presents the guest's mode 13h framebuffer and
VGA DAC writes.

The original executable displays the Disney Intro Reel countdown and
plays the intro after it expires. Press Escape during the countdown to
reach the island menu. The original release asks the manual question
there. Press F12 to capture or release the mouse. The window title
shows the current shortcut action. Alt+Enter toggles fullscreen while
keeping the 4:3 aspect ratio. Switching to another window releases
capture. The game uses relative mouse motion to move its own cursor,
including in menus.

The host delivers PIT interrupts and plays 8-bit mono Sound Blaster PCM
through SDL3 using port `220h`, IRQ 7, and DMA channel 1. The Roland
music driver uses MPU-401 UART ports `330h` and `331h`. The trace showed
reset and UART commands (`FFh` and `3Fh`) and channel MIDI messages.
The host acknowledges the commands and mixes FluidSynth output through
SDL3. The default GeneralUser GS bank approximates the original music.
MT-32 custom timbres and AdLib synthesis are outside this path.

Set `STUNT_TRACE=1` to log software interrupts. For a bounded headless
smoke test, supply a BMP path to capture the last visible frame.

```sh
SDL_VIDEODRIVER=dummy nix run .#stunt-sdl3 -- \
  /path/to/StuntIsl/STUNT.EXE startup.bmp
```

The archive's executable produces 248,460 relocated bytes and 248
relocations. It reaches `INT 21h` at `1000:61f3` with `AH=4Ah` and
`BX=3D39h`, then `INT 10h` at `1000:e6ce` with `AX=0013h`.

### Disney Patch #3

Disney's official Patch #3 removes the manual question. Download
`SIPatch.zip` from the [Stunt Island Files Archive](https://armknechted.com/sicentral/sifiles/index.html).
The installer extracts the update into a new copy of your game
directory and retains the existing `GAME.CFG` settings. It reads the
update's self-extracting archives directly on Linux.

```sh
nix run .#patch3 -- /path/to/StuntIsl /path/to/SIPatch.zip /path/to/StuntIsl-patch3
nix run .#stunt-sdl3 -- /path/to/StuntIsl-patch3/STUNT.EXE
```

The original archive's Sound Blaster configuration works with both
executables. The updated driver uses auto-initialized 8-bit transfers,
while the original driver submits single-cycle buffers.

### Extended draw detail

Pass `--lod8` before the executable path to enable Alberto Marnetto's
8× detail change. The host applies it to the unpacked memory image
after finding exactly one matching renderer instruction sequence.
The original executable stays on disk. Higher detail can slow down
complex scenes. [Marnetto's write-up](https://marnetto.net/2024/11/20/tweaking-stunt-island)

```sh
nix run .#stunt-sdl3 -- --lod8 /path/to/StuntIsl/STUNT.EXE
```

### Renderer divide recovery

The original game installs interrupt vector 0 at `1f59:03cc` with
the current load segment. For faults in its own segment, the handler
jumps to a continuation the renderer set before the calculation.
Forcing a zero divisor at `1f59:2058` resumed at the renderer's
recovery path and allowed the intro to keep rendering. This is a
CPU fault, so the interrupt frame contains the faulting IP itself.
