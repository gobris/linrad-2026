# Linrad 2026 — Configurations, profiles, and a task-oriented UI

## Goal

Make Linrad easier to configure and switch between different receiving setups without removing its technical depth or changing its established signal-processing behavior.

A single installation may be used with several distinct setups—for example an IC-705 in Direct mode, an external SDR with dual-channel I/Q, a sound-card input, a network receiver, or recordings. Each setup may need different hardware/input parameters, channel interpretation, normal/reverse selection, sampling settings, and DSP configuration. Users must be able to save these as separate configurations and switch between them reliably.

The goal is **not** to force everyone through one simplified path, hide advanced controls, or assume a particular receiver. It is to present the relevant choices in context and let users choose how much detail they want to see.

## Repository findings (verified against current source)

- `src/modern/modern_setup.c` defines `MAX_PROFILE 12` and a static `profile[]` table. The twelve entries are built-in receiving-use presets (EME/weak CW, CW/SSB, digital, beacon, meteor scatter, FM, AM, etc.); they are not user-created profiles.
- The current profile mechanism is organized **by receive mode**. `active_profile[]` stores one active profile index per mode, while `par_profile` records the active profile ID for each mode.
- Switching profiles moves the mode's parameter files (including graph-window and noise-filter files) to/from names such as `profile_<id>_par_...`. The profile screen says settings, noise filter, and frequency are retained per profile.
- The current profile definitions and their IDs are compiled into the program. There is no user-facing create/copy/rename/delete workflow in this file.
- The setup wizard's `hardware_page()` distinguishes an ordinary radio's audio from an SDR, and `sdr_page()` sends the user into the existing receiver setup flow. The README confirms SDR settings are still asked in the original text screens.
- The wizard already has Newcomer / Normal / Expert levels. The README also says the parameter list explains each parameter, and the UI has pointer hints/help. The improvement is to make explanations and choices contextual and discoverable—not to claim that all help is absent.
- The wizard's receiver, sound output, profile, experience, window size, and appearance are separate items. The profile selection is currently framed as “What do you want to receive?” and is constrained by the selected receiver/mode flow.
- `src/README.md` describes `src/modern/modern_setup.c` as containing the wizard and profiles; `src/ui/` contains existing parameter handling/help; `src/dsp/` contains the established DSP.

Relevant implementation entry points:
- `src/modern/modern_setup.c`: `MODERN_PROFILE`, `profile[]`, `active_profile[]`, `load_active_profiles()`, `save_active_profiles()`, `swap_profile_files()`, `new_profile_files()`, `profile_page()`, `modern_choose_profile()`, `modern_setup_wizard()`.
- `src/ui/menu.c`: original parameter/menu flow and experience-level filtering.
- `src/README.md`: source layout and responsibilities.

## Product direction

### 1. Distinguish built-in presets from user configurations

Keep built-in receive-mode presets as useful starting points. Add a separate user-managed configuration concept:

- **Preset**: shipped with Linrad; describes a useful starting point for a receive task/mode.
- **User configuration**: named, saved setup that can be created from a preset or current state, edited, duplicated, renamed, selected, and deleted (with confirmation). It may represent a particular radio/SDR/input route plus its associated receive modes and settings.
- A user configuration must not overwrite a built-in preset. “Save as…” creates a user configuration; “Save” updates the selected user configuration.

Do not simply increase `MAX_PROFILE` or make the static table editable. Design a persistent user-config format and lifecycle that can coexist with current parameter files.

### 2. Keep the complete receiver/input choice space

Do not make the design specific to the author's own sound-card use. Support the input paths Linrad actually supports, including ordinary radio audio, supported SDR hardware, dual-channel I/Q, network input, and recordings, subject to platform/driver availability.

Examples that should be representable as separate user configurations:
- IC-705 using its supported Direct-mode I/Q path
- An external SDR providing dual-channel I/Q
- A radio providing audio to a sound-card input
- A recording/playback setup

These are examples, not a hard-coded list of guaranteed integrations. Confirm the exact supported modes and device capabilities in the existing driver/setup code before presenting them as available options.

### 3. Keep configuration layers explicit

A saved configuration should capture the settings required to restore its intended operating setup, grouped conceptually as:

1. **Input/source**: source type, device/driver selection, channel layout and interpretation, input mode, supported sample-rate/format choices, and source-specific controls.
2. **Receive task/mode**: CW/SSB/FM/AM/digital/other supported modes, frequency and applicable mode parameters.
3. **DSP and display**: existing Linrad processing parameters, filters, graph/window settings and relevant UI choices.
4. **Output/routing**: audio output or no-output choice and any supported routing needed by the use case.

Use the existing Linrad parameter structures and files where appropriate; avoid duplicating the same setting in two independent sources of truth.

