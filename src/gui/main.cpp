// Linrad 2026, the user interface. Part of Linrad 2026, MIT license.
//
// This program only shows and controls. The receiver itself is the original
// Linrad code in linrad-engine, a separate program without a window. They
// meet in a block of shared memory, see engine_shared.h. Reception continues
// whatever happens here.

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl2.h"
#include "config.h"
#include "audio.h"
#include "font_roboto.h"
#include <GLFW/glfw3.h>
#ifdef _WIN32
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#define APP_NAME "Linrad 2026"

// ------------------------------------------------------------------ engine

static ENGINE_SHARED *es = NULL;
enum Phase { OFF, STARTING, RUNNING, STOPPING };
static Phase phase = OFF;
static bool sound_restart = false;
static bool restart_wanted = false, open_settings = false, open_wizard = false;
static double phase_time = 0;
static int running_mode = -1;
static double want_center = 0; // Hz, for hardware that is tuned from here
static std::string problem; // shown in a window until closed
static std::string last_problem; // for the diagnostics
static std::string notice;  // shown in the status line
static double notice_time = -100;
static std::vector<std::string> in_devices, out_devices;

static void say(const std::string &s)
{
    notice = s;
    notice_time = glfwGetTime();
}

static int find_device(const std::vector<std::string> &v, const std::string &name)
{
    for (size_t i = 0; i < v.size(); i++)
        if (v[i] == name) return (int)i;
    // Older lists of Windows cut the names at 31 letters.
    for (size_t i = 0; i < v.size(); i++)
        if (name.size() >= 8 && v[i].compare(0, name.size(), name) == 0) return (int)i;
    return -1;
}

static bool is_raw(const std::string &f)
{
    if (f.size() < 4) return false;
    std::string e = f.substr(f.size() - 4);
    for (auto &c : e) c = (char)tolower(c);
    return e == ".raw";
}

// True when the input is sound and not a piece of a radio band.
static bool radio()
{
    if (st.source == RADIO_SOUND) return true;
    if (st.source == RECORDING && !is_raw(st.wav)) return !st.wav_iq;
    if (st.source == RECORDING || st.source == SDR || st.source == NETWORK)
        return es && phase == RUNNING && !es->iq && !es->tunable;
    return false;
}
static bool tunable() { return es && phase == RUNNING && es->tunable; }
// The radio puts its own frequency at 12 kHz.
static double band_offset() { return st.source == RADIO_IF ? st.center_mhz * 1e6 - 12000 : 0; }
static double band_span() { return es && es->bins > 0 ? es->bins * es->bin_hz : 0; }
static double band_low()
{
    if (!es || es->bins <= 0) return 0;
    if (es->tunable && want_center > 0) return want_center - 0.5 * band_span();
    return es->band_low_hz + band_offset();
}

// The explanation that comes with an error number of the original program.
static std::string error_text(int code)
{
    std::ifstream f(P(platform::program_folder() + "/errors.lir"));
    std::string l, key = "[" + std::to_string(code) + "]", r;
    bool in = false;
    while (std::getline(f, l)) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        if (l.compare(0, key.size(), key) == 0) {
            in = true;
            l = l.substr(key.size());
        } else if (in && !l.empty() && l[0] == '[') {
            break;
        }
        if (in && l.compare(0, 8, "routine:") != 0) r += l + "\n";
    }
    return (r.empty() ? std::string("The receiver stopped.\n") : r) + "\nLinrad error number " + std::to_string(code);
}

static void send_filter()
{
    if (!es) return;
    float lo = st.lo[st.mode], hi = st.hi[st.mode], mid = 0.5f * (lo + hi);
    es->filter_half = 0.5f * (hi - lo);
    es->filter_curve = st.mode == CW ? es->filter_half : 0;
    es->bfo_hz = st.mode == CW ? (float)-st.pitch - mid : -mid;
    es->filter_seq = es->filter_seq + 1;
}

static void send_tune()
{
    if (!es || es->bins <= 0) return;
    double mid = st.dial_hz + 0.5 * (st.lo[st.mode] + st.hi[st.mode]) - band_low();
    es->tune_hz = std::min(std::max(mid, 1.0), band_span() - 1);
    es->tune_seq = es->tune_seq + 1;
}

static void send_controls()
{
    if (!es) return;
    es->agc = st.agc;
    es->agc_attack = st.attack;
    es->agc_release = st.release;
    es->agc_hang = st.hang;
    es->blanker_level = st.blanker_level;
    es->digital = st.mode == DIG;
    es->noise_filter = st.mode == DIG ? 0 : st.noise;
    // In DIG only when chosen: it works before the FFTs, so it changes what
    // WSJT-X and the other decoders get.
    es->blanker = st.mode == DIG ? st.dig_blanker : st.blanker;
    // 40 dB over the range of the slider.
    es->volume = st.mute || st.volume < 0.5f ? 0.f : powf(10.f, (st.volume - 50) / 25.f);
    if (st.mode == DIG) es->volume = st.mute ? 0.f : 1.f;
}

// Where the original questions choose the input.
static bool uses_questions(int source)
{
#ifdef _WIN32
    return source == SDR || source == NETWORK;
#else
    return source != RECORDING;
#endif
}

static bool set_up_engine()
{
    in_devices = platform::sound_devices(false);
    out_devices = audio::outputs();
    int in = find_device(in_devices, st.in_name), out = find_device(out_devices, st.out_name);
    if (uses_questions(st.source)) {
        if (st.device.empty()) {
            problem = "The receiver of this configuration is not set up yet. Choose it in the settings.";
            return false;
        }
    } else if (st.source != RECORDING && in < 0) {
        problem = "The sound input \"" + st.in_name + "\" is not connected.\n\nConnect it, or choose another one in the settings.";
        return false;
    }
    std::error_code e;
    if (st.source == RECORDING && !fs::exists(P(st.wav), e)) {
        problem = st.wav.empty() ? "No recording is chosen." : "The recording can not be found. It may have been moved or deleted.";
        return false;
    }
    audio::stop();
    es = platform::create_shared();
    if (!es) {
        problem = "There is not enough memory.";
        return false;
    }
    es->task = LE_TASK_RECEIVE;
    es->source = uses_questions(st.source) ? LE_SOURCE_DEVICE : st.source != RECORDING ? LE_SOURCE_SOUND : is_raw(st.wav) ? LE_SOURCE_RAW : LE_SOURCE_WAV;
    es->in_device = in;
    es->in_iq = st.source == IQ_SOUND;
    es->in_swap = st.iq_swap;
    es->in_rate = st.source == IQ_SOUND ? st.iq_rate : st.source == RADIO_IF ? 48000 : 12000;
    (void)out;
    // Normally the interface plays the sound, see audio.cpp.
    es->out_device = LE_NO_SOUND;
#ifdef _WIN32
    if (st.original_output && !st.out_name.empty()) {
        // The old list of Windows has names of at most 31 letters.
        std::vector<std::string> old = platform::sound_devices(true);
        for (size_t i = 0; i < old.size() && es->out_device == LE_NO_SOUND; i++)
            if (!old[i].empty() && st.out_name.compare(0, old[i].size(), old[i]) == 0) es->out_device = (int)i;
        if (es->out_device == LE_NO_SOUND) say("The sound output \"" + st.out_name + "\" is not connected.");
    }
#endif
    es->rx_mode = engine_mode[st.mode];
    es->wav_iq = st.wav_iq;
    es->wav_swap = st.wav_swap;
    es->wav_repeat = 1;
    es->use_blanker = 1;
    es->net_out = st.net_out;
    es->low_delay = st.low_delay;
    // Narrow CW, as for EME and beacons, wants fine resolution more than a quick sound.
    es->fast = !st.original_output && !(st.mode == CW && st.hi[CW] - st.lo[CW] <= 100);
    es->low_delay = st.low_delay && !st.original_output;
    es->center_hz = st.center_mhz * 1e6;
    es->d_measured = -1;
    es->d_test = 0;
    if (is_raw(st.wav) && st.source == RECORDING) {
        // The file tells the frequency of the receiver. The note beside it also knows about a converter.
        Ini m = read_ini(st.wav.substr(0, st.wav.size() - 4) + ".ini");
        es->center_hz = ini_num(m, "center", 0, 0, 300000) * 1e6;
    }
    want_center = es->center_hz;
    es->rf_gain = st.rf_gain;
    if (st.gain_set) es->gain_seq = 1;
    std::string p = platform::engine_path(st.wav);
    if (p.size() > 250) {
        problem = "The path of the recording is too long. Move the file to a folder with a shorter name.";
        return false;
    }
    strncpy(es->wav_path, p.c_str(), sizeof(es->wav_path) - 1);
    send_controls();
    send_filter();
    return true;
}

static void start_receiver()
{
    if (phase != OFF) {
        restart_wanted = true;
        if (phase != STOPPING) {
            if (es) es->quit = 1;
            phase = STOPPING;
            phase_time = glfwGetTime();
        }
        return;
    }
    if (st.source < 0) {
        open_wizard = true;
        return;
    }
    if (!set_up_engine()) return;
    std::string err;
    save_settings();
    if (!platform::start_engine(err, config_dir(app.config))) {
        problem = err;
        return;
    }
    running_mode = engine_mode[st.mode];
    phase = STARTING;
    phase_time = glfwGetTime();
}

