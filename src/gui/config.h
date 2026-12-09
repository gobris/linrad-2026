// Saved configurations. Part of Linrad 2026, MIT license.
//
// Every configuration has a folder of its own with config.ini and the files
// that the original Linrad code writes (par_userint, par_rtl2832 and so on).
// The engine runs in that folder, so one setup can not disturb another.
#pragma once
#include "platform.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace fs = std::filesystem;
static inline fs::path P(const std::string &s) { return fs::u8path(s); }

enum Source { RADIO_SOUND, IQ_SOUND, RECORDING, SDR, NETWORK, RADIO_IF, SOURCES };
enum Mode { LSB, USB, CW, DIG, AM, FM, MODES };
enum Level { BASIC, ADVANCED, EXPERT };
static const char *mode_name[MODES] = {"LSB", "USB", "CW", "DIG", "AM", "FM"};
static const int engine_mode[MODES] = {3, 3, 3, 3, 5, 4}; // MODE_SSB, MODE_AM, MODE_FM

// What belongs to one configuration.
struct Settings {
    std::string name;
    int source = -1; // not chosen yet
    std::string in_name, out_name;
    bool out_saved = false; // the output was chosen with the original questions
    int iq_rate = 96000;
    bool iq_swap = false;
    double center_mhz = 7.1;
    std::string wav;
    bool wav_iq = true, wav_swap = false;
    std::string device; // as Linrad calls it
    int device_rate = 0, device_iq = 1, device_channels = 1;
    bool net_out = false;
    bool low_delay = false;
    bool original_output = false; // the sound output of the original Linrad
    int mode = USB;
    double dial_hz = 0;
    float lo[MODES] = {-2700, 200, -250, 200, -4000, -6000};
    float hi[MODES] = {-200, 2700, 250, 4800, 4000, 6000};
    int agc = 1, attack = 2, release = 4, hang = 2;
    int blanker = 1, noise = 0;
    int dig_blanker = 0; // the pulse blanker in DIG, off unless chosen
    float blanker_level = 5;
    bool gain_set = false;
    int rf_gain = 0;
    float volume = 50;
    bool mute = false;
    int palette = 0, speed = 1, average = 1;
    unsigned windows = 0; // original windows that are open, bit n for type n
    bool peak = false, auto_level = true;
    float floor_db = 40, range_db = 60;
    int pitch = 700;
};

// What belongs to the program.
struct Program {
    std::string config;
    int level = BASIC, step = 100;
    float text = 1.0f, split = 0.38f;
    int win_w = 1280, win_h = 800;
};

static Settings st;
static Program app;
static std::string data_dir;

static std::string config_dir(const std::string &id) { return data_dir + "/configs/" + id; }
static std::string scratch_dir() { return data_dir + "/configs/new setup"; }

typedef std::map<std::string, std::string> Ini;

static Ini read_ini(const std::string &path)
{
    Ini m;
    std::ifstream f(P(path));
    std::string l;
    while (std::getline(f, l)) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        size_t p = l.find('=');
        if (p != std::string::npos) m[l.substr(0, p)] = l.substr(p + 1);
    }
    return m;
}

static double ini_num(Ini &m, const char *k, double d, double lo, double hi)
{
    if (!m.count(k)) return d;
    double v = atof(m[k].c_str());
    return v >= lo && v <= hi ? v : d;
}

// Write to a new file first. A full disk does not destroy the old one.
static bool write_file(const std::string &path, const std::string &text)
{
    std::error_code e;
    {
        std::ofstream f(P(path + ".new"), std::ios::binary);
        f << text;
        f.flush();
        if (!f) return false;
    }
    fs::rename(P(path + ".new"), P(path), e);
    return !e;
}