Separate portable configuration values from machine-specific device identity. Device IDs/names and supported formats can differ between computers or after driver changes. On load, validate the saved device/format; if unavailable, explain the mismatch and let the user select a replacement. Never silently switch to a different input or silently reinterpret channels.

### 4. Contextual setup, not fewer capabilities

The user should first identify the intended setup/task, then see only the choices relevant to that context. For example, source selection should determine which input-specific fields are meaningful. Normal/reverse and channel-order choices remain available where supported, but should be clearly described and not presented as universal settings for unrelated sources.

Provide a simple path with sensible defaults and a clear route to all existing controls:
- **Basic**: choose a source/configuration, choose a receive task/preset, start.
- **Advanced**: expose meaningful source, channel, sampling, and DSP options for the selected setup.
- **Expert**: retain access to the original Linrad parameter controls.

Reuse the existing Newcomer/Normal/Expert mechanism if it fits; do not introduce a parallel skill-level state without a clear reason. Preserve the current keyboard-driven workflow and make new interactions mouse-usable.

### 5. Explain parameters at the point of choice

For parameters that remain visible, provide concise contextual help:
- What the parameter changes
- When the user should change it
- What the selected/default value means
- Any relevant trade-off or compatibility constraint

Use the existing help/hint mechanisms where practical. Hover-only help is insufficient; help must also be available by keyboard and on non-hover interactions. Avoid generic explanations that do not clarify the current source/mode.

### 6. Preserve Linrad's technical identity

- This is a UI/configuration workflow improvement, not a DSP redesign.
- Do not replace or simplify the established FFT, noise blanker, mixers, filters, demodulation, calibration, or other DSP algorithms as part of this task.
- Keep expert-level control and the original parameter path available.
- Do not infer that audio input can be converted into true I/Q. A configuration must represent the actual input data and capabilities; only offer transformations already supported by Linrad and the selected hardware.
- Do not assume every source supports dual-channel input, normal/reverse selection, or every sample rate. Validate choices against the selected source/driver and existing code.

## Suggested user flow

1. Open **Configurations** from the setup wizard or main menu.
2. Select a saved configuration, start from a built-in preset, or create a new configuration.
3. Select/confirm the input source and its device-specific settings.
4. Choose the receive task/mode and preset defaults.
5. Review only source-relevant options; open Advanced/Expert controls when needed.
6. Start reception.
7. If the user changes settings, make the save target explicit: update the current user configuration, save as a new one, or leave changes temporary.
8. When switching configurations, restore that configuration's settings and validate hardware availability before starting.

The workflow should not require the user to manually reconstruct all settings every time they switch between a radio and an SDR.

## Implementation guidance for Claude

1. Trace the current configuration lifecycle before editing: startup load, `ui` and receiver parameter ownership, `par_*` files, mode-specific files, profile switching, save points, and device initialization.
2. Identify which existing parameters are global, per receive mode, per input source, or per configuration. Document any settings that cannot safely be switched live and require receiver restart/reinitialization.
3. Propose a backward-compatible configuration schema and migration strategy. Existing `par_*` files and the current twelve built-in presets must continue to work.
4. Implement incrementally. First make the configuration model and save/load behavior reliable; then add management UI; then contextual setup/help. Avoid a broad rewrite of `modern_setup.c` or DSP code.
5. Treat device selection as a runtime capability check, not merely a stored string. Detect unavailable hardware/configuration and provide a clear recovery path.
6. Keep file operations safe: do not discard the current working configuration until the target configuration has been validated and loaded successfully. Avoid partial profile swaps; handle failed reads/writes and preserve a recoverable previous state.
7. Do not claim support for hardware paths that have not been verified in code and tested on the relevant platform.

## Acceptance criteria

- Existing installations and all twelve built-in presets continue to load and work.
- Users can create at least two distinct named configurations on one installation, save them, switch between them, and return to each without settings leaking between them.
- A configuration can be created from a built-in preset or current setup; editing one user configuration does not modify the preset or another configuration.
- Configuration management supports save, save as/duplicate, rename, and delete with confirmation.
- The saved setup restores the source/input path, relevant channel interpretation, receive mode, and associated settings to the extent supported by existing Linrad configuration mechanisms.
- Missing or changed hardware is reported clearly; no silent fallback or channel reinterpretation occurs.
- Basic users can complete a supported setup without navigating every low-level parameter screen; advanced and expert users retain access to the full existing control set.
- Relevant choices and parameters have contextual help accessible without a mouse hover.
- No DSP algorithm or signal-processing behavior is changed by this UI/configuration work.
- Test switching between two different source configurations, switching receive modes, saving/reloading, missing-device recovery, and loading legacy settings. Include regression checks for existing preset behavior.

## Non-goals