static void stop_receiver()
{
    restart_wanted = false;
    if (phase == OFF) return;
    if (es) es->quit = 1;
    phase = STOPPING;
    phase_time = glfwGetTime();
}

static void reset_view();

// Plays the sound while the receiver runs.
static void watch_sound()
{
    static bool failed = false;
#ifdef _WIN32
    bool own = st.original_output; // the engine plays it itself
#else
    bool own = false;
#endif
    if (phase != RUNNING || st.out_name.empty() || own) {
        if (audio::playing()) audio::stop();
        if (phase != RUNNING) failed = false;
        return;
    }
    if (sound_restart) audio::stop(), sound_restart = false, failed = false;
    if (audio::playing() || failed || es->audio_rate <= 0) return;
    std::string err;
    if (!audio::start(es, st.out_name, st.low_delay, err)) {
        failed = true;
        say(err);
    }
}

static void watch_engine()
{
    double now = glfwGetTime();
    if (es) es->gui_alive = es->gui_alive + 1;
    bool alive = platform::engine_running();
    if (phase == STARTING || phase == RUNNING) {
        if (es->state == LE_ERROR) {
            int code = es->error_code;
            problem = code > 0 ? error_text(code) : std::string(es->error_text);
            size_t r = problem.find("for the following reason:");
            if (code <= 0 && r != std::string::npos) problem = "Linrad can not use one of the parameters.\n\n" + problem.substr(problem.find_first_not_of(" \n", r + 25));
            stop_receiver();
        } else if (!alive) {
            problem = "The receiver stopped unexpectedly.\n\nStart it again. If it happens again, choose another input.";
            phase = OFF;
        } else if (phase == STARTING && es->state == LE_RUNNING && es->bins > 0 && es->spectrum_seq > 1) {
            phase = RUNNING;
            reset_view();
            send_filter();
            send_tune();
            if (st.source == RECORDING) st.center_mhz = 1e-6 * (es->band_low_hz + 0.5 * band_span());
            remember_working();
        } else if (phase == STARTING && now - phase_time > 25) {
            problem = "The receiver does not start.";
            platform::kill_engine();
            phase = OFF;
        }
    }
    if (phase == STOPPING) {
        if (alive && now - phase_time > 4) {
            platform::kill_engine();
            alive = false;
        }
        if (!alive) {
            phase = OFF;
            if (restart_wanted) {
                restart_wanted = false;
                start_receiver();
            }
        }
    }
}

// --------------------------------------------------------------- frequency

static double limit_dial(double f)
{
    if (phase != RUNNING) return f;
    if (tunable()) return std::max(f, 0.0);
    double lo = band_low(), hi = lo + band_span();
    return std::min(std::max(f, lo), hi);
}

static void move_view(double hz);

static void move_center(double hz)
{
    if (!tunable()) return;
    hz = std::max(std::floor(hz / 1000 + 0.5) * 1000, 1000.0);
    double old = want_center;
    want_center = hz;
    st.center_mhz = hz * 1e-6;
    es->center_hz = hz;
    es->center_seq = es->center_seq + 1;
    move_view(hz - old);
}

static void tune(double f)
{
    f = limit_dial(f);
    if (f == st.dial_hz) return;
    st.dial_hz = f;
    if (tunable()) {
        // Move the receiver when the station is at the edge of its band.
        double mid = f + 0.5 * (st.lo[st.mode] + st.hi[st.mode]), span = band_span();
        if (mid < band_low() + 0.005 * span || mid > band_low() + 0.995 * span) move_center(mid);
    }
    send_tune();
}

// After the hardware has moved. The station may be outside of the band now.
static void send_tune_checked()
{
    double mid = st.dial_hz + 0.5 * (st.lo[st.mode] + st.hi[st.mode]);
    if (mid < band_low() || mid > band_low() + band_span()) st.dial_hz = std::floor(want_center / 1000 + 0.5) * 1000;
    send_tune();
}

static void default_dial()
{
    // The sound of a radio is already demodulated. Receive it as it is.
    if (radio()) {
        st.dial_hz = st.mode == CW ? st.pitch : st.mode == AM || st.mode == FM ? 3000 : 0;
        if (st.mode == LSB) st.mode = USB;
    }
}

static void set_mode(int m)
{
    if (m == st.mode) return;
    double old_mid = st.dial_hz + 0.5 * (st.lo[st.mode] + st.hi[st.mode]);
    bool was_cw = st.mode == CW;
    st.mode = m;
    if (radio()) default_dial();
    else if (m == CW) st.dial_hz = limit_dial(std::floor(old_mid + 0.5));
    else if (was_cw) st.dial_hz = limit_dial(st.dial_hz - 0.5 * (st.lo[m] + st.hi[m]));
    send_controls();
    if (phase != OFF && engine_mode[m] != running_mode) {
        start_receiver();
    } else {
        send_filter();
        send_tune();
    }
    save_settings();
}

static void set_filter(float lo, float hi)
{
    lo = std::max(lo, -8000.f);
    hi = std::min(hi, 8000.f);
    if (hi - lo < 30) return;
    st.lo[st.mode] = lo;
    st.hi[st.mode] = hi;
    send_filter();
    send_tune();
}

// ---------------------------------------------------- spectrum and waterfall

static std::vector<float> spec, avg, peak_line;
static uint32_t spec_seen = 0;
static double view_lo = 0, view_hi = 0; // Hz
static float noise_db = 40, shown_floor = 35;
static double last_spectrum = 0;

static const int WF_W = 2048, WF_H = 1024, WF_BINS = 32768;
static GLuint wf_tex = 0;
static int wf_row = 0, wf_rows = 0, wf_bins = 0, wf_dec = 1;
static std::vector<unsigned char> wf_data; // WF_H rows, half dB steps
static std::vector<double> wf_low; // frequency of the first point in each row
static std::vector<float> wf_sum;
static int wf_count = 0;
static double wf_lo = 0, wf_hi = 0;
static int wf_w = 0, wf_palette = -1;
static float wf_floor = 0, wf_range = 0;
static std::vector<ImU32> wf_line;

static void move_view(double hz)
{
    view_lo += hz;
    view_hi += hz;
    peak_line.clear();
}

static void reset_view()
{
    view_lo = band_low();
    view_hi = view_lo + band_span();
    if (radio()) view_hi = std::min(view_hi, view_lo + 4000);
    avg.clear();
    peak_line.clear();
    wf_rows = 0;
    wf_row = 0;
    wf_sum.clear();
    wf_count = 0;
    spec_seen = 0;
    if (radio()) default_dial();
    else if (st.dial_hz < band_low() || st.dial_hz > band_low() + band_span())
        st.dial_hz = std::floor((band_low() + 0.5 * band_span()) / 1000 + 0.5) * 1000;

}

static ImU32 palette_color(int p, float x)
{
    static const unsigned char c[4][7][3] = {
        {{4, 8, 22}, {14, 42, 110}, {20, 110, 180}, {40, 190, 190}, {240, 220, 90}, {250, 140, 50}, {255, 250, 240}},
        {{0, 0, 4}, {50, 10, 94}, {120, 28, 109}, {187, 55, 84}, {237, 105, 37}, {251, 180, 26}, {252, 255, 164}},
        {{6, 10, 14}, {10, 40, 50}, {14, 80, 80}, {30, 130, 100}, {90, 185, 100}, {180, 225, 110}, {250, 255, 220}},
        {{0, 0, 0}, {30, 30, 30}, {70, 70, 70}, {115, 115, 115}, {165, 165, 165}, {210, 210, 210}, {255, 255, 255}}};
    x = std::min(std::max(x, 0.f), 1.f) * 6;
    int i = std::min((int)x, 5);
    float f = x - i;
    int r[3];
    for (int k = 0; k < 3; k++) r[k] = (int)(c[p][i][k] * (1 - f) + c[p][i + 1][k] * f);
    return IM_COL32(r[0], r[1], r[2], 255);
}

static ImU32 wf_lut[256];

static void wf_make_line(int row)
{
    const unsigned char *d = &wf_data[(size_t)row * WF_BINS];
    double hz = es->bin_hz * wf_dec, lo = (wf_lo - wf_low[row]) / hz, st_ = (wf_hi - wf_lo) / hz / wf_w;
    for (int x = 0; x < wf_w; x++) {
        int a = (int)std::floor(lo + x * st_), b = (int)std::floor(lo + (x + 1) * st_);
        if (b <= a) b = a + 1;
        unsigned char m = 0;
        for (int i = std::max(a, 0); i < std::min(b, wf_bins); i++) m = std::max(m, d[i]);
        wf_line[x] = wf_lut[m];
    }
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, row, wf_w, 1, GL_RGBA, GL_UNSIGNED_BYTE, wf_line.data());
}