static std::string settings_text(const Settings &s)
{
    std::string r;
    char b[200];
    auto t = [&](const char *k, const std::string &v) { r += std::string(k) + "=" + v + "\n"; };
    auto n = [&](const char *k, double v) {
        snprintf(b, sizeof(b), "%s=%.10g\n", k, v);
        r += b;
    };
    t("name", s.name);
    n("source", s.source);
    t("in", s.in_name);
    t("out", s.out_name);
    n("out_saved", s.out_saved);
    n("iq_rate", s.iq_rate);
    n("iq_swap", s.iq_swap);
    n("center", s.center_mhz);
    t("wav", s.wav);
    n("wav_iq", s.wav_iq);
    n("wav_swap", s.wav_swap);
    t("device", s.device);
    n("device_rate", s.device_rate);
    n("device_iq", s.device_iq);
    n("device_channels", s.device_channels);
    n("net_out", s.net_out);
    n("low_delay", s.low_delay);
    n("original_output", s.original_output);
    n("mode", s.mode);
    snprintf(b, sizeof(b), "dial=%.1f\n", s.dial_hz);
    r += b;
    for (int i = 0; i < MODES; i++) {
        snprintf(b, sizeof(b), "filter%d=%.0f %.0f\n", i, s.lo[i], s.hi[i]);
        r += b;
    }
    n("agc", s.agc);
    n("attack", s.attack);
    n("release", s.release);
    n("hang", s.hang);
    n("blanker", s.blanker);
    n("dig_blanker", s.dig_blanker);
    n("blanker_level", s.blanker_level);
    n("noise", s.noise);
    n("gain_set", s.gain_set);
    n("rf_gain", s.rf_gain);
    n("volume", s.volume);
    n("palette", s.palette);
    n("speed", s.speed);
    n("average", s.average);
    n("peak", s.peak);
    n("auto", s.auto_level);
    n("floor", s.floor_db);
    n("range", s.range_db);
    n("pitch", s.pitch);
    n("windows", s.windows);
    return r;
}

static Settings read_settings(const std::string &dir)
{
    Ini m = read_ini(dir + "/config.ini");
    Settings s;
    auto num = [&](const char *k, double d, double lo, double hi) { return ini_num(m, k, d, lo, hi); };
    s.name = m["name"];
    s.source = (int)num("source", -1, -1, SOURCES - 1);
    s.in_name = m["in"];
    s.out_name = m["out"];
    s.out_saved = num("out_saved", 0, 0, 1) != 0;
    s.iq_rate = (int)num("iq_rate", s.iq_rate, 8000, 800000);
    s.iq_swap = num("iq_swap", 0, 0, 1) != 0;
    s.center_mhz = num("center", s.center_mhz, 0, 300000);
    s.wav = m["wav"];
    s.wav_iq = num("wav_iq", 1, 0, 1) != 0;
    s.wav_swap = num("wav_swap", 0, 0, 1) != 0;
    s.device = m["device"];
    s.device_rate = (int)num("device_rate", 0, 0, 1e9);
    s.device_iq = (int)num("device_iq", 1, 0, 1);
    s.device_channels = (int)num("device_channels", 1, 1, 2);
    s.net_out = num("net_out", 0, 0, 1) != 0;
    s.low_delay = num("low_delay", 0, 0, 1) != 0;
    s.original_output = num("original_output", 0, 0, 1) != 0;
    s.mode = (int)num("mode", s.mode, 0, MODES - 1);
    s.dial_hz = num("dial", 0, 0, 3e11);
    for (int i = 0; i < MODES; i++) {
        float a, b;
        std::string k = "filter" + std::to_string(i);
        if (m.count(k) && sscanf(m[k].c_str(), "%f %f", &a, &b) == 2 && b > a + 20 && a > -9000 && b < 9000) s.lo[i] = a, s.hi[i] = b;
    }
    s.agc = (int)num("agc", 1, 0, 1);
    s.attack = (int)num("attack", 2, 0, 9);
    s.release = (int)num("release", 4, 0, 9);
    s.hang = (int)num("hang", 2, 0, 9);
    s.blanker = (int)num("blanker", 1, 0, 1);
    s.dig_blanker = (int)num("dig_blanker", 0, 0, 1);
    s.blanker_level = (float)num("blanker_level", 5, 2, 100);
    s.noise = (int)num("noise", 0, 0, 3);
    s.gain_set = num("gain_set", 0, 0, 1) != 0;
    s.rf_gain = (int)num("rf_gain", 0, -200, 200);
    s.volume = (float)num("volume", 50, 0, 100);
    s.palette = (int)num("palette", 0, 0, 3);
    s.speed = (int)num("speed", 1, 0, 2);
    s.average = (int)num("average", 1, 0, 3);
    s.peak = num("peak", 0, 0, 1) != 0;
    s.auto_level = num("auto", 1, 0, 1) != 0;
    s.floor_db = (float)num("floor", 40, -50, 200);
    s.range_db = (float)num("range", 60, 10, 150);
    s.pitch = (int)num("pitch", 700, 200, 1500);
    s.windows = (unsigned)num("windows", 0, 0, 4294967295.0);
    return s;
}

