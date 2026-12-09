// Long test of the sound path: the engine and the player of Linrad 2026,
// without the window. Part of Linrad 2026, MIT license.
//
//   linrad-2026-stress [options]
//     --minutes N        how long, default 60
//     --output NAME      sound output by name or the first letters of it,
//                        "null" for no sound card (default)
//     --input NAME       a sound input instead of the test recording (Windows)
//     --wav FILE         a recording of radio sound, 12 kHz mono; a test
//                        recording is made when none is given
//     --low-delay        Quick with Low delay
//     --wrap             start the counters of the sound ring so that they
//                        wrap past 2^32 after 40 s
//     --measure-every M  delay test every M minutes, default 5, first after 1
//     --csv FILE         one line each second, default stress.csv
//     --max-gaps N       gaps allowed after the first 30 s, default 0 with
//                        the null output, else 1 for each 10 minutes
//     --list             show the sound outputs and inputs and stop
//
// The result is written at the end, with PASS or FAIL for each rule; the exit
// code is 0 when all passed. See docs/AUDIO_STRESS_TEST.md.

#include "platform.h"
#include "audio.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <string>
#include <vector>

// MinGW with win32 threads has no sleep in the standard library.
#ifdef _WIN32
#include <windows.h>
static void sleep_ms(int ms) { Sleep(ms); }
#else
#include <unistd.h>
static void sleep_ms(int ms) { usleep(ms * 1000); }
#endif