// Read a new spectrum, if there is one that is complete.
static void read_spectrum()
{
    if (phase != RUNNING || !es) return;
    uint32_t s = es->spectrum_seq;
    if (s == spec_seen || (s & 1)) return;
    int n = es->bins;
    if (n <= 0 || n > LE_MAX_BINS) return;
    spec.resize(n);
    memcpy(spec.data(), es->spectrum_db, n * sizeof(float));
    double low = es->band_low_hz + band_offset();
    if (es->spectrum_seq != s) return;
    spec_seen = s;
    // The hardware has not reached the new frequency yet.
    static double late = 0;
    if (std::fabs(low - band_low()) > 2) {
        avg.clear();
        if (late == 0) late = glfwGetTime();
        if (glfwGetTime() - late < 2) return;
        // It does not want to go there. Show where it is.
        double c = low + 0.5 * n * es->bin_hz;
        move_view(c - want_center);
        want_center = c;
        st.center_mhz = c * 1e-6;
        st.dial_hz = std::floor(c / 1000 + 0.5) * 1000;
        send_tune();
        say("The receiver can not be tuned to that frequency.");
    }
    late = 0;
    last_spectrum = glfwGetTime();
    static const float k[4] = {1, 0.4f, 0.15f, 0.05f};
    if ((int)avg.size() != n) avg = spec;
    float a = k[st.average];
    for (int i = 0; i < n; i++) avg[i] += a * (spec[i] - avg[i]);
    if (st.peak) {
        if ((int)peak_line.size() != n) peak_line = avg;
        for (int i = 0; i < n; i++) peak_line[i] = std::max(peak_line[i], avg[i]);
    } else {
        peak_line.clear();
    }
    // The level that most of the visible band stays below is the noise.
    int i0 = std::max(0, (int)((view_lo - band_low()) / es->bin_hz)), i1 = std::min(n, (int)((view_hi - band_low()) / es->bin_hz));
    if (i1 - i0 > 20) {
        static std::vector<float> t;
        t.clear();
        int dec = 1 + (i1 - i0) / 4000;
        for (int i = i0; i < i1; i += dec) t.push_back(avg[i]);
        size_t q = t.size() * 35 / 100;
        std::nth_element(t.begin(), t.begin() + q, t.end());
        if (t[q] > -60) noise_db += (wf_rows < 3 ? 1.f : 0.05f) * (t[q] - noise_db);
    }
    if (st.auto_level) {
        float want = noise_db - 8;
        if (std::fabs(want - st.floor_db) > 1.5f) st.floor_db = want;
    }
    // Waterfall.
    wf_dec = (n + WF_BINS - 1) / WF_BINS;
    wf_bins = n / wf_dec;
    if (wf_data.empty()) wf_data.resize((size_t)WF_H * WF_BINS), wf_low.resize(WF_H);
    if ((int)wf_sum.size() != wf_bins) wf_sum.assign(wf_bins, -200), wf_count = 0;
    for (int i = 0; i < wf_bins; i++) {
        float m = spec[i * wf_dec];
        for (int j = 1; j < wf_dec; j++) m = std::max(m, spec[i * wf_dec + j]);
        wf_sum[i] = wf_count ? wf_sum[i] + m : m;
    }
    wf_count++;
    static const int lines[3] = {5, 2, 1};
    if (wf_count >= lines[st.speed]) {
        wf_row = (wf_row + WF_H - 1) % WF_H;
        unsigned char *d = &wf_data[(size_t)wf_row * WF_BINS];
        wf_low[wf_row] = low;
        for (int i = 0; i < wf_bins; i++) {
            float v = 2 * (wf_sum[i] / wf_count + 20);
            d[i] = (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v);
        }
        wf_rows = std::min(wf_rows + 1, WF_H);
        wf_count = 0;
        if (wf_w > 0) {
            glBindTexture(GL_TEXTURE_2D, wf_tex);
            wf_make_line(wf_row);
        }
    }
}

static void update_waterfall(int width)
{
    if (!wf_tex) {
        glGenTextures(1, &wf_tex);
        glBindTexture(GL_TEXTURE_2D, wf_tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        std::vector<ImU32> z((size_t)WF_W * WF_H, IM_COL32(8, 11, 16, 255));
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, WF_W, WF_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, z.data());
    }
    width = std::min(width, WF_W);
    if (!es || wf_data.empty() || wf_rows == 0) return;
    if (wf_lo != view_lo || wf_hi != view_hi || wf_w != width || wf_palette != st.palette ||
        std::fabs(wf_floor - st.floor_db) > 0.9f || wf_range != st.range_db) {
        wf_lo = view_lo;
        wf_hi = view_hi;
        wf_w = width;
        wf_palette = st.palette;
        wf_floor = st.floor_db;
        wf_range = st.range_db;
        wf_line.resize(WF_W);
        for (int i = 0; i < 256; i++) wf_lut[i] = palette_color(st.palette, (0.5f * i - 20 - wf_floor - 9) / (0.75f * wf_range));
        glBindTexture(GL_TEXTURE_2D, wf_tex);
        for (int i = 0; i < wf_rows; i++) wf_make_line((wf_row + i) % WF_H);
    }
}

static void zoom(double at, double factor)
{
    double lo = band_low(), span = band_span();
    if (span <= 0) return;
    double w = (view_hi - view_lo) * factor;
    w = std::min(std::max(w, std::max(300.0, 60 * es->bin_hz)), span);
    double r = (at - view_lo) / (view_hi - view_lo);
    view_lo = at - r * w;
    view_lo = std::min(std::max(view_lo, lo), lo + span - w);
    view_hi = view_lo + w;
}

static void pan(double hz)
{
    double lo = band_low(), span = band_span(), w = view_hi - view_lo;
    view_lo = std::min(std::max(view_lo + hz, lo), lo + span - w);
    view_hi = view_lo + w;
}

static std::string freq_text(double f, int decimals = 3)
{
    char s[60];
    if (radio()) snprintf(s, sizeof(s), "%.0f Hz", f);
    else snprintf(s, sizeof(s), "%.*f MHz", decimals, f * 1e-6);
    return s;
}

// -------------------------------------------------------------------- look

static float S = 1; // pixels per unit
static ImFont *font_ui, *font_small, *font_big;
static const ImU32 COL_BG = IM_COL32(13, 17, 23, 255), COL_LINE = IM_COL32(38, 46, 58, 255),
                   COL_TEXT = IM_COL32(214, 222, 232, 255), COL_DIM = IM_COL32(128, 142, 160, 255),
                   COL_ACCENT = IM_COL32(56, 152, 236, 255), COL_WARN = IM_COL32(240, 178, 70, 255),
                   COL_RED = IM_COL32(236, 92, 84, 255), COL_GREEN = IM_COL32(74, 196, 128, 255);

static void set_style()
{
    ImGuiStyle s;
    ImGui::StyleColorsDark(&s);
    s.WindowRounding = 8;
    s.FrameRounding = 5;
    s.PopupRounding = 6;
    s.GrabRounding = 5;
    s.ScrollbarRounding = 6;
    s.WindowBorderSize = 1;
    s.FramePadding = ImVec2(10, 6);
    s.ItemSpacing = ImVec2(8, 8);
    s.WindowPadding = ImVec2(14, 12);
    s.GrabMinSize = 14;
    auto c = [&](int i, int r, int g, int b, int a = 255) { s.Colors[i] = ImColor(r, g, b, a); };
    c(ImGuiCol_WindowBg, 18, 23, 31);
    c(ImGuiCol_PopupBg, 24, 30, 40);
    c(ImGuiCol_MenuBarBg, 24, 30, 40);
    c(ImGuiCol_Border, 44, 54, 68);
    c(ImGuiCol_Text, 214, 222, 232);
    c(ImGuiCol_TextDisabled, 128, 142, 160);
    c(ImGuiCol_FrameBg, 34, 42, 54);
    c(ImGuiCol_FrameBgHovered, 44, 54, 70);
    c(ImGuiCol_FrameBgActive, 50, 62, 80);
    c(ImGuiCol_Button, 38, 47, 61);
    c(ImGuiCol_ButtonHovered, 52, 66, 86);
    c(ImGuiCol_ButtonActive, 56, 152, 236);
    c(ImGuiCol_Header, 38, 66, 98);
    c(ImGuiCol_HeaderHovered, 46, 82, 122);
    c(ImGuiCol_HeaderActive, 56, 152, 236);
    c(ImGuiCol_CheckMark, 86, 176, 250);
    c(ImGuiCol_SliderGrab, 42, 104, 164);
    c(ImGuiCol_SliderGrabActive, 56, 152, 236);
    c(ImGuiCol_TitleBgActive, 28, 36, 48);
    c(ImGuiCol_TitleBg, 24, 30, 40);
    c(ImGuiCol_Tab, 30, 38, 50);
    c(ImGuiCol_TabHovered, 46, 82, 122);
    c(ImGuiCol_TabSelected, 38, 66, 98);
    c(ImGuiCol_Separator, 44, 54, 68);
    c(ImGuiCol_ModalWindowDimBg, 4, 6, 10, 150);
    s.ScaleAllSizes(S);
    ImGui::GetStyle() = s;
}

static void load_fonts()
{
    ImGuiIO &io = ImGui::GetIO();
    io.Fonts->Clear();
    auto add = [&](float px) {
        return io.Fonts->AddFontFromMemoryCompressedTTF(roboto_medium_compressed_data, roboto_medium_compressed_size, std::floor(px * S));
    };
    font_ui = add(16);
    font_small = add(13);
    font_big = add(40);
}

static bool toggle(const char *label, bool on, ImVec2 size)
{
    if (on) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.46f, 0.76f, 1));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.20f, 0.54f, 0.86f, 1));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
    }
    bool r = ImGui::Button(label, size);
    if (on) ImGui::PopStyleColor(3);
    return r;
}

static void heading(const char *t)
{
    ImGui::Dummy(ImVec2(0, 2 * S));
    ImGui::PushFont(font_small);
    ImGui::TextColored(ImColor(COL_DIM), "%s", t);
    ImGui::PopFont();
}

