// Plays the sound that the engine makes. Part of Linrad 2026, MIT license.
//
// The engine writes its sound into the shared memory. Played from here, the
// delay is set by a small buffer: sound that comes too early is dropped, so
// a delay can not build up as it can with the buffers of the original program.
#pragma once
#include "../engine/engine_shared.h"
#include <string>
#include <vector>

namespace audio {
// Output devices of the system, by name.
std::vector<std::string> outputs();
// Starts playing from es on the named device. Returns false and an
// explanation if it can not be opened.
bool start(ENGINE_SHARED *es, const std::string &device, bool low_delay, std::string &error);
// Must be called before the shared memory goes away.
void stop();
bool playing();
// Seconds from the engine to the soundcard, including the buffer of the driver.
float delay();
// Times the sound had to wait for the engine since the start.
int gaps();
// What the player measures, for the diagnostics and the stress test.
struct Stats {
    long long callbacks = 0;
    float period_ms = 0;        // the samples asked for in one callback
    float callback_max_ms = 0;  // longest time in the callback since the last reset
    float callback_avg_ms = 0;
    int late_callbacks = 0;     // callbacks that took more than half their period
    float buffer_ms = 0;        // sound waiting in the ring
    float buffer_max_ms = 0;    // highest since the last reset
    float target_ms = 0;        // where the buffer is held
    float driver_ms = 0;
    float speed = 1;            // playing speed, 0.98 to 1.02
    float wait_ms = 0;          // longest wait for new sound in the last 2 minutes
    int gaps = 0;               // the ring was empty
    int overruns = 0;           // the player was so far behind that it started again
    int skips = 0;              // old sound skipped, far more than the buffer was held at
};
// reset_peaks: start the maxima again.
Stats stats(bool reset_peaks = false);
// The device name "null" plays to no sound card, for tests.
} // namespace audio
