# ps2-psx-router

A tiny PlayStation 2 ELF that detects whether it is running on a **retail PS2** or on a
**Sony PSX (DESR)** and launches a different program for each console.

It was made for a single SD card on an MMCE device (sd2psx / sd2psXtd, MemCard PRO 2…)
shared by a PS2 and a PSX, booted by [PS2BBL](https://github.com/israpps/PlayStation2-Basic-BootLoader).
PS2BBL reads one menu from the SD card on both consoles. The router lets each menu entry
open a console-specific app with its own settings, so a PS2 setting never breaks the PSX
and vice versa. Nothing has to be stored inside the boot memory card.

[Português](README.pt-BR.md)

> **Status:** builds cleanly; **not yet tested on real hardware**. Please report results.

## How it works

1. PS2BBL (or any launcher) starts `router/auto.elf`.
2. The router resets the IOP and loads SIO2MAN, iomanX, fileXio and
   [MMCEMAN](https://github.com/ps2-mmce/mmceman) so it can read the SD card (`mmce0:/`, `mmce1:/`).
3. It checks for `rom0:PSXVER`, a file that only exists on the PSX boot ROM.
4. It reads an INI with **the same name as the ELF** (`auto.elf` → `auto.ini`, same folder).
5. It launches the first `PS2 =` or `PSX =` entry that exists. If none works it tries the
   `FALLBACK =` entries, then shows the error and returns to the console menu.

The launched program receives its own path as `argv[0]`, so loaders such as NHDDL or wOPL
find their config files next to their ELF as usual.

Because the INI name follows the ELF name, copy the same binary once per menu entry:

```
mmce0:/apps/router/auto.elf  + auto.ini    -> NHDDL for each console
mmce0:/apps/router/wopl.elf  + wopl.ini    -> wOPL for each console
```

## INI format

```ini
; auto.ini
PS2 = mmce?:/apps/NHDDL-PS2/nhddl.elf
PSX = mmce?:/apps/NHDDL-PSX/nhddl.elf
FALLBACK = mmce?:/apps/wLaunchELF/wLaunchELF.ELF

; VERBOSE = 1       ; show the detected console and the launched path (2 s pause)
; ERROR_DELAY = 5   ; seconds error messages stay on screen
```

| Key | Meaning |
|---|---|
| `PS2` | ELF to start on a retail PS2. May repeat; tried in order (up to 8). |
| `PSX` | ELF to start on a PSX (DESR). May repeat; tried in order. |
| `FALLBACK` | Tried when every entry for the current console failed. |
| `VERBOSE` | `1` shows what is happening. Default `0` (silent unless there is an error). |
| `ERROR_DELAY` | Seconds to keep errors on screen. Default `5`. |

Paths: `mmce0:/`, `mmce1:/`, `mc0:/`, `mc1:/`, plus `mmce?:/` and `mc?:/`, which try the slot
the router was started from first. Comments start with `;` or `#`.

## Example: PS2BBL menu shared by both consoles

`mmce?:/PS2BBL/PS2BBL.INI` (see [examples/](examples)):

```ini
LK_AUTO_E1 = mmce?:/apps/router/auto.elf
LK_AUTO_E2 = mmce?:/apps/wLaunchELF/wLaunchELF.ELF
LK_L1_E1   = mmce?:/apps/router/wopl.elf
LK_R1_E1   = mmce?:/apps/wLaunchELF/wLaunchELF.ELF
```

Entries that are the same on both consoles (wLaunchELF, disc boot…) can point straight at the
app; only console-specific ones need the router.

Requirements: the PS2BBL build on the boot card must support MMCE (it must be able to open
`mmce?:/` paths), on the PSX as well as on the PS2.

## Download

Prebuilt `router.elf` and a ready-to-copy zip are attached to each
[release](../../releases) and to every CI run.

## Building

Uses the official [ps2dev](https://hub.docker.com/r/ps2dev/ps2dev) container. `make` downloads
`mmceman.irx` from the [ps2-mmce/mmceman](https://github.com/ps2-mmce/mmceman) releases.

```powershell
# Windows, WSL containers
.\build.ps1
```

```sh
# Linux / macOS with docker or podman
./build.sh
```

Output: `build/router.elf` (packed with ps2-packer).

## Credits

- [PS2SDK](https://github.com/ps2dev/ps2sdk): IOP modules, ELF loader.
- [MMCEMAN](https://github.com/ps2-mmce/mmceman) (MIT): MMCE file system access.
- PS2BBL by El_isra, for the boot flow this tool was designed around.
- PSX detection via `rom0:PSXVER`, as used by the FreeMcBoot installer.

## License

MIT, see [LICENSE](LICENSE).
