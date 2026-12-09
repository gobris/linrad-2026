# Linrad 2026

Version 0.7.3. See [CHANGELOG.md](CHANGELOG.md).

An unofficial version of [Linrad](http://sm5bsz.com/linuxdsp/linrad.htm), the SDR receiver by Leif Åsbrink, SM5BSZ, with a new user interface. The signal processing is the original one.

![Receiver window](docs/images/receiver.png)

![Choosing what is connected](docs/images/new-receiver.png)

Based on [fventuri/linrad](https://github.com/fventuri/linrad), 06.00pre rev 1099. The original README is in [docs/upstream](docs/upstream/README.md). Please report problems with this version here, not to the Linrad author.

## How it works

There are two programs. `linrad-2026` is the window you see. `linrad-engine` is the original Linrad without a window. They exchange settings and the spectrum through shared memory, and neither waits for the other, so reception continues when the window is slow or frozen.

The original text screens are not shown. When a receiver needs to be set up, the questions of the original driver code appear as normal dialogs.

## Install on Windows

Download `linrad-2026-setup.exe` from the latest release on the [Releases](https://github.com/gobris/linrad-2026/releases) page and run it. It installs for the current user, without administrator rights. The program is not signed, so Windows may show a warning. Uninstalling keeps your settings and recordings.

## First start

A window asks four things:

1. **What is connected**

   | Choice | For |
   |---|---|
   | A radio, by its sound | IC-705, FT-991, TS-590 and others, by USB or loudspeaker output. The spectrum is only as wide as the sound |
   | An SDR receiver | RTL-SDR, Airspy, Airspy HF+, SDRplay, Perseus, SDR-14, SDR-IQ, SDR-IP, CloudIQ, Afedri, OpenHPSDR, bladeRF, Excalibur, Mirics, ELAD FDM-S1 (Linux), PCIe-9842, ExtIO |
   | A radio with 12 kHz IF on USB | Radios that can send their IF instead of sound, as the IC-705. The band around the frequency of the radio is shown |
   | I/Q on a soundcard | SoftRock and similar receivers |
   | Another computer | Data that another Linrad sends on the network |
   | A recording | WAV files, and recordings of the input made by Linrad |

2. **The input**: the device, and the questions that belong to it
3. **What you want to do**: SSB and CW, noisy place, contest, weak CW and EME, beacons, WSJT-X, meteor scatter, AM, FM. This sets mode, filter, AGC, noise filter and display. You can change each of them later
4. **The loudspeaker and a name**

An SDR receiver needs the library of its driver. On Windows, put the 64 bit DLL in the folder `dll` next to the program, for example `rtlsdr.dll`. The [Linrad DLL package](http://sm5bsz.com/dll.htm) has most of them, and an installed SDRplay API is found by itself. If the library is missing, the program tells you its name.

## Configurations

Each configuration has its own receiver, mode, frequency, filters, display and original Linrad parameters. Change between them in the menu **Configuration** or at the top of the panel. There you can also make, copy, rename and delete them.

If a start fails after a change, the program offers to go back to the settings that worked the last time.

## Basic, Advanced, Expert

Choose in the menu **View**.

| Level | Shows |
|---|---|
| Basic | What is needed to listen |
| Advanced | Also AGC speed, blanker level, spectrum settings, recording of the input, network output and transverters |
| Expert | Also AGC times, and all parameters of the original Linrad with their normal value, limits and explanation |

## Receiving

| Action | Result |
|---|---|
| Click | Listen to that frequency |
| Wheel | Zoom |
| Ctrl and wheel, or left and right | Tune in steps |
| Drag | Move the band sideways |
| Drag the blue field or its edges | Tune, or change the filter |
| Wheel on a digit of the frequency | Change that digit |
| `F` | Type a frequency |
| Space, `M`, `F1` | Start and stop, mute, help |

With an SDR receiver that Linrad can tune, a frequency outside of the band moves the receiver there.

The filter can be set with the buttons, by dragging its edges in the spectrum, or by typing the lower and upper edge in the panel. The panel also shows the input with its format, and lets you change the sound output.

**Delay.** Settings > Sound > **Sound path**. *Quick*: short transforms, and the sound is played by Linrad 2026 through a buffer that adapts; about 0.1 to 0.3 s. *Steady*: as the original Linrad, finer spectrum, but on Windows 3 s or more. **Help > Delay diagnostics** measures the delay with a short beep pattern and shows where the sound waits.

**DIG** is for WSJT-X and similar programs. The sound is flat and has constant gain, and the noise filter and the blanker are off. Use a virtual audio cable as sound output. With a synthetic FT8 recording, the sound gave 7.0 decodes per period, compared with 7.2 without Linrad.

## The original windows

**View > Original windows** opens the windows of the original Linrad next to the new display: baseband, high resolution and blanker, S-meter, coherent and oscilloscope, frequency control, and AFC, polarization and EME when they are in use. They are drawn by Linrad itself and work as in the original: buttons can be clicked, and numbers typed where the original asks for them. Changes of AGC and blanker there also appear in the panel. Only digits, point, sign, Enter and the correction keys are passed on, so no key can leave the receive mode by mistake.

![Original windows](docs/images/original-windows.png)

## Noise filter

| Setting | Use |
|---|---|
| Off | The sound is not changed |
| Hiss | Lowers steady background noise |
| SMPS/LED | Also lowers noise that follows the mains (50 or 60 Hz), as from power supplies, LED lamps and dimmers, and steady carriers. Carriers are left alone in CW |
| Strong | The same, with more effect and more change of the sound |

The filter works only on the sound for the soundcard and on sound recordings. Data on the network are not affected. In tests with synthetic interference, SMPS/LED lowered pulses and carriers by 20 dB or more in the pauses of speech. It cannot recover signals below a steady, even noise. The sound is delayed by 0.05 to 0.2 seconds.

## Recordings

**Sound** records what you hear as WAV. **Input** records the whole band in the `.raw` format of Linrad. A small `.ini` file next to each recording holds frequency, mode and time. **File > Open recording** uses it. For WAV files from other programs, the frequency is read from the file or its name, if it is there.

Settings and recordings are in `%LOCALAPPDATA%\Linrad 2026 data` on Windows and `~/.local/share/linrad-2026` on Linux.

## Reporting a problem

Use **Help > Copy diagnostics** and paste the text into an issue. It has the input, its format and level, the mode and changed parameters. It has no folder names.

## Build

On Debian or Ubuntu:

    sudo apt install make gcc g++ nasm libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev
    git clone https://github.com/gobris/linrad-2026.git
    cd linrad-2026
    make linux
    build/linux/linrad-2026

For Windows, cross-compiled on Linux with `gcc-mingw-w64` and `g++-mingw-w64-x86-64`:

    make windows

`make installer` also makes the setup program, `build/linrad-2026-setup.exe`. It needs NSIS.

### Releases

They are made by CI. To make one, give `VERSION` a new number and add a section `## <number> (<date>)` at the top of `CHANGELOG.md`, then push to `main`. When the builds and the stress test have passed, CI makes the tag (the plain number, for example `0.7.3`), the release with that section of the changelog as its text, and attaches the Windows setup, the Windows and Linux zip files and their SHA-256 sums. A push that leaves `VERSION` as it is only builds and tests.

## Status

Tested on Linux and under Wine, with synthetic signals:

| Input | Tested with |
|---|---|
| Radio sound, 12 kHz IF, I/Q on a soundcard | Virtual soundcards under Wine |
| RTL-SDR, tuning, gain, transverter | A replacement for the driver library, not a real dongle |
| Network | Two copies on one computer, 16 bit raw data |
| Recordings | WAV and `.raw` |

**Not tested:** real SDR receivers of any kind, a real radio, a real Windows computer, two receive channels, sound input and output on Linux, MAP65.

Known issues:

- There is no transmit side in the new interface.
- A change between SSB/CW/DIG, AM and FM restarts the receiver and takes a few seconds.
- On Linux, soundcards are chosen with the questions of the original program.
- Opening a recording from the menu needs `zenity` on Linux. You can also type the path, or give the file on the command line.

The earlier interface inside the original program, with its twelve profiles, EME functions and calibration, can still be started with `linrad-engine --classic`. Memory checking found a buffer overflow in its radar mode, in the original `radar.c`.

## Folders

| Folder | Contents |
|---|---|
| [`src/`](src) | Source code by function. The new interface is in [`src/gui/`](src/gui), its connection to Linrad in [`src/engine/`](src/engine) |
| [`docs/`](docs) | Screenshots, plans, and the original Linrad documents in [`docs/upstream/`](docs/upstream) |
| [`installer/`](installer) | Setup program for Windows |
| [`licenses/`](licenses) | Notices for fonts and third-party code |
| [`third_party/`](third_party) | Dear ImGui and GLFW |
| [`tools/`](tools) | Script that generates the font data of the classic interface |
| [`upstream-build/`](upstream-build) | Original configure script and makefiles, used by the main `Makefile` |

The FFT, noise blanker and mixer source files have the same content as in the original. In `src/dsp`, only `rxout.c` is changed: it calls the noise filter and the volume control on the way to the soundcard.

## Credits

- Leif Åsbrink, SM5BSZ, author of Linrad. The original is at [SourceForge](https://sourceforge.net/projects/linrad/)
- Franco Venturi, K4VZ, author of the SDRplay API 3 driver. He also keeps the [GitHub copy](https://github.com/fventuri/linrad) this version started from, so most commits with Linrad code in the history carry his name although the code is by SM5BSZ
- TA2NC, Linrad 2026

The new interface was written with the help of Claude, an AI assistant by Anthropic. It uses [Dear ImGui](https://github.com/ocornut/imgui), [GLFW](https://www.glfw.org) and the font Roboto.

## License

MIT, the same as Linrad. See [LICENSE](LICENSE). Some files that came with Linrad have other terms, among them GPL, LGPL and BSD. They are listed in [licenses/THIRD-PARTY-NOTICES.md](licenses/THIRD-PARTY-NOTICES.md); keep that file and the license files with any copy you distribute.
