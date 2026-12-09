// Plays the sound that the engine makes. Part of Linrad 2026, MIT license.
#define MINIAUDIO_IMPLEMENTATION
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#include "../../third_party/miniaudio/miniaudio.h"
#include "audio.h"
#include <atomic>
#include <cstring>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <chrono>

namespace {
ma_context ctx, ctx_null;
bool have_ctx = false, have_null = false;
ma_device dev;
bool open_dev = false;
// miniaudio's mutex: MinGW with win32 threads has no std::mutex.
struct Lock {
    ma_mutex m;
    Lock() { ma_mutex_init(&m); }
    ~Lock() { ma_mutex_uninit(&m); }
};
struct Guard {
    Lock &l;
    explicit Guard(Lock &x) : l(x) { ma_mutex_lock(&l.m); }
    ~Guard() { ma_mutex_unlock(&l.m); }
};
Lock lock;

ENGINE_SHARED *volatile src = NULL;
uint32_t rpos = 0;
bool primed = false;
std::atomic<int> base_frames(0), gap_count(0);
std::atomic<float> buffered(0);
float driver_delay = 0;

bool context()
{
    if (!have_ctx) have_ctx = ma_context_init(NULL, 0, NULL, &ctx) == MA_SUCCESS;
    return have_ctx;
}

// "null": a device without sound that takes samples in real time, for tests
// on computers without a sound card.
bool context_null()
{
    ma_backend b = ma_backend_null;
    if (!have_null) have_null = ma_context_init(&b, 1, NULL, &ctx_null) == MA_SUCCESS;
    return have_null;
}

// Measured in the callback, read from other threads.
std::atomic<int64_t> st_callbacks(0);
std::atomic<int> st_overruns(0), st_late(0), st_max_frames(0), st_skips(0);
std::atomic<float> st_cb_max(0), st_cb_sum(0), st_speed(1), st_target(0), st_wait(0);
std::atomic<int> st_period(0);

// An adaptive buffer. The engine gives its sound in steps, and sometimes
// waits longer between them. The buffer must last over the longest wait,
// so the player measures the waits and holds the buffer at the longest one
// of the last 2 minutes, plus one step, one period of the driver and a margin.
// The clocks of the input and the output differ a little, so the sound is
// played slightly faster or slower to keep the buffer where it should be.
int32_t target = 0;
double last_change = -1, win_start = 0;
uint32_t last_w = 0;
// The longest wait in each of the last twelve 10 s windows: long waits
// came once or twice a minute on Windows, so 2 minutes are remembered.
const int WINS = 12;
float win[WINS] = {0};
int win_i = 0;
// Frames played since the start. Gaps in the first seconds come from the
// start of the engine and the driver, not from an uneven input.
int64_t played = 0;
double frac = 0, avg = 0;

void callback_body(void *out, ma_uint32 n)
{
    int16_t *o = (int16_t *)out;
    ENGINE_SHARED *es = src;
    if (!es || es->audio_rate <= 0) {
        memset(o, 0, (size_t)n * 4);
        return;
    }
    int rate = es->audio_rate;
    // Pairs with the release store of the engine: the samples below w
    // are in the memory. See the protocol in engine_shared.h.
    uint32_t w = __atomic_load_n(&es->audio_written, __ATOMIC_ACQUIRE);
    int32_t avail = (int32_t)(w - rpos);
    int block = es->audio_block > 0 ? es->audio_block : 1024;
    int32_t least = block + (int32_t)n + base_frames;
    // How long the engine has kept us waiting. Not in the first 3 s,
    // when the engine and the driver start.
    double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (last_change < 0 || w != last_w) {
        if (last_change >= 0 && played > 3 * rate) win[win_i] = std::max(win[win_i], (float)(now - last_change));
        last_change = now;
        last_w = w;
    } else if (played > 3 * rate) {
        win[win_i] = std::max(win[win_i], (float)(now - last_change));
    }
    if (now - win_start > 10) {
        win_start = now;
        win_i = (win_i + 1) % WINS;
        win[win_i] = 0;
    }
    float wait = 0;
    for (float x : win) wait = std::max(wait, x);
    st_wait = wait;
    target = std::min(least + (int32_t)(wait * rate), (int32_t)(LE_AUDIO / 2));
    if (avail < 0 || avail > LE_AUDIO * 3 / 4) {
        // So far behind that frames may have been overwritten.
        if (primed) st_overruns++;
        primed = false;
    }
    if (!primed) {
        if (avail < target) {
            memset(o, 0, (size_t)n * 4);
            return;
        }
        rpos = w - target;
        avail = target;
        frac = 0;
        avg = target;
        primed = true;
    }
    // Far more than the buffer is held at, as when the engine gives a lump
    // of sound at the start: that sound is old. Playing it faster would
    // take half a minute, so it is skipped.
    if (avail > target + (int32_t)(wait * rate) + rate / 10) {
        rpos = w - target;
        avail = target;
        avg = target;
        frac = 0;
        st_skips++;
    }
    played += n;
    // The level, smoothed over some seconds, decides the speed.
    avg += (avail - avg) * (double)n / (4.0 * rate);
    double step = 1 + (avg - target) / (4.0 * rate);
    step = std::min(std::max(step, 0.98), 1.02);
    buffered = (float)avail;
    st_speed = (float)step;
    st_target = (float)target / rate;
    if (avail > st_max_frames) st_max_frames = avail;
    uint32_t i = 0;
    for (; i < n; i++) {
        if ((int32_t)(w - rpos) < 2) break;
        uint32_t j0 = rpos & (LE_AUDIO - 1), j1 = (rpos + 1) & (LE_AUDIO - 1);
        double f = frac;
        o[2 * i] = (int16_t)(es->audio[2 * j0] * (1 - f) + es->audio[2 * j1] * f);
        o[2 * i + 1] = (int16_t)(es->audio[2 * j0 + 1] * (1 - f) + es->audio[2 * j1 + 1] * f);
        frac += step;
        while (frac >= 1) frac -= 1, rpos++;
    }
    __atomic_store_n(&es->audio_read, rpos, __ATOMIC_RELAXED);
    if (i < n) {
        memset(o + 2 * i, 0, (size_t)(n - i) * 4);
        primed = false;
        // The wait that made the gap is in win[] now, so the buffer
        // is made larger when it starts again.
        if (played > 3 * rate) gap_count++;
    }
}
// Times the callback: a callback that takes much of its period is a risk of gaps.
void callback(ma_device *, void *out, const void *, ma_uint32 n)
{
    auto t0 = std::chrono::steady_clock::now();
    callback_body(out, n);
    float ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count();
    ENGINE_SHARED *es = src;
    int rate = es && es->audio_rate > 0 ? es->audio_rate : 48000;
    st_callbacks++;
    st_period = (int)n;
    st_cb_sum = st_cb_sum + ms;
    if (ms > st_cb_max) st_cb_max = ms;
    if (ms > 500.0f * n / rate) st_late++;
}
} // namespace