static void hint(const char *t)
{
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", t);
}

// ----------------------------------------------------------------- top bar

static void frequency_display()
{
    ImGui::PushFont(font_big);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float h = ImGui::GetTextLineHeight(), w = ImGui::CalcTextSize("0").x, x = p.x;
    ImDrawList *d = ImGui::GetWindowDrawList();
    char s[32];
    snprintf(s, sizeof(s), "%010.0f", st.dial_hz);
    int n = (int)strlen(s);
    bool leading = true;
    for (int i = 0; i < n; i++) {
        int left = n - 1 - i;
        double unit = std::pow(10.0, left);
        if (s[i] != '0' || left <= 6) leading = false;
        if (leading && left > 7) continue;
        ImGui::SetCursorScreenPos(ImVec2(x, p.y));
        ImGui::PushID(i);
        ImGui::InvisibleButton("d", ImVec2(w, h));
        bool hov = ImGui::IsItemHovered();
        if (hov) {
            ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
            float wh = ImGui::GetIO().MouseWheel;
            if (wh != 0) tune(st.dial_hz + unit * (wh > 0 ? 1 : -1));
            float my = ImGui::GetIO().MousePos.y;
            if (ImGui::IsItemClicked()) tune(st.dial_hz + (my < p.y + h / 2 ? unit : -unit));
            d->AddRectFilled(ImVec2(x, p.y), ImVec2(x + w, p.y + h), IM_COL32(56, 152, 236, 50), 4 * S);
            ImGui::SetTooltip("Turn the wheel, or click the upper or lower half");
        }
        ImGui::PopID();
        char c[2] = {s[i], 0};
        ImU32 col = leading ? IM_COL32(60, 72, 88, 255) : left < 3 ? IM_COL32(150, 170, 192, 255) : IM_COL32(240, 246, 252, 255);
        if (phase != RUNNING) col = IM_COL32(90, 104, 122, 255);
        d->AddText(ImVec2(x, p.y), col, c);
        x += w;
        if (left > 0 && left % 3 == 0) {
            d->AddText(ImVec2(x, p.y), leading ? IM_COL32(60, 72, 88, 255) : IM_COL32(128, 142, 160, 255), ".");
            x += ImGui::CalcTextSize(".").x;
        }
    }
    ImGui::PopFont();
    d->AddText(font_small, font_small->FontSize, ImVec2(x + 6 * S, p.y + h - font_small->FontSize - 6 * S), COL_DIM, "Hz");
    ImGui::SetCursorScreenPos(ImVec2(x + 34 * S, p.y));
    ImGui::Dummy(ImVec2(1, h));
}

// The signal inside the filter compared with the noise around it.
static float signal_over_noise()
{
    if (phase != RUNNING || avg.empty()) return 0;
    double a = (st.dial_hz + st.lo[st.mode] - band_low()) / es->bin_hz, b = (st.dial_hz + st.hi[st.mode] - band_low()) / es->bin_hz;
    int i0 = std::max(0, (int)a), i1 = std::min((int)avg.size(), (int)b + 1);
    double sum = 0;
    int n = 0;
    for (int i = i0; i < i1; i++, n++) sum += std::pow(10.0, 0.1 * spec[i]);
    if (n == 0) return 0;
    float r = (float)(10 * std::log10(sum / n + 1e-9)) - noise_db - 1.5f;
    return std::max(r, 0.f);
}

static void meter(float width)
{
    static float shown = 0, top = 0;
    float v = signal_over_noise();
    shown += (v > shown ? 0.5f : 0.08f) * (v - shown);
    top = std::max(top - 0.08f, shown);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float h = 14 * S;
    ImDrawList *d = ImGui::GetWindowDrawList();
    float y = p.y + 19 * S;
    d->AddText(font_small, font_small->FontSize, ImVec2(p.x, p.y), COL_DIM, "Signal over noise");
    char s[40];
    snprintf(s, sizeof(s), "%.0f dB", shown);
    float tw = font_ui->CalcTextSizeA(font_ui->FontSize, 1e9f, 0, s).x;
    d->AddText(font_ui, font_ui->FontSize, ImVec2(p.x + width - tw, p.y - 2 * S), phase == RUNNING ? COL_TEXT : COL_DIM, s);
    d->AddRectFilled(ImVec2(p.x, y), ImVec2(p.x + width, y + h), IM_COL32(30, 37, 48, 255), 4 * S);
    float x = width * std::min(shown / 70, 1.f);
    if (x > 2) d->AddRectFilled(ImVec2(p.x, y), ImVec2(p.x + x, y + h), shown > 50 ? COL_WARN : COL_GREEN, 4 * S);
    float xt = p.x + width * std::min(top / 70, 1.f);
    d->AddRectFilled(ImVec2(xt - S, y), ImVec2(xt + S, y + h), COL_TEXT);
    for (int i = 10; i < 70; i += 10) {
        float xx = p.x + width * i / 70;
        d->AddLine(ImVec2(xx, y + h), ImVec2(xx, y + h + 3 * S), COL_DIM);
    }
    ImGui::Dummy(ImVec2(width, 40 * S));
}

static void top_bar()
{
    bool on = phase != OFF;
    ImVec2 b(104 * S, 42 * S);
    ImGui::PushStyleColor(ImGuiCol_Button, on ? ImVec4(0.55f, 0.20f, 0.18f, 1) : ImVec4(0.13f, 0.50f, 0.30f, 1));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, on ? ImVec4(0.66f, 0.26f, 0.22f, 1) : ImVec4(0.16f, 0.60f, 0.36f, 1));
    if (ImGui::Button(on ? "Stop" : "Start", b)) on ? stop_receiver() : start_receiver();
    ImGui::PopStyleColor(2);
    ImGui::SameLine(0, 18 * S);
    frequency_display();
    ImGui::SameLine(0, 14 * S);
    for (int i = 0; i < MODES; i++) {
        if (radio() && (i == LSB || i == AM || i == FM)) continue;
        const char *n = radio() && i == USB ? "Voice" : mode_name[i];
        if (toggle(n, st.mode == i, ImVec2((radio() && i == USB ? 66 : 50) * S, b.y))) set_mode(i);
        hint(i == DIG ? "For WSJT-X and similar programs: flat, constant gain, no noise filter" :
             i == CW ? "Morse" : i == USB ? (radio() ? "Speech" : "Upper sideband") : i == LSB ? "Lower sideband" : i == AM ? "Broadcast" : "Narrow FM");
        ImGui::SameLine(0, 4 * S);
    }
    ImGui::SameLine(0, 20 * S);
    float w = ImGui::GetContentRegionAvail().x;
    if (w > 110 * S) meter(std::min(w, 300 * S));
    else ImGui::NewLine();
}

// ------------------------------------------------------------------ graphs

