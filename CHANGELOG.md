# Changes

Linrad 2026 has its own version numbers. The Linrad code it contains is 06.00pre rev 1099 by SM5BSZ. The version is in the file [VERSION](VERSION), in **Help > About** and in **Help > Copy diagnostics**.

## 0.7.3 (2026-12-09)

- **Pulse blanker in DIG, as a choice.** Until now DIG always turned the blanker off. It works before the FFTs, so it also cleans what WSJT-X and other programs get through a virtual sound card, for example pulses from switch mode power supplies. In DIG it has a setting of its own, off at first, with its level; the setting of the voice modes is not changed by it. Watch the blanker % in the diagnostics: more than a few % cuts parts of the signals too. With the sound of a radio such as the IC-705, the noise blanker of the radio works on a wider band and is usually better against pulses; this one is for what is left.
- **Releases are made by themselves.** CI makes the tag, the release and its files when `VERSION` on `main` has a new number, after the builds and the stress test passed. See "Releases" in the README.

## 0.7.2 (2026-12-09)

First stress tests on the real Windows computer (0.7.0, Plantronics USB headset, test recording as input, so the sound card input was not used):

| | Minutes | Gaps after 30 s | Delay tests | Longest wait for new sound |
|---|---|---|---|---|
| Quick | 11 | 2 | 530, 410 ms | 320 ms |
| Low delay | 5 | 7 | 440 ms | 669 ms |

The callbacks were short (at most 0.34 ms) and the engine used under 1 % of the processor. Most of the time the engine gave sound every 65 to 100 ms, as on Linux, but once or twice a minute it stopped for 0.27 to 0.67 s. The player had lowered its buffer after 30 s without a long wait, and the next long wait emptied it. On Linux these waits did not come. The engine has no visible window, and Windows slows such processes down to save power (a coarse timer, the slow cores).

- **Windows:** the engine, the interface and the stress test turn the power throttling off for themselves (`SetProcessInformation`, `ProcessPowerThrottling`), ask for a 1 ms timer (`timeBeginPeriod(1)`), and the engine runs at "above normal" priority. Only how Windows runs the program changes.
- **Player:** remembers the longest wait for 2 minutes instead of 30 s.
- Stress test: no delay test is started that can not end before the run.

To be confirmed on the Windows computer.

## 0.7.1 (2026-12-09)

- **Help in the original windows:** when the mouse rests on a part of an original window (View > Original windows), its help text from the original Linrad is shown, as F1 showed it there. The engine finds the number of the text with the original help routines (`help_on_baseband_graph()` and the others), so it is right for each box and mode; the interface reads it from `help.lir`.
- Stress test: a line for each minute, also when the second of the full minute was missed.

## 0.7.0 (2026-12-09)

From issue #1 (synchronization of the sound ring, long tests).

- **Sound ring:** atomic release store and acquire load of the counter, checked at compile time to be lock-free and aligned; the protocol is written in `engine_shared.h`.
- **New: `linrad-2026-stress`**, a long test of the engine and the player without the window, with a CSV of each second and PASS/FAIL rules. It comes with the installer. See `docs/AUDIO_STRESS_TEST.md`. CI runs it for 3 minutes on every push.
- **Sound in lumps (found by the stress test):** in Quick the engine gave its sound every 170 to 340 ms, because mix2 waited for the next pass of the narrowband loop. The third FFT now wakes it (`fft3.c`), and the output blocks without a sound card are 10 ms instead of up to 85 ms (`ui.c` hook).
- **Player:** holds the buffer at the longest wait for the engine in the last 30 s plus a margin, measured, instead of growing after gaps; old sound far above that is skipped. Callback time, late callbacks, skips and the longest wait are measured and shown in the diagnostics report.

| Linux, null output, 4 min | Before | After |
|---|---|---|
| Quick: gaps after 30 s | 8 to 15 | 0 |
| Quick: delay | 370 to 510 ms, varying | 500 ms, the same in each test |
| Low delay: gaps / delay | | 0 / 260 to 270 ms |

The delay of Quick is now a little higher than the best moments before, as the buffer covers the longest wait of the engine instead of failing at it. Low delay is the choice for the shortest delay.

## 0.6.2 (2026-12-09)

From the code review in `docs/CODE_REVIEW_2026-12-09.md`:
- The sound callback no longer writes a log file. It ran when `LINRAD_AUDIO_LOG` was set, and file access in the sound thread can cause gaps. The delay diagnostics show the same values from outside the callback.
- The shared sound buffer has explicit memory order: the engine writes the samples, then a release fence, then the count; the player reads the count, then an acquire fence, then the samples.