std::vector<std::string> audio::outputs()
{
    std::vector<std::string> v;
    Guard g(lock);
    if (!context()) return v;
    ma_device_info *p, *c;
    ma_uint32 np, nc;
    if (ma_context_get_devices(&ctx, &p, &np, &c, &nc) != MA_SUCCESS) return v;
    for (ma_uint32 i = 0; i < np; i++) v.push_back(p[i].name);
    return v;
}

void audio::stop()
{
    Guard g(lock);
    if (open_dev) ma_device_uninit(&dev);
    if (src) src->player_ms = 0;
    open_dev = false;
    src = NULL;
}

bool audio::start(ENGINE_SHARED *es, const std::string &device, bool low_delay, std::string &error)
{
    stop();
    Guard g(lock);
    bool null_dev = device == "null";
    ma_context *cx = null_dev ? &ctx_null : &ctx;
    if (!(null_dev ? context_null() : context())) {
        error = "No sound system was found.";
        return false;
    }
    ma_device_info *p, *c;
    ma_uint32 np, nc;
    if (ma_context_get_devices(cx, &p, &np, &c, &nc) != MA_SUCCESS) np = 0;
    // The name may be shortened, as Windows did in older lists.
    int found = -1;
    if (null_dev && np > 0) found = 0;
    for (ma_uint32 i = 0; i < np && found < 0; i++)
        if (device == p[i].name) found = (int)i;
    for (ma_uint32 i = 0; i < np && found < 0; i++)
        if (device.size() >= 8 && std::string(p[i].name).compare(0, device.size(), device) == 0) found = (int)i;
    if (found < 0) {
        error = "The sound output \"" + device + "\" is not connected.";
        return false;
    }
    int rate = es->audio_rate > 0 ? es->audio_rate : 48000;
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.pDeviceID = &p[found].id;
    cfg.playback.format = ma_format_s16;
    cfg.playback.channels = 2;
    cfg.sampleRate = (ma_uint32)rate;
    cfg.dataCallback = callback;
    cfg.performanceProfile = ma_performance_profile_low_latency;
    cfg.periodSizeInMilliseconds = low_delay ? 10 : 20;
    cfg.periods = 2;
    src = es;
    rpos = __atomic_load_n(&es->audio_written, __ATOMIC_ACQUIRE);
    primed = false;
    gap_count = 0;
    target = 0;
    played = 0;
    last_change = -1;
    win_start = 0;
    for (float &x : win) x = 0;
    base_frames = rate * (low_delay ? 15 : 40) / 1000;
    st_callbacks = 0;
    st_overruns = 0;
    st_skips = 0;
    st_late = 0;
    st_max_frames = 0;
    st_cb_max = 0;
    st_cb_sum = 0;
    if (ma_device_init(cx, &cfg, &dev) != MA_SUCCESS) {
        src = NULL;
        error = "The sound output \"" + device + "\" can not be opened. Another program may use it.";
        return false;
    }
    driver_delay = (float)(dev.playback.internalPeriodSizeInFrames * dev.playback.internalPeriods) /
                   (float)(dev.playback.internalSampleRate > 0 ? dev.playback.internalSampleRate : rate);
    if (ma_device_start(&dev) != MA_SUCCESS) {
        ma_device_uninit(&dev);
        src = NULL;
        error = "The sound output \"" + device + "\" does not start.";
        return false;
    }
    __atomic_store_n(&es->audio_read, rpos, __ATOMIC_RELAXED);
    es->player_ms = 1000 * driver_delay;
    open_dev = true;
    return true;
}