static void graphs()
{
    ImVec2 p0 = ImGui::GetCursorScreenPos(), size = ImGui::GetContentRegionAvail();
    if (size.x < 80 * S || size.y < 120 * S) return;
    float left = 38 * S, scale_h = 24 * S, x0 = p0.x + left, x1 = p0.x + size.x, w = std::floor(x1 - x0);
    float ys = p0.y + std::floor((size.y - scale_h) * app.split), yw = ys + scale_h, y1 = p0.y + size.y;
    ImDrawList *d = ImGui::GetWindowDrawList();
    ImGui::InvisibleButton("graphs", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
    bool hov = ImGui::IsItemHovered(), run = phase == RUNNING && !avg.empty();
    ImVec2 m = ImGui::GetIO().MousePos;
    d->AddRectFilled(p0, ImVec2(x1, y1), COL_BG);
    if (!run) {
        const char *t = phase == STARTING || phase == STOPPING ? "Starting the receiver" :
                        st.source < 0 ? "Choose your receiver" : "Press Start";
        if (phase == STOPPING && !restart_wanted) t = "Stopping";
        ImVec2 ts = font_ui->CalcTextSizeA(font_ui->FontSize * 1.3f, 1e9f, 0, t);
        d->AddText(font_ui, font_ui->FontSize * 1.3f, ImVec2(p0.x + (size.x - ts.x) / 2, p0.y + size.y * 0.42f), COL_DIM, t);
        return;
    }
    double hz_px = (view_hi - view_lo) / w;
    auto fx = [&](double f) { return (float)(x0 + (f - view_lo) / hz_px); };
    auto xf = [&](float x) { return view_lo + (x - x0) * hz_px; };
    double flo = st.dial_hz + st.lo[st.mode], fhi = st.dial_hz + st.hi[st.mode];

    // ---- mouse
    static int drag = 0; // 1 pan, 2 low edge, 3 high edge, 4 tuning, 5 split, 6 not yet known
    static float start_x = 0;
    static double start_dial = 0, sent = 0;
    static float start_lo = 0;
    // With the sound of a radio there is no dial: the radio has made the
    // sound already. The filter is then moved over the sound instead.
    bool shift = radio() && st.mode != CW;
    auto shift_filter = [&](float lo) {
        float w = st.hi[st.mode] - st.lo[st.mode];
        float top = band_span() > 0 ? (float)std::min(8000.0, band_span()) : 8000.f;
        lo = std::min(std::max(lo, 0.f), std::max(top - w, 0.f));
        st.lo[st.mode] = std::floor(lo + 0.5f);
        st.hi[st.mode] = st.lo[st.mode] + w;
    };
    double f = xf(m.x);
    float grab = 6 * S;
    int over = 0;
    if (hov && m.x >= x0) {
        bool bar = m.y > ys && m.y < yw;
        if (bar) over = m.x > x1 - 1e9 && std::fabs(m.y - ys) < 4 * S ? 5 : 1;
        else if (std::fabs(m.x - fx(flo)) < grab && fx(fhi) - fx(flo) > 2) over = 2;
        else if (std::fabs(m.x - fx(fhi)) < grab && fx(fhi) - fx(flo) > 2) over = 3;
        else if (f > flo && f < fhi) over = 4;
        else over = 6;
        int show = drag ? drag : over;
        if (show == 2 || show == 3) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        if (show == 5) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
        if (show == 1 || show == 4) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        float wh = ImGui::GetIO().MouseWheel;
        if (wh != 0) {
            if (ImGui::GetIO().KeyCtrl || ImGui::GetIO().KeyShift) tune(std::floor(st.dial_hz / app.step + 0.5) * app.step + (wh > 0 ? app.step : -app.step));
            else zoom(f, wh > 0 ? 0.8 : 1.25);
        }
    }
    if (ImGui::IsItemActivated() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        drag = over;
        start_x = m.x;
        start_dial = st.dial_hz;
        start_lo = st.lo[st.mode];
    }
    auto click_tune = [&](double ff) {
        double s = st.mode == CW || radio() ? 10 : app.step >= 100 ? 100 : app.step;
        if (shift) {
            // The middle of the filter goes there.
            shift_filter((float)(ff - st.dial_hz) - 0.5f * (st.hi[st.mode] - st.lo[st.mode]));
            send_filter(), send_tune();
            return;
        }
        tune(std::floor(ff / s + 0.5) * s);
    };
    double now = glfwGetTime();
    if (drag && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        float dx = ImGui::GetIO().MouseDelta.x;
        if (drag == 6 && std::fabs(m.x - start_x) > 4 * S) drag = 1, pan(-(m.x - start_x) * hz_px);
        else if (drag == 1 && dx != 0) pan(-dx * hz_px);
        if (drag == 5) app.split = std::min(std::max((m.y - p0.y) / (size.y - scale_h), 0.12f), 0.88f);
        if ((drag == 2 || drag == 3) && dx != 0) {
            float v = (float)std::floor(f - st.dial_hz + 0.5);
            float &e = drag == 2 ? st.lo[st.mode] : st.hi[st.mode];
            float o = drag == 2 ? st.hi[st.mode] : st.lo[st.mode];
            if (std::fabs(v - o) >= 30 && (drag == 2) == (v < o)) e = std::min(std::max(v, -8000.f), 8000.f);
            if (now - sent > 0.1) send_filter(), send_tune(), sent = now;
        }
        if (drag == 4 && std::fabs(m.x - start_x) > 3 * S) {
            if (shift) {
                shift_filter(start_lo + (float)((m.x - start_x) * hz_px));
                if (now - sent > 0.1) send_filter(), send_tune(), sent = now;
            } else {
                st.dial_hz = limit_dial(std::floor(start_dial + (m.x - start_x) * hz_px + 0.5));
                if (now - sent > 0.1) send_tune(), sent = now;
            }
        }
    } else if (drag) {
        if (drag == 6 || (drag == 4 && std::fabs(m.x - start_x) <= 3 * S)) click_tune(xf(start_x));
        if (drag == 2 || drag == 3) send_filter(), send_tune();
        if (drag == 4) send_filter(), send_tune();
        if (drag != 1) save_settings();
        drag = 0;
    }
    static double menu_f = 0;
    if (hov && m.x >= x0 && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) menu_f = f, ImGui::OpenPopup("here");
    if (ImGui::BeginPopup("here")) {
        ImGui::TextDisabled("%s", freq_text(menu_f, 4).c_str());
        if (ImGui::MenuItem(shift ? "Move the filter here" : "Listen here")) click_tune(menu_f);
        if (tunable() && ImGui::MenuItem("Move the receiver here")) move_center(menu_f), send_tune_checked();
        if (ImGui::MenuItem("Zoom in here")) zoom(menu_f, 0.25);
        if (ImGui::MenuItem("Whole band")) view_lo = band_low(), view_hi = view_lo + band_span();
        ImGui::EndPopup();
    }
    hz_px = (view_hi - view_lo) / w;
    flo = st.dial_hz + st.lo[st.mode];
    fhi = st.dial_hz + st.hi[st.mode];

    // ---- waterfall
    update_waterfall((int)w);
    {
        float rows = y1 - yw, u = (float)wf_w / WF_W;
        d->PushClipRect(ImVec2(x0, yw), ImVec2(x1, y1), true);
        float y = yw;
        int r = wf_row, n = std::min(wf_rows, (int)rows);
        float px = 1;
        while (n > 0) {
            int k = std::min(n, WF_H - r);
            d->AddImage((ImTextureID)(intptr_t)wf_tex, ImVec2(x0, y), ImVec2(x0 + w, y + k * px), ImVec2(0, (float)r / WF_H),
                        ImVec2(u, (float)(r + k) / WF_H));
            y += k * px;
            n -= k;
            r = 0;
        }
        d->PopClipRect();
    }

    // ---- spectrum
    d->PushClipRect(ImVec2(x0, p0.y), ImVec2(x1, ys), true);
    float floor_s = st.floor_db, h = ys - p0.y;
    shown_floor += 0.2f * (floor_s - shown_floor);
    auto yd = [&](float db) { return ys - (db - shown_floor) / st.range_db * h; };
    double steps[] = {1, 2, 5};
    double want = (view_hi - view_lo) / w * 110 * S, step = 1;
    for (double dec = 1; dec < 1e10; dec *= 10) {
        bool ok = false;
        for (double s : steps)
            if (s * dec >= want) { step = s * dec; ok = true; break; }
        if (ok) break;
    }
    for (double g = std::ceil(view_lo / step) * step; g < view_hi; g += step)
        d->AddLine(ImVec2(fx(g), p0.y), ImVec2(fx(g), ys), IM_COL32(30, 38, 50, 255));
    for (float g = std::ceil(shown_floor / 10) * 10; g < shown_floor + st.range_db; g += 10)
        d->AddLine(ImVec2(x0, yd(g)), ImVec2(x1, yd(g)), IM_COL32(30, 38, 50, 255));
    static std::vector<ImVec2> line, pk;
    line.clear();
    pk.clear();
    double b0 = (view_lo - band_low()) / es->bin_hz, bs = hz_px / es->bin_hz;
    int n = (int)avg.size();
    for (int x = 0; x < (int)w; x++) {
        double a = b0 + x * bs, b = a + bs;
        float v = -300, q = -300;
        if (bs >= 1) {
            for (int i = std::max(0, (int)a); i < std::min(n, (int)b + 1); i++) {
                v = std::max(v, avg[i]);
                if (!peak_line.empty()) q = std::max(q, peak_line[i]);
            }
        } else {
            int i = (int)std::floor(a);
            float t = (float)(a - i);
            if (i >= 0 && i + 1 < n) {
                v = avg[i] * (1 - t) + avg[i + 1] * t;
                if (!peak_line.empty()) q = peak_line[i] * (1 - t) + peak_line[i + 1] * t;
            }
        }
        if (v < -250) continue;
        float y = std::max(yd(v), p0.y), xx = x0 + x + 0.5f;
        line.push_back(ImVec2(xx, y));
        if (q > -250) pk.push_back(ImVec2(xx, std::max(yd(q), p0.y)));
    }
    for (size_t i = 0; i + 1 < line.size(); i++) {
        ImVec2 a = line[i], b = line[i + 1];
        d->AddRectFilledMultiColor(ImVec2(a.x, a.y), ImVec2(b.x, ys), IM_COL32(56, 140, 220, 110), IM_COL32(56, 140, 220, 110),
                                   IM_COL32(20, 50, 90, 60), IM_COL32(20, 50, 90, 60));
    }
    if (pk.size() > 1) d->AddPolyline(pk.data(), (int)pk.size(), IM_COL32(240, 178, 70, 170), 0, 1.0f);
    if (line.size() > 1) d->AddPolyline(line.data(), (int)line.size(), IM_COL32(130, 200, 255, 255), 0, 1.3f * S);
    d->PopClipRect();

    // ---- filter and tuning line
    d->PushClipRect(ImVec2(x0, p0.y), ImVec2(x1, y1), true);
    float fa = fx(flo), fb = fx(fhi);
    if (fb - fa < 3) fa = 0.5f * (fa + fb) - 1.5f, fb = fa + 3;
    d->AddRectFilled(ImVec2(fa, p0.y), ImVec2(fb, ys), IM_COL32(86, 176, 250, 44));
    ImU32 e2 = over == 2 || drag == 2 ? IM_COL32(255, 255, 255, 255) : IM_COL32(86, 176, 250, 190);
    ImU32 e3 = over == 3 || drag == 3 ? IM_COL32(255, 255, 255, 255) : IM_COL32(86, 176, 250, 190);
    d->AddLine(ImVec2(fa, p0.y), ImVec2(fa, ys), e2, 1.5f * S);
    d->AddLine(ImVec2(fb, p0.y), ImVec2(fb, ys), e3, 1.5f * S);
    if (!radio() || st.mode == CW) {
        d->AddLine(ImVec2(fx(st.dial_hz), p0.y), ImVec2(fx(st.dial_hz), ys), COL_RED, 1.5f * S);
        d->AddLine(ImVec2(fx(st.dial_hz), yw), ImVec2(fx(st.dial_hz), y1), IM_COL32(236, 92, 84, 120), 1.0f);
    }
    d->AddRectFilled(ImVec2(fa, yw), ImVec2(fb, yw + 3 * S), COL_ACCENT);
    // ---- pointer
    if (hov && m.x >= x0 && !drag && (m.y < ys || m.y > yw)) {
        d->AddLine(ImVec2(m.x, p0.y), ImVec2(m.x, y1), IM_COL32(255, 255, 255, 60));
        std::string t = freq_text(f, 5);
        int i = (int)((f - band_low()) / es->bin_hz);
        if (i >= 0 && i < n) {
            char s[40];
            snprintf(s, sizeof(s), "   %+.0f dB", avg[i] - noise_db);
            t += s;
        }
        ImVec2 ts = font_small->CalcTextSizeA(font_small->FontSize, 1e9f, 0, t.c_str());
        float tx = m.x + 10 * S + ts.x > x1 - 8 * S ? m.x - 14 * S - ts.x : m.x + 10 * S;
        d->AddRectFilled(ImVec2(tx - 5 * S, p0.y + 6 * S), ImVec2(tx + ts.x + 5 * S, p0.y + 12 * S + ts.y), IM_COL32(24, 30, 40, 230), 4 * S);
        d->AddText(font_small, font_small->FontSize, ImVec2(tx, p0.y + 9 * S), COL_TEXT, t.c_str());
    }
    d->PopClipRect();

    // ---- scales
    d->AddRectFilled(ImVec2(p0.x, ys), ImVec2(x1, yw), IM_COL32(24, 30, 40, 255));
    int dec = step >= 1e6 ? 0 : step >= 1e5 ? 1 : step >= 1e4 ? 2 : step >= 1e3 ? 3 : step >= 100 ? 4 : 5;
    for (double g = std::ceil(view_lo / step) * step; g < view_hi; g += step) {
        char s[40];
        if (radio()) snprintf(s, sizeof(s), "%.0f", g);
        else snprintf(s, sizeof(s), "%.*f", dec, g * 1e-6);
        float tw = font_small->CalcTextSizeA(font_small->FontSize, 1e9f, 0, s).x, x = fx(g);
        d->AddLine(ImVec2(x, ys), ImVec2(x, ys + 4 * S), COL_DIM);
        if (x - tw / 2 > x0 && x + tw / 2 < x1) d->AddText(font_small, font_small->FontSize, ImVec2(x - tw / 2, ys + 6 * S), COL_TEXT, s);
    }
    d->AddText(font_small, font_small->FontSize, ImVec2(p0.x + 6 * S, ys + 6 * S), COL_DIM, radio() ? "Hz" : "MHz");
    for (float g = std::ceil((shown_floor - noise_db) / 10) * 10; g < shown_floor - noise_db + st.range_db - 4; g += st.range_db > 70 ? 20 : 10) {
        float y = yd(g + noise_db);
        if (y > ys - 8 * S || y < p0.y + 6 * S) continue;
        char s[20];
        snprintf(s, sizeof(s), "%+.0f", g);
        if (g == 0) strcpy(s, "0");
        float tw = font_small->CalcTextSizeA(font_small->FontSize, 1e9f, 0, s).x;
        d->AddText(font_small, font_small->FontSize, ImVec2(x0 - tw - 6 * S, y - font_small->FontSize / 2), COL_DIM, s);
    }
}

#include "setup.h"
#include "classic.h"

static void use_task(const Task &t)
{
    int old = st.mode;
    apply_task(st, t);
    if (t.mode == USB && old == LSB) st.mode = LSB;
    int want = st.mode;
    st.mode = old;
    peak_line.clear();
    if (want != old) set_mode(want);
    send_controls();
    send_filter();
    send_tune();
    save_settings();
}

static void around_station()
{
    double w = std::min(band_span(), 20000.0);
    view_lo = st.dial_hz - w / 2;
    view_hi = view_lo + w;
    pan(0);
}

// Written next to a recording, so it can be opened with the right frequency.
static void recording_note(const char *name, bool sound)
{
    char b[300];
    time_t t = time(NULL);
    char when[40];
    strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S UTC", gmtime(&t));
    snprintf(b, sizeof(b), "time=%s\ncenter=%.6f\ndial=%.1f\nmode=%d\niq=%d\nrate=%d\nreceived=%.6f MHz %s\n", when, sound ? 0.0 : st.center_mhz,
             sound ? 0.0 : st.dial_hz, sound ? (st.mode == CW || st.mode == DIG ? st.mode : (int)USB) : st.mode, sound ? 0 : es->iq, sound ? 0 : es->rate,
             st.dial_hz * 1e-6, mode_name[st.mode]);
    write_file(data_dir + "/recordings/" + name + ".ini", b);
}


// -------------------------------------------------------------- side panel

// What comes in and where it goes.
static void io_section(float w, float gap)
{
    (void)gap;
    heading("INPUT AND OUTPUT");
    std::string in = st.source == RECORDING ? st.wav.substr(st.wav.find_last_of("/\\") + 1) : st.source < 0 ? "" : uses_questions(st.source) ? st.device : st.in_name;
    ImGui::PushFont(font_small);
    ImGui::TextDisabled("In");
    ImGui::SameLine(36 * S);
    ImGui::BeginGroup();
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + w - 36 * S);
    ImGui::TextUnformatted(in.empty() ? "not chosen" : in.c_str());
    if (phase == RUNNING) ImGui::TextDisabled("%s", format_text(es->rate, es->iq != 0, es->rf_channels, es->bits).c_str());
    ImGui::PopTextWrapPos();
    ImGui::EndGroup();
    ImGui::Spacing();
    ImGui::TextDisabled("Out");
    ImGui::SameLine(36 * S);
    ImGui::PopFont();
    ImGui::SetNextItemWidth(w - 36 * S);
    std::string shown = st.out_name.empty() ? "No sound" : st.out_name;
    if (ImGui::BeginCombo("##pout", shown.c_str(), ImGuiComboFlags_HeightLarge)) {
        if (ImGui::IsWindowAppearing()) out_devices = audio::outputs();
        std::string pick = st.out_name;
        if (ImGui::Selectable("No sound", pick.empty())) pick.clear();
        for (auto &d : out_devices) {
            ImGui::PushID(&d);
            if (ImGui::Selectable(d.c_str(), d == st.out_name)) pick = d;
            ImGui::PopID();
        }
        ImGui::EndCombo();
        if (pick != st.out_name) {
            st.out_name = pick;
            st.out_saved = false;
            save_settings();
            if (st.original_output && phase != OFF) start_receiver();
            else sound_restart = true;
        }
    }
    hint("For WSJT-X, MSHV and similar programs choose a virtual audio cable, and the other end of the cable as input there");
}

