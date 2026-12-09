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

namespace {
ma_context ctx;
bool have_ctx = false;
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

// An adaptive buffer. It grows when the sound had to wait for the engine,
// and shrinks when it was larger than needed for a while. The clocks of the
// input and the output differ a little, so the sound is played slightly
// faster or slower to keep the buffer where it should be.
int32_t target = 0, window_min = 0, window_frames = 0, gap_age = 0;
// Frames played since the start. Gaps in the first seconds come from the
// start of the engine and the driver, not from an uneven input.
int64_t played = 0;
double frac = 0, avg = 0;

void callback(ma_device *, void *out, const void *, ma_uint32 n)
{
    int16_t *o = (int16_t *)out;
    ENGINE_SHARED *es = src;
    if (!es || es->audio_rate <= 0) {
        memset(o, 0, (size_t)n * 4);
        return;
    }
    int rate = es->audio_rate;
    // The engine writes the samples first and then this count, with a
    // release fence. The acquire fence here keeps the samples from being
    // read before the count (code review of 2026-12-09).
    uint32_t w = es->audio_written;
    std::atomic_thread_fence(std::memory_order_acquire);
    int32_t avail = (int32_t)(w - rpos);
    int block = es->audio_block > 0 ? es->audio_block : 1024;
    int32_t least = block + (int32_t)n + base_frames;
    if (target < least) target = least;
    if (avail < 0 || avail > LE_AUDIO * 3 / 4) primed = false;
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
        window_min = avail;
        window_frames = 0;
    }
    if (avail < window_min) window_min = avail;
    window_frames += n;
    gap_age += n;
    played += n;
    if (window_frames > 2 * rate) {
        // Always more than needed: play the extra now, it is old.
        // Only half of it, and only if no gap came lately, so it does not swing.
        int32_t extra = (window_min - (int32_t)n - base_frames) / 2;
        if (extra > rate / 100 && gap_age > 5 * rate) {
            rpos += (uint32_t)extra;
            avail -= extra;
            avg -= extra;
            target = std::max(least, target - extra);
        }
        window_min = avail;
        window_frames = 0;
    }
    // The level, smoothed over some seconds, decides the speed.
    avg += (avail - avg) * (double)n / (4.0 * rate);
    double step = 1 + (avg - target) / (4.0 * rate);
    step = std::min(std::max(step, 0.98), 1.02);
    buffered = (float)avail;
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
    es->audio_read = rpos;
    if (i < n) {
        memset(o + 2 * i, 0, (size_t)(n - i) * 4);
        primed = false;
        // Only as much more as one block and one period of the driver.
        if (played > 3 * rate) {
            gap_count++;
            target = std::min(target + block + (int32_t)n, (int32_t)(LE_AUDIO / 2));
            gap_age = 0;
        }
    }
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
    if (!context()) {
        error = "No sound system was found.";
        return false;
    }
    ma_device_info *p, *c;
    ma_uint32 np, nc;
    if (ma_context_get_devices(&ctx, &p, &np, &c, &nc) != MA_SUCCESS) np = 0;
    // The name may be shortened, as Windows did in older lists.
    int found = -1;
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
    rpos = es->audio_written;
    primed = false;
    gap_count = 0;
    target = 0;
    played = 0;
    base_frames = rate * (low_delay ? 15 : 40) / 1000;
    if (ma_device_init(&ctx, &cfg, &dev) != MA_SUCCESS) {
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
    es->audio_read = rpos;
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
