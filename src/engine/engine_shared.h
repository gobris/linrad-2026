// The memory that the Linrad engine shares with the user interface.
// Part of Linrad 2026, MIT license. Used by C and C++.
//
// The interface fills in the first part, starts the engine and then changes
// the second part at any time. The engine fills in the third part. Neither
// side ever waits for the other.
#ifndef ENGINE_SHARED_H
#define ENGINE_SHARED_H
#include <stdint.h>
#include <stddef.h>

#define LE_MAGIC 0x4c523236
#define LE_VERSION 10
#define LE_DELAY_PARTS 9
#define LE_AUDIO 65536             // frames of sound, a power of two
#define LE_SCREEN_W 1600
#define LE_SCREEN_H 1000
#define LE_WINDOWS 24
#define LE_MAX_BINS 262144

#define LE_SOURCE_SOUND 1
#define LE_SOURCE_WAV 2
#define LE_SOURCE_DEVICE 3         // what the setup task has stored

#define LE_SOURCE_RAW 4            // recording of the input by Linrad

#define LE_TASK_RECEIVE 0
#define LE_TASK_DEVICE 1           // the original questions about hardware
#define LE_TASK_NETWORK 2          // the same for the network

#define LE_STARTING 0
#define LE_RUNNING 1
#define LE_ERROR 2
#define LE_STOPPED 3

#define LE_NO_SOUND (-2)
#define LE_SAVED_OUTPUT (-3)       // what the setup task has stored