static void side_panel()
{
    float w = ImGui::GetContentRegionAvail().x, gap = 4 * S;
    heading("CONFIGURATION");
    ImGui::SetNextItemWidth(w);
    if (ImGui::BeginCombo("##cfg", st.name.empty() ? "None" : st.name.c_str(), ImGuiComboFlags_HeightLarge)) {
        config_menu();
        ImGui::EndCombo();
    }
    io_section(w, gap);
    heading("FILTER");
    struct P { const char *n; float lo, hi; };
    static const P presets[MODES][4] = {
        {{"1.8k", -2100, -300}, {"2.4k", -2700, -300}, {"2.7k", -2900, -200}, {"3.5k", -3600, -100}},
        {{"1.8k", 300, 2100}, {"2.4k", 300, 2700}, {"2.7k", 200, 2900}, {"3.5k", 100, 3600}},
        {{"50", -25, 25}, {"150", -75, 75}, {"300", -150, 150}, {"500", -250, 250}},
        {{"3k", 200, 3200}, {"4k", 200, 4200}, {"4.6k", 200, 4800}, {"1k", 1000, 2000}},
        {{"5k", -2500, 2500}, {"6k", -3000, 3000}, {"8k", -4000, 4000}, {"10k", -5000, 5000}},
        {{"8k", -4000, 4000}, {"10k", -5000, 5000}, {"12k", -6000, 6000}, {"15k", -7500, 7500}}};
    ImVec2 q((w - 3 * gap) / 4, 0);
    for (int i = 0; i < 4; i++) {
        const P &a = presets[st.mode][i];
        if (toggle(a.n, st.lo[st.mode] == a.lo && st.hi[st.mode] == a.hi, q)) set_filter(a.lo, a.hi), save_settings();
        if (i < 3) ImGui::SameLine(0, gap);
    }
    {
        // Free values. In LSB the numbers are below the dial, so they are shown as positive.
        bool lsb = st.mode == LSB;
        float lo = lsb ? -st.hi[st.mode] : st.lo[st.mode], hi = lsb ? -st.lo[st.mode] : st.hi[st.mode], wd = hi - lo;
        float third = (w - 2 * gap) / 3;
        bool c = false;
        ImGui::SetNextItemWidth(third);
        c |= ImGui::DragFloat("##flo", &lo, 5, -8000, 8000, "From %.0f");
        hint("Lower edge of the filter in Hz from the dial frequency. Drag or double click and type");
        ImGui::SameLine(0, gap);
        ImGui::SetNextItemWidth(third);
        c |= ImGui::DragFloat("##fhi", &hi, 5, -8000, 8000, "To %.0f");
        hint("Upper edge of the filter in Hz from the dial frequency");
        ImGui::SameLine(0, gap);
        ImGui::SetNextItemWidth(third);
        if (ImGui::DragFloat("##fwd", &wd, 5, 10, 16000, "%.0f Hz")) {
            float m = 0.5f * (lo + hi);
            lo = m - 0.5f * wd, hi = m + 0.5f * wd, c = true;
        }
        hint("Width. The middle stays where it is");
        if (c && hi - lo >= 30) {
            if (lsb) set_filter(-hi, -lo);
            else set_filter(lo, hi);
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) save_settings();
    }
    if (st.mode == CW) {
        ImGui::SetNextItemWidth(w);
        if (ImGui::SliderInt("##pitch", &st.pitch, 300, 1200, "Tone %d Hz")) {
            if (radio()) default_dial();
            send_filter();
            send_tune();
        }
    }

    heading("SOUND");
    ImGui::SetNextItemWidth(w - 62 * S - gap);
    ImGui::BeginDisabled(st.mode == DIG);
    if (ImGui::SliderFloat("##vol", &st.volume, 0, 100, "Volume %.0f")) send_controls();
    ImGui::EndDisabled();
    ImGui::SameLine(0, gap);
    if (toggle("Mute", st.mute, ImVec2(62 * S, 0))) st.mute = !st.mute, send_controls();
    if (st.mode != DIG) {
        bool a = st.agc != 0;
        if (ImGui::Checkbox("AGC", &a)) st.agc = a, send_controls();
        hint("Automatic gain. Strong and weak stations get the same volume");
        if (app.level >= ADVANCED && st.agc) {
            static const int sp[3][3] = {{1, 3, 1}, {2, 4, 2}, {3, 6, 4}};
            static const char *sn[4] = {"Fast", "Medium", "Slow", "Own values"};
            int k = 3;
            for (int i = 0; i < 3; i++)
                if (st.attack == sp[i][0] && st.release == sp[i][1] && st.hang == sp[i][2]) k = i;
            ImGui::SameLine();
            ImGui::SetNextItemWidth(-1);
            if (ImGui::Combo("##agcs", &k, sn, k == 3 ? 4 : 3) && k < 3) {
                st.attack = sp[k][0];
                st.release = sp[k][1];
                st.hang = sp[k][2];
                send_controls();
            }
            if (app.level == EXPERT) {
                bool c = false;
                ImGui::SetNextItemWidth(w);
                c |= ImGui::SliderInt("##at", &st.attack, 0, 9, "Attack %d");
                ImGui::SetNextItemWidth(w);
                c |= ImGui::SliderInt("##re", &st.release, 0, 9, "Release %d");
                ImGui::SetNextItemWidth(w);
                c |= ImGui::SliderInt("##ha", &st.hang, 0, 9, "Hang %d");
                if (c) send_controls();
            }
        }
    } else {
        ImGui::TextDisabled("Constant level for the decoder");
    }

    heading("NOISE");
    ImGui::BeginDisabled(st.mode == DIG);
    static const char *nf[4] = {"Off", "Hiss", "SMPS/LED", "Strong"};
    static const char *nh[4] = {"The sound is not changed", "Lowers steady background noise",
                                "Also removes mains noise from power supplies and LED lamps, and steady tones",
                                "The same with more effect"};
    ImVec2 half((w - gap) / 2, 0);
    for (int i = 0; i < 4; i++) {
        if (toggle(nf[i], st.noise == i && st.mode != DIG, half)) st.noise = i, send_controls();
        hint(nh[i]);
        if (!(i & 1)) ImGui::SameLine(0, gap);
    }
    ImGui::EndDisabled();
    // The pulse blanker is before the FFTs. In DIG it is a choice of its own,
    // off at first, as it changes what the decoders get.
    int &blank = st.mode == DIG ? st.dig_blanker : st.blanker;
    bool nb = blank != 0;
    if (ImGui::Checkbox("Pulse blanker", &nb)) blank = nb, send_controls();
    hint(st.mode == DIG ? "Removes short pulses before WSJT-X and other programs get the sound. Off at first in DIG: "
                          "a blanker set too low also cuts parts of the signals. Try it when pulses spoil the decoding"
                        : "Removes short pulses from ignitions and electric fences before the filter");
    if ((app.level >= ADVANCED || st.mode == DIG) && nb) {
        ImGui::SetNextItemWidth(w);
        if (ImGui::SliderFloat("##bl", &st.blanker_level, 2, 50, "Blank above %.0f x noise", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp)) send_controls();
        hint("A low value removes more, and also parts of strong signals. Watch the blanker % in the diagnostics: more than a few % cuts signals too");
    }

    if (tunable() && es->gain_step > 0) {
        heading("RECEIVER");
        auto gain = [&](int dir) {
            st.rf_gain = es->gain_now + dir * es->gain_step;
            st.gain_set = true;
            es->rf_gain = st.rf_gain;
            es->gain_seq = es->gain_seq + 1;
        };
        ImGui::AlignTextToFramePadding();
        ImGui::Text("RF gain %d dB", es->gain_now);
        hint("Gain in the receiver itself. Just enough to make the noise rise when the antenna is connected");
        ImGui::SameLine(w - 2 * 38 * S - gap);
        if (ImGui::Button("-", ImVec2(38 * S, 0))) gain(-1);
        ImGui::SameLine(0, gap);
        if (ImGui::Button("+", ImVec2(38 * S, 0))) gain(1);
    }

    heading("DISPLAY");
    static const char *pal[4] = {"Night", "Inferno", "Green", "Grey"};
    ImGui::SetNextItemWidth(w);
    ImGui::Combo("##pal", &st.palette, pal, 4);
    if (app.level >= ADVANCED) {
        static const char *av[4] = {"Fast spectrum", "Smooth a little", "Smooth", "Very smooth"};
        ImGui::SetNextItemWidth(w);
        ImGui::Combo("##avg", &st.average, av, 4);
        static const char *sp[3] = {"Slow waterfall", "Normal waterfall", "Fast waterfall"};
        ImGui::SetNextItemWidth(w);
        ImGui::Combo("##speed", &st.speed, sp, 3);
        ImGui::SetNextItemWidth(w);
        ImGui::SliderFloat("##range", &st.range_db, 20, 120, "Range %.0f dB");
        ImGui::Checkbox("Automatic level", &st.auto_level);
        if (!st.auto_level) {
            ImGui::SetNextItemWidth(w);
            ImGui::SliderFloat("##floor", &st.floor_db, -20, 120, "Lowest level %.0f dB");
        }
    }
    if (ImGui::Checkbox("Hold peaks", &st.peak)) peak_line.clear();

    heading("RECORD");
    bool run = phase == RUNNING;
    ImGui::BeginDisabled(!run);
    auto name = [](char *dst, const char *pre) {
        time_t t = time(NULL);
        strftime(dst, 40, pre, gmtime(&t));
    };
    bool ar = run && es->audio_rec;
    if (toggle(ar ? "Stop sound" : "Sound", ar, half)) {
        name(es->audio_rec_name, "sound-%Y%m%d-%H%M%S");
        es->audio_rec_seq = es->audio_rec_seq + 1;
        if (!ar) recording_note(es->audio_rec_name, true);
        say(ar ? "Recording stopped." : "Recording the sound.");
    }
    bool ir = run && es->iq_rec;
    if (app.level >= ADVANCED || ir) {
    ImGui::SameLine(0, gap);
    ImGui::BeginDisabled(st.source == RECORDING);
    if (toggle(ir ? "Stop input" : "Input", ir, half)) {
        name(es->iq_rec_name, "input-%Y%m%d-%H%M%S");
        es->iq_rec_seq = es->iq_rec_seq + 1;
        if (!ir) recording_note(es->iq_rec_name, false);
        say(ir ? "Recording stopped." : "Recording the input.");
    }
    ImGui::EndDisabled();
    }
    ImGui::EndDisabled();
}

