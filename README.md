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
- Twelve profiles, see below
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
| Filter | `D` | Next setting of the noise filter for the sound |
| Help | `J` | Explain the item under the pointer |

Press `Y` in the main menu to change the appearance. Each item can be set back to the classic look, and the windows can be made movable again. The choices are stored in `par_appearance`; the format of the other `par_` files is unchanged.

## First start on Windows

1. The setup page opens. Choose **1 Receiver input**.
2. For a radio on a USB cable or with its loudspeaker output connected, choose **An ordinary radio, by its sound**. Click the input, usually *USB Audio CODEC*, then the loudspeaker of the computer.
3. Click a profile. The spectrum and waterfall open and reception starts.

An ordinary radio gives only its sound, so the spectrum is 6 kHz wide at most. To see a whole band you need an SDR receiver; choose **An SDR receiver** for that. Its settings are still asked for in the original text screens.

## Profiles

Press `P` in the main menu and choose what you want to receive. There are profiles for EME, weak CW, contest CW and SSB, CW and SSB at a noisy location, digital modes, MAP65, beacons, meteor scatter CW, FM and AM. Each profile keeps its own settings, noise filter and frequency, so you can switch between, for example, SSB and WSJT-X without changing anything.

The digital profile gives WSJT-X a flat sound from 200 to 4800 Hz in upper sideband, with constant gain and no noise blanker. The noise filter is locked off. Use a virtual audio cable as sound output.

## Noise filter

The button **Filter** has four settings:

| Setting | Use |
|---|---|
| off | The sound is not changed |
| hiss | Lowers steady background noise |
| SMPS/LED | Also lowers noise that follows the mains (50 or 60 Hz), as from power supplies, LED lamps and dimmers, and steady carriers. Carriers are left alone in CW |
| strong | The same, with more effect and more change of the sound |

The filter works only on the sound for the soundcard and on sound recordings. MAP65 and other programs that get their data through the network are not affected. Do not use it with a program that decodes the sound; use the digital profile there.

In tests with synthetic interference, SMPS/LED lowered pulses and carriers by 20 dB or more in the pauses of speech. It cannot recover signals below a steady, even noise. The filter delays the sound by 0.05 to 0.2 seconds.

## Install on Windows

Run `linrad-2026-setup.exe`. It installs for the current user, without administrator rights. The program is not signed, so Windows may show a warning. Uninstalling keeps your settings and recordings.

You can also copy the program folder anywhere you can write to. `help.lir` and `errors.lir` must stay next to the program.

Linrad starts without extra files. Soundcards through the normal Windows driver, network receivers and recordings need none. Other receivers need the DLL file of their driver, for example `rtlsdr.dll` for an RTL-SDR. Put it in the folder `dll` next to the program. The [Linrad DLL package](http://sm5bsz.com/dll.htm) has most of them and works as it is, and an installed SDRplay API is found by itself.

Recordings are saved in the folder `recordings` next to the settings, not in `C:\linrad_data` or `/home/linrad_data` as in the original.

## Build

On Linux, with gcc, make, nasm and the X11 and Xext development files:

    git clone https://github.com/gobris/linrad-2026.git
    cd linrad-2026
    make linux
    cd build/linux
    ./xlinrad64

For Windows, cross-compiled on Linux with gcc-mingw-w64 and nasm:

    make windows

The program is in `build/windows`. `make installer` also makes a setup program, `build/linrad-2026-setup.exe`. It needs NSIS.

## Status

Tested with synthetic recordings on Linux: weak CW, normal CW, SSB, FM and AM, and weak CW with two receive channels. The Windows version was tested under Wine in weak CW. Not yet tested with live SDR hardware, sound output, MAP65 or on a real Windows computer. TX is untested.

Known issues:

- The window cannot be resized with the mouse. Change the size in the setup wizard or with `S` in the main menu.
- Zoom and scroll still run inside the processing thread. They took about 5 ms in the test, which the input buffers cover.
- The noise filter has only been tested with synthetic signals.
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

The FFT, noise blanker and mixer source files have the same content as in the original. In `src/dsp`, only `rxout.c` is changed: it calls the noise filter on the way to the soundcard.

## Credits

- Leif Åsbrink, SM5BSZ, author of Linrad. The original is at [SourceForge](https://sourceforge.net/projects/linrad/)
- Franco Venturi, K4VZ, author of the SDRplay API 3 driver. He also keeps the [GitHub copy](https://github.com/fventuri/linrad) this version started from, so most commits with Linrad code in the history carry his name although the code is by SM5BSZ
- TA2NC, Linrad 2026

The display changes were written with the help of Claude, an AI assistant by Anthropic.

## License

MIT, the same as Linrad. See [LICENSE](LICENSE). Some files that came with Linrad have other terms, among them GPL, LGPL and BSD. They are listed in [licenses/THIRD-PARTY-NOTICES.md](licenses/THIRD-PARTY-NOTICES.md); keep that file and the license files with any copy you distribute.