bool audio::playing() { return open_dev; }

float audio::delay()
{
    ENGINE_SHARED *es = src;
    if (!open_dev || !es || es->audio_rate <= 0) return 0;
    return buffered / (float)es->audio_rate + driver_delay;
}

int audio::gaps() { return gap_count; }

audio::Stats audio::stats(bool reset_peaks)
{
    Stats s;
    ENGINE_SHARED *es = src;
    int rate = es && es->audio_rate > 0 ? es->audio_rate : 48000;
    s.callbacks = st_callbacks;
    s.period_ms = 1000.0f * st_period / rate;
    s.callback_max_ms = st_cb_max;
    s.callback_avg_ms = s.callbacks > 0 ? st_cb_sum / (float)s.callbacks : 0;
    s.late_callbacks = st_late;
    s.buffer_ms = open_dev ? 1000 * buffered / rate : 0;
    s.buffer_max_ms = 1000.0f * st_max_frames / rate;
    s.target_ms = 1000 * st_target;
    s.driver_ms = 1000 * driver_delay;
    s.speed = st_speed;
    s.wait_ms = 1000 * st_wait;
    s.gaps = gap_count;
    s.overruns = st_overruns;
    s.skips = st_skips;
    if (reset_peaks) st_cb_max = 0, st_max_frames = 0;
    return s;
}