struct ConfigName {
    std::string id, name;
};

static std::vector<ConfigName> configs; // sorted by name

static void list_configs()
{
    configs.clear();
    std::error_code e;
    for (auto &d : fs::directory_iterator(P(data_dir + "/configs"), e)) {
        std::string id = d.path().filename().u8string();
        if (id.compare(0, 1, "c") != 0 || !fs::exists(d.path() / "config.ini", e)) continue;
        Ini m = read_ini(config_dir(id) + "/config.ini");
        configs.push_back({id, m["name"].empty() ? id : m["name"]});
    }
    std::sort(configs.begin(), configs.end(), [](const ConfigName &a, const ConfigName &b) { return a.name < b.name; });
}

static bool name_taken(const std::string &name, const std::string &except)
{
    for (auto &c : configs)
        if (c.name == name && c.id != except) return true;
    return false;
}

static std::string free_name(const std::string &want)
{
    std::string n = want;
    for (int i = 2; name_taken(n, ""); i++) n = want + " " + std::to_string(i);
    return n;
}

static std::string new_config_id()
{
    std::error_code e;
    for (int i = 1;; i++) {
        std::string id = "c" + std::to_string(i);
        if (!fs::exists(P(config_dir(id)), e)) return id;
    }
}

// Files with settings. Logs and lists that can be made again are not copied.
static bool is_setting(const std::string &f)
{
    return f.compare(0, 4, "par_") == 0 || f.compare(0, 7, "expert_") == 0 || f.compare(0, 4, "dsp_") == 0 || f == "config.ini";
}

static void clear_settings(const std::string &dir)
{
    std::error_code e;
    std::vector<fs::path> v;
    for (auto &f : fs::directory_iterator(P(dir), e))
        if (f.is_regular_file(e) && is_setting(f.path().filename().u8string())) v.push_back(f.path());
    for (auto &f : v) fs::remove(f, e);
}

// Returns false if something could not be written.
static bool copy_settings(const std::string &from, const std::string &to, bool hardware_only = false)
{
    std::error_code e;
    bool ok = true;
    fs::create_directories(P(to), e);
    for (auto &f : fs::directory_iterator(P(from), e)) {
        std::string n = f.path().filename().u8string();
        if (!f.is_regular_file(e) || !is_setting(n)) continue;
        if (hardware_only && (n == "config.ini" || n.compare(0, 4, "par_") != 0)) continue;
        std::error_code w;
        fs::copy_file(f.path(), P(to) / f.path().filename(), fs::copy_options::overwrite_existing, w);
        if (w) ok = false;
    }
    return ok;
}

static void save_program()
{
    char b[400];
    snprintf(b, sizeof(b), "level=%d\nstep=%d\ntext=%.2f\nsplit=%.3f\nwin_w=%d\nwin_h=%d\n", app.level, app.step, app.text, app.split, app.win_w,
             app.win_h);
    write_file(data_dir + "/program.ini", "config=" + app.config + "\n" + b);
}

static void load_program()
{
    Ini m = read_ini(data_dir + "/program.ini");
    app.config = m["config"];
    app.level = (int)ini_num(m, "level", BASIC, BASIC, EXPERT);
    app.step = (int)ini_num(m, "step", 100, 1, 100000);
    app.text = (float)ini_num(m, "text", 1, 0.7, 2);
    app.split = (float)ini_num(m, "split", 0.38, 0.1, 0.9);
    app.win_w = (int)ini_num(m, "win_w", 1280, 600, 10000);
    app.win_h = (int)ini_num(m, "win_h", 800, 400, 10000);
}

static bool save_settings()
{
    save_program();
    if (app.config.empty() || st.source < 0) return true;
    std::error_code e;
    fs::create_directories(P(config_dir(app.config)), e);
    return write_file(config_dir(app.config) + "/config.ini", settings_text(st));
}

// ------------------------------------------------------- the latest good one

static std::string good_dir() { return config_dir(app.config) + "/working"; }

