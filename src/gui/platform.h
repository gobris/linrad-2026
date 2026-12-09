// What the user interface needs from the operating system.
// Part of Linrad 2026, MIT license.
#pragma once
#include <string>
#include <vector>
#include "../engine/engine_shared.h"

namespace platform {
std::string program_folder();
std::string data_folder();                    // made if it does not exist
ENGINE_SHARED *create_shared();               // zeroed, NULL on failure
void close_shared();
bool start_engine(std::string &error, const std::string &folder); // the folder with the settings to use
bool engine_running();
void kill_engine();
std::vector<std::string> sound_devices(bool output);
std::string choose_wav_file(void *window);    // empty if cancelled
std::string engine_path(const std::string &utf8); // as the engine opens files
void open_folder(const std::string &folder);
void make_folder(const std::string &folder);
// Windows: no power saving slow-down, a 1 ms timer. Nothing on Linux.
void run_steadily();
}