## 0.6.1 (2026-12-09)

Measured on the real Windows computer with 0.6.0: Steady 3.8 s (1.2 s between the FFTs, 0.3 to 0.4 s baseband, 0.65 s Linrad's sound buffer, 1.34 s the Windows buffers). Quick 0.42 to 0.56 s, of which the player buffer was 0.25 to 0.32 s after 1 to 4 gaps.

- **Player:** after a gap the buffer grows by one block and one driver period, not by half. Gaps in the first 3 s, from the start of the engine and the driver, do not make it grow. It shrinks after 5 s without gaps instead of 10, checked every 2 s. Base 40 ms instead of 60.
- **Quick:** Linrad keeps 50 ms against gaps instead of 100, as the player has its own buffer. Low delay 20 ms as before.
- **Delay diagnostics:** the sound path is shown at the top of the window; the report says "Low delay on/off" and when a test is still running.
- **Sound of a radio:** the filter can be moved over the sound by dragging the blue field, in 1 Hz steps. A click beside it, or "Move the filter here" on the right button, puts its middle there. The edges move in 1 Hz steps (10 Hz before), and the engine follows while dragging.

## 0.6.0 (2026-12-09)

**Problem:** on a real Windows computer the sound still came 3 to 4 s after the picture, with Quick as well as with Steady.

**Causes, found with the new delay diagnostics:**
1. **The second FFT was not emptied.** Linrad 2026 always turns the second FFT on (for the noise filter and the blanker). When it is on, the original loop gave the mixer one second transform per pass (`if` in `wcw.c`), while for the first FFT it gives all that wait (`while`). With the original long transforms (0.68 s) one per pass was enough. With the short transforms of Quick they came faster than they were used, and the delay grew by seconds within a minute. Under Wine it went from 1.3 s to 3.9 s in a minute.
2. **The third FFT was still long.** Its size follows the "bandwidth" of the baseband window (5.6 Hz in older settings) and the width of that window in pixels, which made blocks of 0.17 to 0.7 s.
3. **Steady is long by design:** in a Steady test 1.2 to 1.5 s waited between the FFTs, 0.7 s in the third FFT and 1.1 to 1.3 s in the sound buffers of Windows, 3.1 to 3.8 s together.

**Fixes:**
- `wcw.c`: the waiting second transforms are all given to the mixer, as for the first FFT. Only the order of the work changes, not the signal processing.
- Quick: the third FFT gets blocks of about 50 ms (25 ms with Low delay), resolution 20 Hz (40 Hz). Steady keeps the fine resolution, and goes back to it if a Quick start changed it.
- Device names: a name saved from the older list of Windows (cut at 31 letters) is found again, no more "(not connected)".

**New: Help > Delay diagnostics.**
- **Measure** adds a tone that goes on and off in a random pattern to the input, at the frequency that is listened to, for 4 s (8 s with long transforms). The pattern is found in the sound by frequency and time, so AGC, clipping and noise do not matter. The result shows the delay in the engine and in the player or sound card separately.
- **Parts**: what waits where, as the original Linrad counts it on its own timing screen (`make_timing_info`), once a second.
- **Copy report** copies it with the other diagnostics.

**Measured (Linux, file input, engine and player):**

| | Before | After |
|---|---|---|
| Quick | 0.74 s, growing with the blanker on | 0.18 s |
| Quick with Low delay | | 0.08 s |
| Steady (without the Windows sound buffers) | 0.73 s | 0.73 s |

Under Wine with virtual sound cards, Quick measured 0.61 to 0.65 s, of which the player buffer was 0.26 to 0.28 s, because Wine delivers the input unevenly. The test checks itself: 0.4 s more queue gives 0.39 to 0.40 s more measured delay, with AGC on or off. **Not working yet:** with Steady under Wine the test does not find its tone, because Wine plays the original output unevenly; the parts are shown.

The tone is added to the input data inside the program, so delays before that (the antenna side, the converters of the sound card) are not in the result.

## 0.5.0 — 2026-12-09

**Problem:** On a real Windows computer the sound came 2 to 3 seconds after the picture (reported with a Plantronics headset, radio sound at 12 kHz). Under Wine, where it was tested, it was 0.3 to 0.45 s, so it was not seen before.

**Causes:**
- The sound waited for the second FFT. For a radio at 12 kHz its blocks were 0.68 s, and the sound came in pieces of up to 1.4 s.
- The original sound output keeps the delay it has at the start constant, on purpose. Windows holds about 0.7 s of queued sound until it is played. Wine plays it at once, which is why the test did not show it.

**Fixes:**
- **Sound path, Quick (normal):** the engine gives its sound to the interface through shared memory instead of the soundcard. The interface plays it with miniaudio (WASAPI on Windows, PulseAudio or ALSA on Linux) through a buffer that adapts: it grows after a gap and shrinks when it has been larger than needed. The clocks of input and output are never quite the same, so it plays up to 2 % faster or slower to keep the buffer level. Except for narrow CW (EME, beacons), Linrad uses short transforms: the first FFT block is about 40 ms, or 20 ms with **Low delay**, and the second FFT is as short as the first. Sound comes every 0.09 to 0.17 s instead of 0.7 to 1.4 s. The spectrum of a 12 kHz radio sound has 25 Hz instead of 8 Hz resolution.
- **Sound path, Steady:** as the original Linrad, with its own soundcard output and long transforms. For when Quick has gaps. Windows only; on Linux Steady uses the long transforms with the new player.
- The status line shows the sound buffer in ms and the number of gaps; the diagnostics show the sound path too.
- Sound output works on Linux, chosen from a list like on Windows.

**Measured under Wine with virtual soundcards.** Delay from radio sound to loudspeaker 0.09 to 0.35 s with Quick. Wine delivers the input unevenly (its rate varied between 0.98 and 1.004 of nominal within a minute), and both paths had gaps there:

| | Gaps or silence |
|---|---|
| Long transforms, original output (0.4.0) | 0 %, but 2 to 3 s delay on real Windows |
| Long transforms, new player | 53 % |
| Short transforms, original output | 17 % |
| Short transforms, new player (Quick) | 8 % |

Through the engine alone (Linux, no soundcard), speech is the same with short and long transforms (envelope similarity 0.86 for both). **Not yet tested on a real Windows computer; which path should be the default is decided after that test.**

An earlier attempt in this version limited the queue of the original Windows output and dropped old baseband samples. It made the sound irregular under Wine and was removed.

## 0.4.0 — 2026-12-09

- **FM crashed the engine.** The interface turned on the AGC, but the original Linrad has no AGC memory in FM. The engine now leaves the AGC off in FM. Tested with an FM test signal on I/Q and on a 12 kHz IF: 1 kHz tone comes out clean.
- With **radio sound**, FM and AM are not offered on purpose: the radio has already demodulated the sound and its filter is about 3 kHz wide. Use FM on the radio, or the 12 kHz IF input.
- Panel: **Input and output**, with the input format and a list for the sound output (also for a virtual cable to WSJT-X or MSHV).
- Filter edges and width can be typed or dragged in the panel, not only chosen from four buttons.
- **View > Original windows**: baseband, high resolution and blanker, S-meter, coherent, frequency control, and AFC, polarization and EME when used. They are drawn by Linrad itself on its hidden screen; clicks and number entry are passed back. On Windows the mouse had to be passed the way the Windows message loop does, otherwise clicks did nothing.
- AGC and blanker are sent to the engine only when changed in the panel, so the original windows can change them too, and the panel follows.
- A WAV recording without its own frequency used a different frequency inside the engine than in the display. Fixed.
- Windows Defender reported the 0.4.0 installer once. The program is not signed. The SHA-256 of each installer is given when it is sent.

## 0.3.0 — 2026-12-08

- New program `linrad-2026` with its own window, menus and dialogs. The original Linrad runs without a window as `linrad-engine`. They share memory and do not wait for each other.
- All inputs: radio sound, 12 kHz IF, I/Q on a soundcard, SDR receivers with the questions of the original drivers as dialogs, network, WAV and `.raw` recordings.
- Named configurations, each in a folder of its own. Save as, rename, delete. A failed start offers to go back to the last settings that worked.
- Setup by task, levels Basic, Advanced and Expert. Expert shows all original parameters with limits and help.
- Status line, **Copy diagnostics** without folder names, recordings with a note of frequency and mode.
- Fixes found on the way: a network slave socket was used after it was closed, and the original parameter files of a user with an old screen size broke the classic display.

## 0.2.0 — 2026-12-08

- Noise filter for the sound (hiss, SMPS/LED, strong). Digital modes are never filtered.
- Twelve built-in profiles, each mode starts with settings that fit the receiver.
- Choose radio and loudspeaker by clicking.

## 0.1.0 — 2026-12-08

- Modern display inside the original program: smooth waterfall, filled spectrum, new fonts and menus, setup wizard.
- Starts on Windows without the DLL package; installer without administrator rights.
