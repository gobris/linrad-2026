# Linrad 2026

An unofficial build of [Linrad](http://sm5bsz.com/linuxdsp/linrad.htm), the SDR receiver by Leif Åsbrink, SM5BSZ, with a readable, modern display. The signal processing is unchanged.

![Receiver with the new display](docs/images/receiver.png)

<details><summary>Main menu, setup wizard and the original display</summary>

![Main menu](docs/images/menu.png)

![Setup wizard, choice of operating mode](docs/images/profiles.png)

The same recording in the original Linrad:

![Original display](docs/images/receiver-original.png)

</details>

Based on [fventuri/linrad](https://github.com/fventuri/linrad), 06.00pre rev 1099. The original README is in [docs/upstream](docs/upstream/README.md). Please report problems with this version here, not to the Linrad author.

## What is different

**Display**

- Waterfall with 128 colours in five palettes, instead of 23 colours
- Connected, filled spectrum curve instead of single dots
- Anti-aliased text in four sizes
- Waterfall zero set from the noise floor when reception starts
- No blurred window on Windows with display scaling

**Setup**

- The setup wizard opens at the first start, and with `Q` in the main menu. It covers the receiver, sound, window size and appearance.
- Nine ready-made operating modes, among them EME and weak CW, contest CW and SSB, meteor scatter and a source for MAP65
- Menus and Yes/No questions can be clicked. The parameter list explains each parameter.

**Mouse**

- The windows have fixed places that follow the window size. A click can no longer move or resize a window by mistake.
- Toolbar for the common commands, a hint line for the item under the pointer, and a frequency and level readout

**Signal processing comes first**

- The spectrum is drawn from a copy, so processing does not wait for the drawing. The screen thread has lower priority (Linux and Windows).
- While you drag to select a frequency, the current station continues until the mouse stands still or the button is released.
- A lock-up of the baseband after fast clicking, also present in the original, is detected and released.
- If the automatic noise blanker removes everything because the input level is high, its limit is raised until it works again.

## Receiving

| Action | Result |
|---|---|
| Click in the spectrum or waterfall | Listen to that frequency |
| Wheel over the spectrum or waterfall | Zoom around the station |
| Drag the frequency scale | Scroll |
| Wheel over the two numbers to the right of the waterfall | Waterfall gain and zero |

| Toolbar | Key | |
|---|---|---|
| Menu | `X` | Back to the menu |
| Colours | `P` | Next waterfall palette |
| Peak | `H` | Peak hold on or off |
| Level | `L` | Set the waterfall zero from the noise floor |
| Zoom +, Zoom - | `I`, `O` | Zoom around the station |
| Full | `K` | Show the whole band |
| Rec IQ | `S` | Record the input |
| Rec audio | `W` | Record the sound |
| Help | `J` | Explain the item under the pointer |

Press `Y` in the main menu to change the appearance. Each item can be set back to the classic look, and the windows can be made movable again. The choices are stored in `par_appearance`; the format of the other `par_` files is unchanged.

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

Tested with synthetic recordings on Linux: weak CW, normal CW, SSB, FM and AM, and weak CW with two receive channels. The Windows version was tested under Wine in weak CW. Not yet tested with live SDR hardware, sound output, MAP65 or on a real Windows computer. TX is untested.

Known issues:

- The window cannot be resized with the mouse. Change the size in the setup wizard or with `S` in the main menu.
- Zoom and scroll still run inside the processing thread. They took about 5 ms in the test, which the input buffers cover.
- A new frequency restarts the narrow filters, so the sound is interrupted briefly, as in the original.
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
