# Third-party notices

Linrad 2026 as a whole follows the MIT license in [LICENSE](../LICENSE), but some files that came with Linrad carry other notices. The files are in `src/`, `third_party/` and `upstream-build/`. The notice in each file applies to that file. This list was made by searching the source for copyright notices. If something is missing or wrong, please open an issue.

## MIT license

| Files | Copyright |
|---|---|
| Linrad, all files not listed elsewhere | Leif Åsbrink, SM5BSZ |
| `src/gui`, `src/engine`, `src/modern`, `tools/make_modern_fonts.py`, changes of 2026 | TA2NC and Linrad 2026 contributors |
| Dear ImGui, `third_party/imgui` ([LICENSE-DearImGui.txt](LICENSE-DearImGui.txt)) | 2014-2024 Omar Cornut |
| miniaudio, `third_party/miniaudio` ([LICENSE-miniaudio.txt](LICENSE-miniaudio.txt)), public domain or MIT-0 | David Reid |
| `sdrplay3.c` | 2022 Franco Venturi, K4VZ |
| `sdrplay2.c` | 2019 Davide Gerhard, IV3CVE |
| `fcdpp.c`, `fcdpp.h` | 2013 Mike J. Keehan |
| `users_panadapter.c`, `users_panadapter_ex.c` | 2016 Daniel Estévez |
| `oclprogs.c`, `oclprogs.h`, `httpd.c`, `httpd.h`, `hmain.c`, `web_gui.html`, `CMakeLists*.txt` | 2013-2015 Jürgen Kahrs |

## Other terms

| Files | Copyright | Terms |
|---|---|---|
| `hid.c`, declarations copied from the Linux kernel HID header | Andreas Gal, Vojtech Pavlik, Jiri Kosina | GPL version 2 or later |
| `ft245.c.in`, a separate Linux kernel module that is not part of the Linrad program | 2004-2006 Robin Cutshaw | GPL version 2 or later |
| `semaphore.h`, from Pthreads-win32 | John E. Bossom and contributors | LGPL version 2 or later |
| `hidapi.h`, `hidwin.c`, `hidmac.c`, parts of `hid.c` (HIDAPI) | 2009-2010 Alan Ott, Signal 11 Software | GPL 3, BSD or the original HIDAPI license, chosen by the user |
| `airspy.c`, `airspyhf.c`, headers of the Airspy libraries | see below | 3-clause BSD |
| `gifsave.c` | Sverre H. Huseby | no license text in the file |
| `g31ddcapi.h`, WinRadio API header | not stated | no license text in the file |
| GLFW, `third_party/glfw` | 2002-2006 Marcus Geelnard, 2006-2019 Camilla Löwy | zlib, [LICENSE-GLFW.txt](LICENSE-GLFW.txt) |
| `font_roboto.h`, the font Roboto Medium | Google | Apache 2.0, [LICENSE-Roboto.txt](LICENSE-Roboto.txt) |
| `modern_fonts.h`, rendered from DejaVu Sans Mono | Bitstream, Inc. and DejaVu contributors | [LICENSE-DejaVu.txt](LICENSE-DejaVu.txt) |

Contributions by W3SZ (`users_w3sz.c`) and Ulf, SM0LCB (part of `lsetad.c`) are credited in the source.

## Original HIDAPI license

```
Copyright 2009, Alan Ott, Signal 11 Software.
All Rights Reserved.

This software may be used by anyone for any reason so
long as the copyright notice in the source files
remains intact.
```

## Airspy (`airspy.c`)

```
Copyright (c) 2012, Jared Boone <jared@sharebrained.com>
Copyright (c) 2013, Michael Ossmann <mike@ossmann.com>
Copyright (c) 2013/2014, Benjamin Vernoux <bvernoux@airspy.com>
Copyright (C) 2013/2014, Youssef Touil <youssef@airspy.com>

All rights reserved.

Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:

  Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
  Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the
 documentation and/or other materials provided with the distribution.
  Neither the name of AirSpy nor the names of its contributors may be used to endorse or promote products derived from this software
 without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

## Airspy HF+ (`airspyhf.c`)

```
Copyright (c) 2013-2018, Youssef Touil <youssef@airspy.com>
Copyright (c) 2013-2017, Ian Gilmour <ian@sdrsharp.com>
Copyright (c) 2013-2017, Benjamin Vernoux <bvernoux@airspy.com>
Copyright (c) 2013, Michael Ossmann <mike@ossmann.com>
Copyright (c) 2012, Jared Boone <jared@sharebrained.com>

All rights reserved.

Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:

  Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
  Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the
  documentation and/or other materials provided with the distribution.
  Neither the name of Airspy HF+ nor the names of its contributors may be used to endorse or promote products derived from this software
  without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```