- Replacing Linrad's DSP or redesigning its receiver architecture.
- Removing the original parameter menus.
- Assuming a single receiver, sound-card input, or one fixed channel arrangement.
- Promising support for every SDR or every input format without driver/code verification.
- Automatically guessing normal/reverse, channel order, or other signal semantics when the source does not provide enough information.

## Recommended first deliverable

Before implementing the UI, produce a short code-level map of the current parameter ownership and profile save/load path, then implement the smallest backward-compatible change that allows multiple named user configurations to preserve distinct source settings. Keep the built-in presets as templates and preserve the existing mode-specific parameter files where feasible.


## Additional recommended improvements

These items complement the configuration/profile work. They are UI, observability, and workflow improvements; they do not require changing DSP algorithms.

### 1. Receiver status strip

Add a compact, persistent status area that makes the active receive chain legible at a glance. Show only fields that are meaningful and available for the selected source, such as:

- Active source/device and connection or stream state
- Actual input sample rate and format, where known
- Selected receive mode and frequency
- Input level, with a clear overload/clipping indication when detectable
- Channel interpretation or routing when relevant

Distinguish configured values from measured/runtime values. Do not display guessed values or imply that a device is healthy merely because it was selected. Keep detailed diagnostics out of the compact strip.

### 2. Make source and channel interpretation explicit

Expose the actual source and channel mapping in the setup summary and relevant controls. Present normal/reverse, channel order, and similar choices only when the selected source and current processing path support them. Explain what each choice means in the current context.

Validate incompatible or incomplete mappings before starting reception. Where validation is impossible, state that limitation instead of silently selecting a mapping. Do not treat ordinary mono audio as I/Q or infer channel semantics from a device name.

### 3. One-action diagnostics report

Provide a **Copy diagnostics** or equivalent action that assembles a concise, shareable report. Include useful, available facts such as Linrad version/build, OS/platform, selected source and driver, configured versus actual sample rate/format, stream/device state, relevant channel mapping, input-level/overload state, and recent initialization or I/O errors.

- Clearly label unavailable fields; do not fabricate them.
- Avoid including personal paths, credentials, network secrets, or unrelated machine details by default.
- Make the report copyable as plain text and useful for bug reports without requiring users to reproduce every setup screen.

### 4. Safe apply, save, and rollback

Separate temporary changes from durable configuration updates. Make the current save target visible and provide clear actions for applying changes, saving, saving as a new configuration, and reverting.

For changes that require device reinitialization, validate and initialize the candidate setup before replacing the currently working state whenever feasible. If loading or initialization fails, preserve the previous working configuration and provide a specific recovery path. Avoid partial file swaps and silent fallback. Where a fully atomic transition is not possible, make the interruption and rollback behavior explicit.

### 5. Spectrum and waterfall interaction polish

Improve usability without altering the underlying signal processing:

- Keep frequency, span, zoom, and relevant scale state visible.
- Make the cursor/readout clear and consistent with the displayed scale.
- Provide an obvious way to restore the previous or default view.
- Add contextual actions and keyboard equivalents for common navigation/selection operations.
- Ensure mouse interactions do not remove or weaken existing keyboard workflows.

Prioritize clarity and predictable interaction over decorative changes. Verify that display changes do not accidentally modify receiver/DSP parameters.

### 6. Recording and replay workflow

Make recording/replay easier to use as a repeatable receive setup:

- Show recording state and destination clearly, with safeguards against accidental overwrite or silent failure.
- Associate recordings with useful metadata when available: source/input format, sample rate, channel layout, timestamp, and relevant configuration identity.
- Allow a recording to be reopened with its compatible configuration, while clearly distinguishing settings that can be restored from settings that are inherently tied to the original hardware or live source.
- Do not imply that replay recreates live hardware state or that unsupported metadata can be recovered.

First verify the existing recording formats and metadata capabilities; keep this workflow compatible with established Linrad behavior.

### 7. Align help, errors, and diagnostics terminology

Use consistent names for sources, channels, modes, and parameters across setup screens, help text, status, and error messages. When an operation fails, explain what failed, which configuration/source was involved, and the next useful action.

Where appropriate, include a short error code or diagnostic identifier that can be copied into a report. Reuse existing help/hint mechanisms, and keep explanations available by keyboard and non-hover interaction.

## Suggested priority

1. **Receiver status + one-action diagnostics + safe rollback** — highest immediate value for troubleshooting and avoiding lost working setups.
2. **Explicit source/channel interpretation + recording/replay workflow** — reduces configuration mistakes and makes setups reproducible.
3. **Spectrum/waterfall interaction polish + terminology consistency** — improves daily usability after the core configuration and recovery paths are dependable.

Implement these incrementally. Treat the status/diagnostics/rollback work as the first follow-on milestone after tracing and stabilizing configuration ownership and save/load behavior.

## Implementation status