typedef struct {
uint32_t magic;
uint32_t version;
// ---- read by the engine when it starts ----
int32_t task;
int32_t task_key;          // A=input, B=output, D=radio on a soundcard, E=converter
int32_t source;
int32_t in_device;         // number of the soundcard
int32_t in_rate;           // samples per second
int32_t in_iq;             // 0=one channel of sound, 1=I/Q in stereo
int32_t out_device;        // number of the soundcard or LE_NO_SOUND
int32_t rx_mode;           // MODE_SSB, MODE_AM or MODE_FM
int32_t wav_iq;
int32_t wav_swap;
int32_t wav_repeat;
int32_t use_blanker;       // the second FFT and the noise blanker
int32_t in_swap;           // swap I and Q of a soundcard
int32_t afc;               // follow a drifting carrier, for weak CW
int32_t net_out;
int32_t low_delay;
int32_t fast;              // short transforms, for a short delay of the sound
double center_hz;          // frequency in the middle of I/Q data
char wav_path[1024];
// ---- changed by the interface at any time ----
volatile uint32_t gui_alive;     // counts up as long as the interface runs
volatile uint32_t quit;
volatile uint32_t tune_seq;      // counts up for each new frequency
double tune_hz;                  // the middle of the filter, from bin 0
volatile uint32_t filter_seq;
float filter_half;               // half the width of the flat part, Hz
float filter_curve;
float bfo_hz;                    // zero beat relative to the middle
volatile int32_t agc;            // 0=off, 1=on
volatile int32_t digital;        // constant gain, no noise filter
volatile float volume;           // factor for the sound
volatile int32_t noise_filter;   // 0 to 3
volatile int32_t blanker;        // 0=off, 1=automatic
volatile float blanker_level;    // times the noise power
volatile int32_t agc_attack;     // 0 to 9 as in the original
volatile int32_t agc_release;
volatile int32_t agc_hang;
volatile uint32_t center_seq;    // counts up for a new center_hz
volatile int32_t rf_gain;        // dB, the engine corrects it if needed
volatile uint32_t gain_seq;
volatile int32_t pause;
volatile uint32_t audio_rec_seq; // start or stop recording of the sound
volatile uint32_t iq_rec_seq;    // start or stop recording of the input
char audio_rec_name[64];
char iq_rec_name[64];
// ---- filled in by the engine ----
volatile uint32_t engine_alive;
volatile int32_t state;
volatile int32_t error_code;
char error_text[1024];
volatile int32_t bins;
double bin_hz;
double band_low_hz;              // frequency of bin 0
volatile float meter_db;
volatile float sound_peak;       // largest sample, 1=full scale
volatile float cpu_percent;
volatile float blanker_percent;
volatile double tuned_hz;        // the middle of the filter, from bin 0
volatile int32_t agc_now;         // as it is, also after a change in an original window
volatile int32_t blanker_now;
volatile float input_db;         // largest sample, 0=full scale
volatile int32_t rate;           // samples per second as used
volatile int32_t iq;             // 1 if the input is I/Q
volatile int32_t rf_channels;    // 2 with two antennas
volatile int32_t bits;
volatile int32_t tunable;        // the engine can tune the hardware
volatile int32_t gain_step;      // 0 if there is no gain control
volatile int32_t gain_now;
char device_name[200];
volatile int32_t audio_rec;
volatile int32_t iq_rec;
volatile int32_t input_missing;
// Questions of the original program while a device is set up. Each line is
// "row tab column tab text".
volatile uint32_t question_seq;
char question[8192];
volatile uint32_t key_written;   // by the interface
volatile uint32_t key_read;      // by the engine
uint32_t key[256];
// The windows of the original program. The engine draws them on a screen
// that is not shown, and copies those that are wanted here.
volatile uint32_t windows_wanted;  // bit n for the window type n, by the interface
volatile uint32_t windows_seq;     // counts up when the list has changed
volatile int32_t windows;
int32_t window[LE_WINDOWS][5];     // type, x1, y1, x2, y2 on that screen
volatile uint32_t screen_seq;      // counts up after a copy
uint32_t screen[LE_SCREEN_W*LE_SCREEN_H];   // RGBA
// Mouse on such a window, by the interface. button: 0 none, 1 left, 2 right
volatile uint32_t mouse_seq;
volatile int32_t mouse_x;
volatile int32_t mouse_y;
volatile int32_t mouse_button;
// Help for what is below the mouse: the number of the text in help.lir,
// -1 for none, and the mouse_seq it was found for. By the engine.
volatile int32_t help_no;
volatile uint32_t help_seq;
// The sound. The interface plays it, so it decides the delay.
//
// A ring of LE_AUDIO stereo frames with one writer (the engine) and one
// reader (the player of the interface), in two processes. The protocol:
// - Only the engine writes audio[] and audio_written; only the player
//   writes audio_read.
// - audio_written and audio_read count frames since the start and wrap
//   at 2^32 (after 24 h at 48 kHz). Frame k is in audio[2*(k & (LE_AUDIO-1))].
//   Differences are taken as int32_t, which is right across the wrap as
//   long as they stay below 2^31.
// - The engine writes the samples, then stores audio_written with
//   __atomic_store_n(..., __ATOMIC_RELEASE). The player loads it with
//   __atomic_load_n(..., __ATOMIC_ACQUIRE) and only then reads samples
//   below it. This is the C11/C++11 release/acquire pairing; the counter
//   is a naturally aligned 32 bit word, always lock-free on the x86-64
//   targets (checked at compile time), and lock-free atomics on memory
//   shared between processes are address-free, so it holds between
//   processes too.
// - audio_read is stored and loaded relaxed: the engine uses it only to
//   estimate the delay, no data depends on it.
// - The engine does not wait for the player. If the player is more than
//   3/4 of the ring behind, it starts again from the newest sound; frames
//   it was reading may then have been overwritten, which is heard as one
//   gap and counted.
// - volatile is kept on the fields so that older code that reads them
//   plainly does not keep them in registers; it is not what orders them.
volatile int32_t audio_rate;
volatile int32_t audio_block;      // frames that come at a time
volatile uint32_t audio_written;   // frames, counts up; release store by the engine
int16_t audio[LE_AUDIO*2];         // stereo
volatile uint32_t audio_read;      // frames taken by the player, relaxed
volatile float player_ms;          // buffer of the driver, by the interface; 0 when not playing
// Delay diagnostics, by the engine. Times in ms.
volatile float d_in_block;         // a block of the input
volatile float d_fft1;             // new data for each first FFT
volatile float d_fft2;             // new data for each second FFT, 0 if not used
volatile float d_fft3;             // new data for each third FFT
// What waits where, as the original program counts it (make_timing_info):
// input, fft1, timf2, fft2, timf3, fft3, baseband, sound buffer, sound card.
volatile float d_part[LE_DELAY_PARTS];
volatile float d_total;            // the sum of them
volatile float d_least;            // what the transforms need at least
volatile float d_margin;           // the extra that is kept against gaps
volatile float d_out_queue;        // sound given to the system, not yet played
volatile int32_t d_test;           // 1 asked by the interface, 2 running, 3 done, 4 not found
volatile float d_measured;         // input to loudspeaker, measured by the test; below 0 not yet
volatile float d_match;            // how well the pattern was found, 0 to 1
volatile float d_engine;           // of it: until the engine gives the sound away
volatile float d_queue_avg;        // of it: the queue after that, average during the test
volatile int32_t d_out_rate;
volatile int32_t d_out_blocks;     // buffers of the original output
volatile int32_t d_out_block;      // frames in each
volatile uint32_t spectrum_seq;  // odd while the engine writes
float spectrum_db[LE_MAX_BINS];
}ENGINE_SHARED;

// The protocol above needs these. A negative array size stops the build.
#if !defined(__GCC_ATOMIC_INT_LOCK_FREE) || __GCC_ATOMIC_INT_LOCK_FREE != 2
#error "The sound ring needs a 32 bit counter that is always lock-free."
#endif
typedef char le_check_int_size[sizeof(uint32_t) == sizeof(int) ? 1 : -1];
typedef char le_check_align_written[offsetof(ENGINE_SHARED,audio_written)%sizeof(uint32_t) == 0 ? 1 : -1];
typedef char le_check_align_read[offsetof(ENGINE_SHARED,audio_read)%sizeof(uint32_t) == 0 ? 1 : -1];
typedef char le_check_ring[(LE_AUDIO&(LE_AUDIO-1)) == 0 && LE_AUDIO < 0x40000000 ? 1 : -1];

#endif
