# Linrad 2026

An unofficial build of [Linrad](http://sm5bsz.com/linuxdsp/linrad.htm), the SDR receiver by Leif Åsbrink, SM5BSZ, with a readable, modern display. The signal processing is unchanged.

![Receiver with the new display](docs/images/receiver.png)

<details><summary>Main menu and the original display</summary>

![Main menu](docs/images/menu.png)

The same recording in the original Linrad:

![Original display](docs/images/receiver-original.png)

</details>

Based on [fventuri/linrad](https://github.com/fventuri/linrad), 06.00pre rev 1099. The original README is in [docs/upstream](docs/upstream/README.md). Please report problems with this version here, not to the Linrad author.

## What is different

- Waterfall with 128 colours in five palettes, instead of 23 colours
- Connected, filled spectrum curve instead of single dots
- Anti-aliased text in four sizes
- Grouped main menu that works with mouse or keyboard
- Waterfall zero set once from the noise floor when reception starts
- No blurred window on Windows with display scaling

Press `Y` in the main menu to change the appearance. Each item can be set back to the classic look. The choices are stored in `par_appearance`; the format of the other `par_` files is unchanged.

## Build

On Linux, with gcc, make, nasm and the X11 and Xext development files:

    git clone https://github.com/gobris/linrad-2026.git
    cd linrad-2026
    make linux
    cd build/linux
    ./xlinrad64

For Windows, cross-compiled on Linux with gcc-mingw-w64 and nasm:

    make windows

Copy the folder `build/windows` to the Windows computer. `help.lir` and `errors.lir` must stay next to the program. The Windows program also needs the [Linrad DLL package](http://sm5bsz.com/dll.htm).

## Status

Tested with a synthetic I/Q recording on Linux and under Wine. Not yet tested with live SDR hardware, sound output, two receive channels or MAP65. TX is untested.

Known issues:

- The window cannot be resized with the mouse. Use `S` in the main menu.
- The high resolution graph of the second FFT is still drawn with dots.
- Memory checking found a buffer overflow in radar mode, in the original `radar.c`. Avoid radar mode for now.

## Folders

| Folder | Contents |
|---|---|
| [`src/`](src) | Source code by function. The new display code is in [`src/modern/`](src/modern) |
| [`docs/`](docs) | Screenshots, and the original Linrad documents in [`docs/upstream/`](docs/upstream) |
| [`licenses/`](licenses) | Notices for fonts and third-party code |
| [`tools/`](tools) | Script that generates the font data |
| [`upstream-build/`](upstream-build) | Original configure script and makefiles, used by the main `Makefile` |

The FFT, noise blanker, mixer and network source files have the same content as in the original.

## Credits

- Leif Åsbrink, SM5BSZ, author of Linrad
- Franco Venturi, K4VZ, maintainer of the GitHub version this is based on and author of the SDRplay API 3 driver
- TA2NC, Linrad 2026

The display changes were written with the help of Claude, an AI assistant by Anthropic.

## License

MIT, the same as Linrad. See [LICENSE](LICENSE). Some files that came with Linrad have other terms, among them GPL, LGPL and BSD. They are listed in [licenses/THIRD-PARTY-NOTICES.md](licenses/THIRD-PARTY-NOTICES.md); keep that file and the license files with any copy you distribute.
