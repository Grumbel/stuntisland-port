# Filenames

Stunt Island talks to DOS with classic 8.3 names. The host can be taught to
store a longer name, but the game cannot list or open that name later. This
file records why, and the in-memory template change that keeps numbered scene
takes inside 8.3 with two characters to spare.

Addresses are for the unpacked 1.0 English `STUNT.EXE` at load segment
`1000`. Match the byte signatures in `startup-probe.c` before reusing them
on another release. The executable on disk is not modified.

## What the host accepts

`dos_name()` in `src/dos.c` uppercases one path component and accepts the
punctuation DOS allows, including `-`. The component has to fit in 13
bytes with its terminating NUL, so the longest name is 12 characters
(`XXXXXXXX.XXX`). A longer component fails the open with DOS error 3
(`EINVAL`), which is the `SCENE02-1.TKE` message. The guest path buffer is
already 128 bytes. Find-first patterns are likewise capped at 12
characters, and `dos_find_next` skips any directory entry longer than 12.
Find results are the fixed 43-byte DOS record. The name sits at offset 30,
which is 13 bytes including the NUL.

## What the game can load

The vault and set pickers (`1000:084c`) call find-first and find-next with
the DTA at `ds:c654`. Each list record then copies exactly 13 bytes from
the DTA name at `ds:c672` and needs a NUL inside those 13 bytes
(`1000:091f`). Twelve characters plus a NUL is the longest name that can
appear in the list or be opened from it. `SETS\*.SET` and `VAULT\*.TKE`
use the same records.

`SCENE02-1.TKE` is 13 characters and needs a fourteenth byte for the NUL.
Widening the host would let the create call succeed, and the file would
sit in the XDG state `VAULT` directory, but the picker would never show
it. Saving under a generated 8.3 alias does not reconnect either: the
handle used during the save is the long path, and the next visit opens
whatever short name find-first returned.

## Where a long take name comes from

Take save (`1000:44ed`) has two templates.

- When `ds:8e6c` is non-zero, the routine splits that byte into two
  decimal digits and writes them over the `00` in `VAULT\SCENE00.TKE`
  (`1000:44f7`). `SCENE00` is seven characters, so the result stays 8.3.
- Otherwise it copies the current set path's basename, stopping at the
  dot, over the eight `x` characters of `VAULT\xxxxxxxx.TKE`
  (`1000:451f`). There is no eight-character stop. A nine-character stem
  such as `SCENE02-1` overwrites the template extension, and the routine
  then appends `.TKE`, producing the path that failed.

The set picker fills that path from the same 13-byte directory records, so
a stem longer than eight characters is already outside what the game can
round-trip. The `xxxxxxxx` copy is what turns such a stem into a take name
the host rejects.

## SCN00.TKE

On startup the host rewrites the numbered-scene template in the unpacked
image from `VAULT\SCENE00.TKE` to `VAULT\SCN00.TKE` and points the digit
store two bytes earlier, at the new `00`. `SCN00` is five characters, so
the generated name is still 8.3 and two characters shorter than
`SCENE00.TKE`. Existing contest takes saved as `SCENE##.TKE` are a
different filename from `SCN##.TKE`. The `xxxxxxxx` template is unchanged,
and a set stem longer than eight characters still will not fit.