static double now_s()
{
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// 120 s of radio-like sound: "a" sounds of different lengths with pauses,
// over noise. The engine plays it again and again.
static bool make_test_wav(const std::string &f)
{
    const int r = 12000, secs = 120;
    std::vector<int16_t> x((size_t)r * secs);
    uint32_t seed = 1;
    auto rnd = [&]() { seed = seed * 1103515245u + 12345u; return ((seed >> 8) & 0xffff) / 65536.0; };
    for (auto &v : x) v = (int16_t)((rnd() - 0.5) * 120);
    double t = 0.7;
    while (t < secs - 1) {
        double len = 0.25 + 0.35 * rnd(), f0 = 110 + 60 * rnd();
        int a = (int)(t * r), b = (int)((t + len) * r);
        for (int i = a; i < b && i < (int)x.size(); i++) {
            double tt = (double)(i - a) / r, s = 0;
            for (int k = 1; k < 20 && f0 * k < 3500; k++) s += sin(2 * 3.14159265358979 * f0 * k * tt) / k;
            double env = std::min(1.0, std::min(tt / 0.03, (len - tt) / 0.05));
            x[i] = (int16_t)std::max(-32000.0, std::min(32000.0, x[i] + 5000 * s * env));
        }
        t += len + 0.4 + 1.1 * rnd();
    }
    FILE *o = fopen(f.c_str(), "wb");
    if (!o) return false;
    uint32_t data = (uint32_t)(x.size() * 2), v32;
    uint16_t v16;
    fwrite("RIFF", 1, 4, o); v32 = 36 + data; fwrite(&v32, 4, 1, o); fwrite("WAVEfmt ", 1, 8, o);
    v32 = 16; fwrite(&v32, 4, 1, o); v16 = 1; fwrite(&v16, 2, 1, o); v16 = 1; fwrite(&v16, 2, 1, o);
    v32 = r; fwrite(&v32, 4, 1, o); v32 = r * 2; fwrite(&v32, 4, 1, o); v16 = 2; fwrite(&v16, 2, 1, o);
    v16 = 16; fwrite(&v16, 2, 1, o); fwrite("data", 1, 4, o); fwrite(&data, 4, 1, o);
    fwrite(x.data(), 2, x.size(), o);
    fclose(o);
    return true;
}

struct Rule {
    std::string name, value;
    bool pass;
};

int main(int argc, char **argv)
{
    double minutes = 60, measure_every = 5;
    std::string output = "null", input, wav, csv = "stress.csv";
    bool low_delay = false, wrap = false;
    int max_gaps = -1;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto val = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (a == "--minutes") minutes = atof(val().c_str());
        else if (a == "--output") output = val();
        else if (a == "--input") input = val();
        else if (a == "--wav") wav = val();
        else if (a == "--low-delay") low_delay = true;
        else if (a == "--wrap") wrap = true;
        else if (a == "--measure-every") measure_every = atof(val().c_str());
        else if (a == "--csv") csv = val();
        else if (a == "--max-gaps") max_gaps = atoi(val().c_str());
        else if (a == "--list") {
            printf("Sound outputs:\n");
            for (auto &s : audio::outputs()) printf("  %s\n", s.c_str());
            std::vector<std::string> in = platform::sound_devices(false);
            if (!in.empty()) printf("Sound inputs:\n");
            for (auto &s : in) printf("  %s\n", s.c_str());
            return 0;
        }
        else {
            printf("Unknown option %s. See the top of src/gui/stress.cpp or docs/AUDIO_STRESS_TEST.md.\n", a.c_str());
            return 2;
        }
    }
    if (minutes < 1) minutes = 1;
    if (max_gaps < 0) max_gaps = output == "null" ? 0 : std::max(1, (int)(minutes / 10));
    const double warm = 30;

    platform::run_steadily();
    std::string folder = platform::data_folder() + "/stress-test";
    platform::make_folder(folder);
    if (wav.empty()) {
        wav = folder + "/test-sound.wav";
        if (!make_test_wav(wav)) {
            printf("Could not write %s\n", wav.c_str());
            return 2;
        }
    }
    ENGINE_SHARED *es = platform::create_shared();
    if (!es) {
        printf("No shared memory.\n");
        return 2;
    }
    es->task = LE_TASK_RECEIVE;
    es->source = LE_SOURCE_WAV;
    if (!input.empty()) {
        std::vector<std::string> d = platform::sound_devices(false);
        int n = -1;
        for (size_t i = 0; i < d.size() && n < 0; i++)
            if (d[i].compare(0, input.size(), input) == 0) n = (int)i;
        if (n < 0) {
            printf("The input \"%s\" is not there. Inputs:\n", input.c_str());
            for (auto &s : d) printf("  %s\n", s.c_str());
            return 2;
        }
        es->source = LE_SOURCE_SOUND;
        es->in_device = n;
        es->in_rate = 12000;
    }
    std::string p = platform::engine_path(wav);
    strncpy(es->wav_path, p.c_str(), sizeof(es->wav_path) - 1);
    es->wav_repeat = 1;
    es->rx_mode = 3; // MODE_SSB, "Voice"
    es->out_device = LE_NO_SOUND;
    es->use_blanker = 1;
    es->fast = 1;
    es->low_delay = low_delay;
    es->d_measured = -1;
    es->filter_half = 1200;
    es->bfo_hz = -1500;
    es->filter_seq = 1;
    es->agc = 1;
    es->agc_attack = 3;
    es->agc_release = 6;
    es->agc_hang = 4;
    es->blanker_level = 5;
    es->volume = 1;
    if (wrap) {
        // 40 s of sound before the counters pass 2^32.
        uint32_t s = 0u - 40u * 48000u;
        es->audio_written = s;
        es->audio_read = s;
    }
    std::string err;
    if (!platform::start_engine(err, folder)) {
        printf("%s\n", err.c_str());
        return 2;
    }
    printf("Linrad 2026 stress test: %.0f min, output %s, %s, Quick%s%s\n", minutes, output.c_str(),
           input.empty() ? "test recording" : ("input " + input).c_str(), low_delay ? " with Low delay" : "", wrap ? ", wrap" : "");
    fflush(stdout);

    FILE *f = fopen(csv.c_str(), "w");
    if (f) fprintf(f, "time_s,frames_written,gaps,overruns,buffer_ms,buffer_max_ms,target_ms,driver_ms,speed,"
                      "callback_max_ms,callback_avg_ms,late_callbacks,engine_cpu,engine_parts_ms,delay_ms,match,stall_ms,wait_ms,skips\n");
    double t0 = now_s(), last_row = t0, next_test = t0 + 60, started = 0;
    bool tuned = false, playing = false, engine_lost = false, crossed = false;
    int gaps_at_warm = -1, late_at_warm = -1, gaps_near_wrap = 0, wrap_gaps_before = 0;
    double wrap_time = -1;
    float buf_max_after_warm = 0, cpu_max = 0;
    std::vector<double> delays;
    int tests = 0, tests_found = 0;
    uint32_t prev_w = es->audio_written;
    // The longest time without new sound from the engine: a gap that comes
    // after a long stall is the input or the engine, not the player.
    double last_new = 0, stall = 0, stall_max_after_warm = 0;
    while (now_s() - t0 < minutes * 60) {
        es->gui_alive = es->gui_alive + 1;
        sleep_ms(20);
        double t = now_s();
        if (!platform::engine_running() || es->state == LE_ERROR) {
            engine_lost = true;
            printf("The engine stopped%s%s\n", es->state == LE_ERROR ? ": " : ".", es->state == LE_ERROR ? es->error_text : "");
            break;
        }
        if (es->state != LE_RUNNING) continue;
        if (!tuned && es->bins > 0) {
            es->tune_hz = 1500;
            es->tune_seq = es->tune_seq + 1;
            tuned = true;
        }
        if (!playing && es->audio_rate > 0) {
            if (!audio::start(es, output, low_delay, err)) {
                printf("%s\n", err.c_str());
                platform::kill_engine();
                return 2;
            }
            playing = true;
            started = t;
        }
        if (!playing) continue;
        uint32_t w = __atomic_load_n(&es->audio_written, __ATOMIC_ACQUIRE);
        if (wrap && !crossed && w < prev_w) crossed = true, wrap_time = t, wrap_gaps_before = audio::gaps();
        if (w != prev_w) {
            if (last_new > 0) stall = std::max(stall, t - last_new);
            last_new = t;
        }
        prev_w = w;
        if (wrap_time > 0 && t - wrap_time > 2 && t - wrap_time < 2.1) gaps_near_wrap = audio::gaps() - wrap_gaps_before;
        // Delay tests.
        // A test takes up to 16 s; none that can not end before the run.
        if (t >= next_test && t + 20 < t0 + minutes * 60 && es->d_test != 1 && es->d_test != 2) {
            es->d_test = 1;
            tests++;
            next_test = t + measure_every * 60;
        }
        static int last_test_state = 0;
        if (es->d_test != last_test_state) {
            if (es->d_test == 3) delays.push_back(es->d_measured), tests_found++;
            last_test_state = es->d_test;
        }
        if (t - last_row >= 1) {
            last_row = t;
            audio::Stats s = audio::stats(true);
            double run = t - started;
            if (run >= warm && gaps_at_warm < 0) gaps_at_warm = s.gaps, late_at_warm = s.late_callbacks;
            if (run >= warm) {
                buf_max_after_warm = std::max(buf_max_after_warm, s.buffer_max_ms);
                cpu_max = std::max(cpu_max, (float)es->cpu_percent);
                stall_max_after_warm = std::max(stall_max_after_warm, stall);
            }
            float parts = 0;
            for (int i = 0; i < LE_DELAY_PARTS; i++) parts += es->d_part[i];
            if (f) {
                fprintf(f, "%.0f,%u,%d,%d,%.1f,%.1f,%.1f,%.1f,%.4f,%.3f,%.3f,%d,%.1f,%.0f,%s,%.2f,%.0f,%.0f,%d\n", t - t0, w, s.gaps, s.overruns, s.buffer_ms,
                        s.buffer_max_ms, s.target_ms, s.driver_ms, s.speed, s.callback_max_ms, s.callback_avg_ms, s.late_callbacks, es->cpu_percent,
                        parts, es->d_test == 3 ? std::to_string((int)es->d_measured).c_str() : "", es->d_match, 1000 * stall, s.wait_ms, s.skips);
                fflush(f);
            }
            stall = 0;
            static int shown_min = 0;
            int mn = (int)((t - t0) / 60);
            if (mn > shown_min && (shown_min = mn) > 0)
                printf("%3.0f min  gaps %d  buffer %.0f ms (max %.0f)  callback max %.2f ms  delay %s\n", (t - t0) / 60, s.gaps, s.buffer_ms,
                       s.buffer_max_ms, s.callback_max_ms, delays.empty() ? "-" : (std::to_string((int)delays.back()) + " ms").c_str()), fflush(stdout);
        }
    }
    audio::Stats s = audio::stats();
    float blk[4] = {es->d_in_block, es->d_fft1, es->d_fft2, es->d_fft3};
    int ablock = es->audio_block;
    audio::stop();
    es->quit = 1;
    for (int i = 0; i < 100 && platform::engine_running(); i++) sleep_ms(50);
    platform::kill_engine();
    if (f) fclose(f);

    // ---- the result
    std::vector<Rule> r;
    char b[200];
    r.push_back({"Engine ran to the end", engine_lost ? "stopped" : "yes", !engine_lost});
    int gaps = gaps_at_warm < 0 ? s.gaps : s.gaps - gaps_at_warm;
    snprintf(b, sizeof(b), "%d after the first %.0f s (allowed %d), %d in all", gaps, warm, max_gaps, s.gaps);
    r.push_back({"Gaps", b, gaps_at_warm >= 0 && gaps <= max_gaps});
    snprintf(b, sizeof(b), "%d", s.overruns);
    r.push_back({"Player fell behind the ring", b, s.overruns == 0});
    int late = late_at_warm < 0 ? s.late_callbacks : s.late_callbacks - late_at_warm;
    snprintf(b, sizeof(b), "%d callbacks over half their period of %.1f ms; average %.3f ms", late, s.period_ms, s.callback_avg_ms);
    r.push_back({"Late callbacks", b, late == 0});
    snprintf(b, sizeof(b), "%.0f ms highest after the first %.0f s (limit 500)", buf_max_after_warm, warm);
    r.push_back({"Buffer", b, buf_max_after_warm <= 500});
    if (delays.size() >= 2) {
        double lo = delays[0], hi = delays[0];
        for (double d : delays) lo = std::min(lo, d), hi = std::max(hi, d);
        snprintf(b, sizeof(b), "first %.0f ms, last %.0f ms, %.0f to %.0f ms, %d of %d tests found", delays.front(), delays.back(), lo, hi, tests_found, tests);
        r.push_back({"Delay stays the same", b, hi - lo <= 60 && tests_found == tests});
    } else {
        snprintf(b, sizeof(b), "%d of %d tests found; at least two are needed", tests_found, tests);
        r.push_back({"Delay stays the same", b, false});
    }
    if (wrap) {
        snprintf(b, sizeof(b), crossed ? "passed 2^32, %d gaps in the 2 s after" : "did not pass 2^32", gaps_near_wrap);
        r.push_back({"Counters wrap", b, crossed && gaps_near_wrap == 0});
    }
    snprintf(b, sizeof(b), "%d times old sound skipped, far more than the buffer was held at", s.skips);
    r.push_back({"Skipped (information)", b, true});
    snprintf(b, sizeof(b), "%.0f ms longest without new sound after the first %.0f s; longer than the buffer means the gap came from the input or the engine",
             1000 * stall_max_after_warm, warm);
    r.push_back({"Engine output stalls (information)", b, true});
    snprintf(b, sizeof(b), "input %.0f ms, FFT1 %.0f ms, FFT2 %.0f ms, FFT3 %.0f ms, sound from the engine %d frames at a time", blk[0], blk[1], blk[2], blk[3], ablock);
    r.push_back({"Blocks (information)", b, true});
    snprintf(b, sizeof(b), "%.0f%% highest", cpu_max);
    r.push_back({"Engine processor", b, true});

    bool all = true;
    std::string text = std::string("Linrad 2026 ") + LINRAD2026_VERSION + " stress test, " + std::to_string((int)minutes) + " min, output " + output +
                       (low_delay ? ", Low delay" : "") + "\n";
    for (auto &x : r) {
        text += std::string(x.pass ? "  PASS  " : "  FAIL  ") + x.name + ": " + x.value + "\n";
        all = all && x.pass;
    }
    text += all ? "Result: PASS\n" : "Result: FAIL\n";
    text += "Each second: " + csv + "\n";
    printf("\n%s", text.c_str());
    FILE *o = fopen((csv + ".result.txt").c_str(), "w");
    if (o) fputs(text.c_str(), o), fclose(o);
    platform::close_shared();
    return all ? 0 : 1;
}
