# Audio stress test

`linrad-2026-stress` runs the engine and the player of Linrad 2026 without the window, for as long as asked, and checks that the sound stays steady. It came from issue #1 and the code review of 2026-12-09.

It uses the Quick sound path, the one the player of Linrad 2026 plays. Steady uses the original Linrad output and is not covered.

## What it does

1. It writes a test recording if none is given: 120 s of "a" sounds of different lengths with pauses, over noise, 12 kHz mono. The engine plays it again and again, at the speed of real time.
2. It starts the engine with Voice (USB, 300 to 2700 Hz, AGC on, blanker ready) and tunes it to 1500 Hz.
3. It plays the sound on the chosen output, or on `null`, a device without a sound card that takes the samples in real time.
4. Every second it writes one line to a CSV file.
5. Every few minutes it runs the delay test of Help > Delay diagnostics (a beep pattern added to the input and found in the sound).
6. At the end it prints PASS or FAIL for each rule and writes the same text to `<csv>.result.txt`. The exit code is 0 when all passed, 1 when not, 2 when it could not run.

## How to run it

On Windows, in the folder where Linrad 2026 is installed (normally `C:\Program Files\Linrad 2026`), in a command window:

```
linrad-2026-stress.exe --list
linrad-2026-stress.exe --minutes 60 --output "Headset Earphone (Plantronics"
linrad-2026-stress.exe --minutes 60 --output "Headset Earphone (Plantronics" --low-delay
```

The name of the output can be its first letters. Put the CSV somewhere you can write, for example `--csv %USERPROFILE%\stress.csv`.

On Linux, from the build folder; the engine needs an X display, `xvfb-run` gives one on a computer without a screen:

```
./linrad-2026-stress --minutes 60
xvfb-run -a ./linrad-2026-stress --minutes 3 --wrap --measure-every 1
```

| Option | Meaning |
|---|---|
| `--minutes N` | how long, default 60 |
| `--output NAME` | sound output, or `null` (default) |
| `--input NAME` | a sound input instead of the test recording (Windows); the delay test still works, the input level does not matter |
| `--wav FILE` | your own recording, 12 kHz mono radio sound |
| `--low-delay` | Quick with Low delay |
| `--wrap` | the counters of the sound ring start 40 s before 2^32, so that the wrap is tested within the first minute instead of after 24 hours |
| `--measure-every M` | delay test every M minutes, the first after 1 minute; default 5 |
| `--csv FILE` | default `stress.csv` in the current folder |
| `--max-gaps N` | see the rules |
| `--list` | show the sound outputs and inputs |

## The rules

The first 30 s are not judged: the engine and the driver start then.

| Rule | PASS when |
|---|---|
| Engine ran to the end | the engine did not stop or report an error |
| Gaps | gaps after the first 30 s are at most `--max-gaps`; default 0 with `null`, else 1 for each 10 minutes |
| Player fell behind the ring | never (the player was never more than 3/4 of the ring behind the engine) |
| Late callbacks | no callback of the sound driver took more than half its period |
| Buffer | the sound waiting in the player was never more than 500 ms |
| Delay stays the same | all delay tests found their pattern, at least two, and the highest and lowest differ by at most 60 ms |
| Counters wrap (with `--wrap`) | the counter passed 2^32 and there was no gap in the 2 s after |

Information without a rule: the longest time without new sound from the engine (if a gap comes after a wait longer than the buffer, it came from the input or the engine, not the player), the lengths of the blocks, and the highest processor load of the engine.

## The CSV

| Column | Meaning |
|---|---|
| `time_s` | seconds since the start |
| `frames_written` | the counter of the engine; it wraps at 2^32 |
| `gaps`, `overruns` | since the start |
| `buffer_ms`, `buffer_max_ms` | sound waiting in the player now, and the highest in this second |
| `target_ms` | where the player holds the buffer |
| `driver_ms` | buffer of the sound driver |
| `speed` | playing speed, 0.98 to 1.02, follows the difference of the clocks |
| `callback_max_ms`, `callback_avg_ms`, `late_callbacks` | time in the callback of the sound driver |
| `engine_cpu` | processor load of the engine, % |
| `engine_parts_ms` | the parts of the delay as the original Linrad counts them |
| `delay_ms`, `match` | the latest delay test |
| `stall_ms` | the longest time without new sound from the engine in this second |
| `wait_ms` | the longest wait the player has seen in the last 2 minutes (30 s before 0.7.2); the buffer is held at this plus a margin |

## Results so far

Linux, `null` output, file input, 4 minutes each, version 0.7.0:

| | Gaps after 30 s | Delay | Longest wait for the engine | Highest buffer |
|---|---|---|---|---|
| Quick, `--wrap` | 0 | 500 ms in all 3 tests | 182 ms | 302 ms |
| Quick with Low delay | 0 | 260 to 270 ms | 127 ms | 178 ms |

Windows build under Wine, PulseAudio output, 3 minutes each:

| | Gaps after 30 s | Delay | Note |
|---|---|---|---|
| Quick | 0 | 420 ms in both tests | old sound skipped 6 times, all in the first 3 s |
| Quick with Low delay | 0 | 500 ms, then 280 ms | one wait of 347 ms for the input at 72 s; the player held a larger buffer for 30 s after it, so the rule "Delay stays the same" failed. Wine is known to give the input unevenly |

CI runs 3 minutes of Quick with `--wrap` on every push (Linux, `null`, up to 2 gaps allowed as the CI computers are shared), and keeps the CSV and the result as an artifact.

Windows computer, Plantronics USB headset, version 0.7.0, test recording as input:

| | Minutes | Gaps after 30 s | Delay tests | Longest wait for new sound |
|---|---|---|---|---|
| Quick | 11 | 2 | 530, 410 ms | 320 ms |
| Low delay | 5 | 7 | 440 ms | 669 ms |

The engine stopped for 0.27 to 0.67 s once or twice a minute; see the changelog of 0.7.2 for what was done about it.

Still to do: the same with 0.7.2, and an hour with each.