static void remember_working()
{
    save_settings();
    clear_settings(good_dir());
    copy_settings(config_dir(app.config), good_dir());
}

// True if there is something that worked and is not what is used now.
static bool can_go_back()
{
    if (app.config.empty()) return false;
    std::error_code e;
    if (!fs::exists(P(good_dir() + "/config.ini"), e)) return false;
    Settings a = read_settings(good_dir()), b = st;
    if (a.source != b.source || a.in_name != b.in_name || a.out_name != b.out_name || a.out_saved != b.out_saved || a.iq_rate != b.iq_rate ||
        a.wav != b.wav || a.wav_iq != b.wav_iq || a.device != b.device || a.device_rate != b.device_rate)
        return true;
    auto text = [](const fs::path &p) {
        std::ifstream f(p, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    };
    for (int pass = 0; pass < 2; pass++) {
        fs::path from = P(pass ? config_dir(app.config) : good_dir()), to = P(pass ? good_dir() : config_dir(app.config));
        for (auto &f : fs::directory_iterator(from, e)) {
            std::string n = f.path().filename().u8string();
            if (n.compare(0, 7, "expert_") == 0 && text(f.path()) != text(to / f.path().filename())) return true;
        }
    }
    return false;
}

static void go_back()
{
    clear_settings(config_dir(app.config));
    copy_settings(good_dir(), config_dir(app.config));
    st = read_settings(config_dir(app.config));
}

// -------------------------------------------------------------------- tasks

struct Task {
    const char *name, *text, *tag;
    int mode;
    float lo, hi;
    int noise, blanker, agc, attack, release, hang, speed, average, pitch;
    bool on_radio; // makes sense with the sound of a radio
};

static const Task tasks[] = {
    {"Listen to SSB and CW", "General use on the amateur bands", "SSB and CW", USB, 200, 2700, 1, 1, 1, 2, 4, 2, 1, 1, 700, true},
    {"Noisy place", "Voice with LED lamps and power supplies around", "noisy place", USB, 250, 2600, 2, 1, 1, 2, 4, 2, 1, 1, 700, true},
    {"SSB contest", "Narrow filter, quick AGC, sound as it is", "SSB contest", USB, 300, 2500, 0, 1, 1, 1, 3, 1, 2, 0, 700, true},
    {"CW contest", "300 Hz filter, quick AGC", "CW contest", CW, -150, 150, 0, 1, 1, 1, 3, 0, 2, 0, 600, true},
    {"Weak CW and EME", "50 Hz filter, smooth spectrum, slow waterfall", "EME", CW, -25, 25, 0, 1, 1, 3, 6, 4, 0, 2, 600, true},
    {"Beacons", "Very smooth spectrum that shows the weakest carriers", "beacons", CW, -75, 75, 0, 1, 1, 2, 5, 3, 0, 3, 700, true},
    {"WSJT-X, FT8 and other digital modes", "Flat and constant. No filter touches the signal", "digital", DIG, 200, 4800, 0, 0, 0, 2, 4, 2, 1, 1, 700, true},
    {"Meteor scatter, MSK144", "As for digital modes, with a quick waterfall", "meteor scatter", DIG, 200, 3200, 0, 0, 0, 2, 4, 2, 2, 0, 700, true},
    {"AM broadcast", "8 kHz wide", "AM", AM, -4000, 4000, 0, 1, 1, 2, 5, 3, 1, 1, 700, false},
    {"FM repeaters", "12 kHz wide", "FM", FM, -6000, 6000, 0, 0, 1, 2, 4, 2, 1, 1, 700, false},
};
static const int TASKS = sizeof(tasks) / sizeof(tasks[0]);

static void apply_task(Settings &s, const Task &t)
{
    s.mode = t.mode;
    s.lo[t.mode] = t.lo;
    s.hi[t.mode] = t.hi;
    if (t.mode == USB) s.lo[LSB] = -t.hi, s.hi[LSB] = -t.lo;
    s.noise = t.noise;
    s.blanker = t.blanker;
    s.agc = t.agc;
    s.attack = t.attack;
    s.release = t.release;
    s.hang = t.hang;
    s.speed = t.speed;
    s.average = t.average;
    s.pitch = t.pitch;
    s.peak = false;
}
