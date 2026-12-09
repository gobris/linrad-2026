// The memory that the Linrad engine shares with the user interface.
// Part of Linrad 2026, MIT license. Used by C and C++.
//
// The interface fills in the first part, starts the engine and then changes
// the second part at any time. The engine fills in the third part. Neither
// side ever waits for the other.
#ifndef ENGINE_SHARED_H
#define ENGINE_SHARED_H
#include <stdint.h>

#define LE_MAGIC 0x4c523236
#define LE_VERSION 3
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
int32_t low_delay;         // small output margin, less delay and more risk of gaps           // send to MAP65 and others as set up before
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
volatile uint32_t spectrum_seq;  // odd while the engine writes
float spectrum_db[LE_MAX_BINS];
}ENGINE_SHARED;

#endif
