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
} // namespace audio