Kept up to date by Claude while the work goes on. The version history with problems and fixes is in [CHANGELOG.md](../CHANGELOG.md). Current version: **0.5.0**.

The interface was rebuilt as a separate program (`linrad-2026`) instead of extending `modern_setup.c`. The original Linrad runs as `linrad-engine` without a window, so its parameter files, drivers and DSP are used as they are. The classic program with the twelve built-in presets is still there with `linrad-engine --classic`.

| Item in this document | Status | Where |
|---|---|---|
| User configurations separate from presets: new, save as, rename, delete with confirmation, switch | Done in 0.3.0. Each has a folder with its own `config.ini` and `par_*` files, so settings can not leak | `src/gui/config.h`, menu **Configuration** |
| Presets as starting points | Ten tasks (SSB/CW, noisy place, contests, EME, beacons, digital, meteor scatter, AM, FM) set mode, filter, AGC, noise filter and display. They never change a saved configuration by themselves | `tasks[]` in `config.h` |
| All input paths | Radio sound, 12 kHz IF, I/Q soundcard with swap, SDR receivers through the original driver questions, network, WAV and `.raw` | `src/gui/setup.h` |
| No silent fallback | A missing input or output is reported by name; nothing else is chosen instead | `set_up_engine()`, `audio::start()` |
| Basic / Advanced / Expert, original parameters | Done in 0.3.0. Expert lists every original parameter with value, normal value, limits and the original help text | **View**, **Receiver > Parameters of Linrad** |
| Help without hover | **F1** and **Help** open a help window; the original help text is shown beside each parameter | `other_windows()` |
| Status strip | Input, format, level and overload, CPU, sound output and sound buffer | `status_line()` |
| Copy diagnostics | Done, without folder names | `diagnostics()` |
| Safe rollback | The last configuration that started is kept in `working/`; after a failed start the user can go back to it | `remember_working()`, `go_back()` |
| Recording metadata | A `.ini` beside each recording with time, frequency, mode and format; **File > Open recording** uses it | `recording_note()` |
| Original windows and controls | **View > Original windows** in 0.4.0 | `src/gui/classic.h` |
| Sound path Quick / Steady, sound buffer and gaps in the status line | 0.5.0 | `src/gui/audio.cpp`, `engine_parameters()` |
| Delay diagnostics with a measuring test, parts of the delay | 0.6.0 | `engine.c` (`modern_input_block`, `modern_output_block`, `engine_delay`), `setup.h` |

### Problems met and how they were solved

- **The new interface could not reuse the old text screens.** The engine captures what the original program writes on its hidden screen and sends questions and answers through shared memory, so every SDR driver asks its own questions as a dialog.
- **FM crash (0.4.0).** See the changelog.
- **Clicks in the original windows did nothing on Windows (0.4.0).** The Windows version handles the mouse in its message loop, not in a thread. The engine now does the same.
- **Sound 2 to 3 s late on Windows (0.5.0).** The sound waited for 0.68 s blocks of the second FFT, and the original output keeps its start delay constant on purpose; Windows also holds about 0.7 s of queued sound. Fixed with short transforms and a player of our own (Quick), with the original path kept as Steady. Details and measurements in the changelog. The lesson: Wine is not a good test for sound timing; the status line now shows the buffer and gaps so it can be checked on the real computer.
- **Sound still 3 to 4 s late on real Windows (0.6.0).** The new delay diagnostics showed the second FFT not being emptied: the original loop took one second transform per pass, enough for long transforms but not for short ones, so the delay grew without end. Fixed in `wcw.c` with the same `while` the original uses for the first FFT. The third FFT, sized from the baseband window, was also made short for Quick. A first try of the diagnostics compared loudness of input and output; AGC and the output gain made that unreliable, so the test now adds a tone with a known on/off pattern and looks for it by frequency.
- **Calibration warnings of the original ("FILTERS NOT CALIBRATED", "I/Q NOT CALIBRATED").** Not shown in the new interface. They mean no correction file `dsp_*_corr` or `dsp_*_iqcorr` exists. Filter calibration is optional; I/Q calibration matters for soundcard I/Q receivers. Both can be done with `linrad-engine --classic`, menu C, and the files are used by the engine when copied into the folder of the configuration. A dialog for it is not made yet.

### DSP changes

The FFT, blanker, mixer and demodulator code is unchanged. Small hooks were added where the data leaves the original code: `rxout.c` calls the noise filter and hands the finished sound to the interface; `network.c` checks that a socket is still open. The engine chooses parameter values (FFT sizes, output speed) as a user of the original program could; it does not change the algorithms.

### Not tested yet

Real SDR hardware, a real Windows computer for the sound delay of 0.6.0 (Help > Delay diagnostics > Measure), the test with Steady on Windows, two receive channels, MAP65, calibration through the new interface.