static void menu_bar(GLFWwindow *win)
{
    if (!ImGui::BeginMenuBar()) return;
    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("Open recording...")) open_recording(win);
        if (ImGui::MenuItem("Show recordings")) platform::open_folder(data_dir + "/recordings");
        ImGui::Separator();
        if (ImGui::MenuItem("Exit")) glfwSetWindowShouldClose(win, 1);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Configuration")) {
        config_menu();
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Receiver")) {
        if (ImGui::MenuItem(phase == OFF ? "Start" : "Stop", "Space")) phase == OFF ? start_receiver() : stop_receiver();
        if (st.source == RECORDING && es && ImGui::MenuItem("Pause", NULL, es->pause != 0)) es->pause = !es->pause;
        if (ImGui::MenuItem("Type a frequency...", "F", false, phase == RUNNING && !radio())) show_frequency = true;
        if (ImGui::BeginMenu("Mode")) {
            for (int i = 0; i < MODES; i++) {
                if (radio() && (i == LSB || i == AM || i == FM)) continue;
                if (ImGui::MenuItem(radio() && i == USB ? "Voice" : mode_name[i], NULL, st.mode == i)) set_mode(i);
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Set up for", st.source >= 0)) {
            for (int i = 0; i < TASKS; i++) {
                if (radio() && !tasks[i].on_radio) continue;
                if (ImGui::MenuItem(tasks[i].name)) use_task(tasks[i]);
                hint(tasks[i].text);
            }
            ImGui::EndMenu();
        }
        ImGui::Separator();
        if (app.level == EXPERT && ImGui::MenuItem("Parameters of Linrad...", NULL, false, st.source >= 0)) open_parameters = true;
        if (ImGui::MenuItem("Settings...")) open_settings = true;
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("View")) {
        if (ImGui::MenuItem("Whole band")) view_lo = band_low(), view_hi = view_lo + band_span();
        if (ImGui::MenuItem("Around the station") && phase == RUNNING) around_station();
        ImGui::MenuItem("Hold peaks", NULL, &st.peak);
        ImGui::MenuItem("Automatic level", NULL, &st.auto_level);
        ImGui::Separator();
        if (ImGui::BeginMenu("Original windows")) {
            classic_menu();
            ImGui::EndMenu();
        }
        ImGui::Separator();
        static const char *ln[3] = {"Basic", "Advanced", "Expert"};
        for (int i = 0; i < 3; i++)
            if (ImGui::MenuItem(ln[i], NULL, app.level == i)) app.level = i, save_program();
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Help")) {
        if (ImGui::MenuItem("Help", "F1")) show_help = true;
        ImGui::MenuItem("Delay diagnostics", NULL, &show_delay);
        if (ImGui::MenuItem("Copy diagnostics")) copy_diagnostics();
        if (ImGui::MenuItem("About Linrad 2026")) show_about = true;
        ImGui::EndMenu();
    }
    ImGui::EndMenuBar();
}

