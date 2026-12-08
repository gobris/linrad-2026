# Source folders

| Folder | Contents |
|---|---|
| `modern/` | New code of Linrad 2026: `modern_ui.c` colours, fonts and main menu, `modern_rx.c` layout, toolbar and mouse, `modern_setup.c` wizard and profiles, `modern_nr.c` noise filter for the sound, `modern_sound.c` choice of soundcard on Windows |
| `display/` | Graph windows and screen drawing |
| `ui/` | Menus, help, keyboard, mouse, EME functions, parameter handling |
| `dsp/` | FFTs, noise blanker, mixers, filters, calibration, demodulation, CW decoding |
| `asm/` | Assembly versions of the FFTs and other fast routines |
| `hardware/` | Drivers for SDR hardware and USB |
| `audio/` | Soundcards: ALSA, PortAudio, device setup |
| `network/` | Network input and output, unfinished web server |
| `tx/` | Transmit side |
| `platform/` | Start-up, threads and windows for Linux and Windows |
| `include/` | Shared header files |
| `extras/` | User extensions from the original Linrad |
| `utilities/` | Small stand-alone test and simulation programs |
| `data/` | Files the program reads: help and error texts |

File names are unchanged from the original Linrad, and each name occurs only once. `#include` lines have no folder names because the build collects all files in one folder first, see the [Makefile](../Makefile).