// One item in the status line, moved to the next line if it does not fit.
static void status_item(ImU32 col, const std::string &t, const char *explain = NULL, bool first = false)
{
    float w = ImGui::CalcTextSize(t.c_str()).x;
    if (!first) {
        ImGui::SameLine(0, 18 * S);
        if (ImGui::GetContentRegionAvail().x < w) return;
    }
    ImGui::TextColored(ImColor(col), "%s", t.c_str());
    if (explain) hint(explain);
}

static void status_line()
{
    ImGui::PushFont(font_small);
    std::string s = phase == OFF ? "Stopped" : phase == STARTING ? "Starting" : phase == STOPPING ? "Stopping" : es->pause ? "Paused" : "Receiving";
    ImU32 c = phase == RUNNING ? COL_GREEN : COL_DIM;
    if (phase == RUNNING && es->input_missing && !es->pause) s = "No data from the input", c = COL_WARN;
    status_item(c, s, NULL, true);
    if (glfwGetTime() - notice_time < 6) status_item(COL_WARN, notice);
    std::string in = st.source == RECORDING ? st.wav.substr(st.wav.find_last_of("/\\") + 1) : st.source < 0 ? "" : uses_questions(st.source) ? st.device : st.in_name;
    status_item(COL_DIM, "Input: " + (in.empty() ? "not chosen" : in));
    if (phase == RUNNING) {
        char b[80];
        status_item(COL_DIM, format_text(es->rate, es->iq != 0, es->rf_channels, es->bits), "What the input delivers: rate, size of the samples, and what the channels mean");
        float l = es->input_db;
        snprintf(b, sizeof(b), l > -0.3f ? "Input overloaded" : "Level %.0f dB", l);
        status_item(l > -0.3f ? COL_RED : l > -3 ? COL_WARN : COL_DIM, b, "The strongest sample compared with the largest one that is possible");
        if (es->sound_peak > 0.98f) status_item(COL_WARN, "Volume too high");
        if (audio::playing()) {
            snprintf(b, sizeof(b), "Sound buffer %.0f ms, gaps %d", 1000 * audio::delay(), audio::gaps());
            status_item(COL_DIM, b, "Time the sound waits between Linrad and the loudspeaker. The processing of Linrad comes on top of it");
        }
        snprintf(b, sizeof(b), "CPU %.0f%%", es->cpu_percent);
        status_item(COL_DIM, b);
    }
    status_item(COL_DIM, "Sound: " + (st.out_name.empty() ? std::string("off") : st.out_name));
    if (st.net_out) status_item(COL_DIM, "Network: sending");
    ImGui::PopFont();
}

static void window(GLFWwindow *win)
{
    const ImGuiViewport *v = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(v->Pos);
    ImGui::SetNextWindowSize(v->Size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    ImGui::Begin("main", NULL, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_MenuBar |
                                   ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(2);
    menu_bar(win);
    top_bar();
    float status_h = font_small->FontSize + 10 * S, panel = 236 * S;
    ImVec2 a = ImGui::GetContentRegionAvail();
    ImGui::BeginChild("graph", ImVec2(a.x - panel - 10 * S, a.y - status_h), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    graphs();
    ImGui::EndChild();
    ImGui::SameLine(0, 10 * S);
    ImGui::BeginChild("panel", ImVec2(panel, a.y - status_h));
    side_panel();
    ImGui::EndChild();
    status_line();
    if (!ImGui::GetIO().WantTextInput && !classic_focus && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
        if (ImGui::IsKeyPressed(ImGuiKey_Space, false) && !ImGui::GetIO().NavVisible) phase == OFF ? start_receiver() : stop_receiver();
        if (ImGui::IsKeyPressed(ImGuiKey_M, false)) st.mute = !st.mute, send_controls();
        if (ImGui::IsKeyPressed(ImGuiKey_F, false) && phase == RUNNING && !radio()) show_frequency = true;
        if (ImGui::IsKeyPressed(ImGuiKey_F1, false)) show_help = true;
        int dir = ImGui::IsKeyPressed(ImGuiKey_RightArrow) - ImGui::IsKeyPressed(ImGuiKey_LeftArrow);
        if (dir && !ImGui::GetIO().NavVisible && !radio()) tune(std::floor(st.dial_hz / app.step + 0.5) * app.step + dir * app.step);
    }
    classic_draw();
    settings_window(win);
    wizard(win);
    parameter_window();
    config_windows();
    other_windows();
    ImGui::End();
}

int main(int argc, char **argv)
{
    std::string play;
    bool play_iq = true;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--sound")) play_iq = false;
        else play = argv[i];
    }
    data_dir = platform::data_folder();
    load_program();
    list_configs();
    bool found = false;
    for (auto &c : configs) found |= c.id == app.config;
    if (!found) app.config = configs.empty() ? "" : configs[0].id;
    if (!app.config.empty()) st = read_settings(config_dir(app.config));
    if (!play.empty()) {
        // linrad-2026 [--sound] file
        app.config = "";
        for (auto &c : configs)
            if (c.name == "Recordings") app.config = c.id;
        if (app.config.empty()) {
            Settings s;
            s.out_name = st.out_name;
            st = s;
            app.config = new_config_id();
        }
        else st = read_settings(config_dir(app.config));
        st.name = "Recordings";
        st.source = RECORDING;
        st.wav = fs::absolute(P(play)).u8string();
        look_at_recording(st);
        if (!play_iq) st.wav_iq = false;
        no_mode_for_sound(st);
        save_settings();
        list_configs();
    }
    platform::run_steadily();
    if (!glfwInit()) return 1;
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
    GLFWwindow *win = glfwCreateWindow(app.win_w, app.win_h, APP_NAME, NULL, NULL);
    if (!win) {
        glfwTerminate();
        return 1;
    }
    glfwSetWindowSizeLimits(win, 900, 560, GLFW_DONT_CARE, GLFW_DONT_CARE);
    glfwMakeContextCurrent(win);
    glfwSwapInterval(1);
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = NULL;
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui_ImplGlfw_InitForOpenGL(win, true);
    ImGui_ImplOpenGL2_Init();
    float made = 0;
    if (st.source < 0) open_wizard = true;
    else start_receiver();
    while (!glfwWindowShouldClose(win)) {
        if (glfwGetWindowAttrib(win, GLFW_ICONIFIED)) glfwWaitEventsTimeout(0.1);
        else glfwWaitEventsTimeout(0.012);
        float sx = 1, sy = 1;
        glfwGetWindowContentScale(win, &sx, &sy);
        S = sx * app.text;
        if (S != made) {
            made = S;
            load_fonts();
            set_style();
            ImGui_ImplOpenGL2_DestroyFontsTexture();
            ImGui_ImplOpenGL2_CreateFontsTexture();
        }
        watch_engine();
        watch_sound();
        watch_question();
        // Volume, colours and so on are saved a little later than changed.
        static double saved = 0;
        static std::string before;
        if (glfwGetTime() - saved > 3 && phase == RUNNING) {
            saved = glfwGetTime();
            std::string now = settings_text(st);
            if (now != before) save_settings(), before = now;
        }
        read_spectrum();
        ImGui_ImplOpenGL2_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        window(win);
        ImGui::Render();
        int w, h;
        glfwGetFramebufferSize(win, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(0.07f, 0.09f, 0.12f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(win);
    }
    glfwGetWindowSize(win, &app.win_w, &app.win_h);
    save_settings();
    if (es) es->quit = 1;
    for (int i = 0; i < 40 && platform::engine_running(); i++) glfwWaitEventsTimeout(0.05);
    platform::kill_engine();
    platform::close_shared();
    ImGui_ImplOpenGL2_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(win);
    glfwTerminate();
    return 0;
}
