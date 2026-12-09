// Linrad without its own user interface. Part of Linrad 2026, MIT license.
// Included by modern_rx.c.
//
// Started as "linrad-engine --engine name", where name is a block of shared
// memory made by the user interface. The normal window is made but never
// shown. All signal processing is the same as in the original program.

#include "engine_shared.h"
#if(OSNUM == OSNUM_LINUX)
#include <sys/mman.h>
#include <fcntl.h>
#endif

void save_uiparm(void);
double get_center_frequency(void);

int modern_engine=FALSE;
static ENGINE_SHARED *es=NULL;
static float *engine_copy=NULL;
static int engine_started=0;
#if(OSNUM == OSNUM_WINDOWS)
char modern_engine_folder[]="..\\..\\recordings\\";
#else
char modern_engine_folder[]="../../recordings/";
#endif
static volatile float engine_volume=0;
static volatile float engine_peak=0;

// Called first of all. Returns FALSE if the memory can not be used.
#if(OSNUM == OSNUM_WINDOWS)
// Windows slows down processes without a visible window to save power: a
// coarse timer, and the slow cores of some processors. The engine has no
// window, and the stress test showed it stop for 0.3 to 0.7 s now and then.
// So: never slow down, a timer of 1 ms, and a little higher priority. Only
// how Windows runs the program changes, not what it computes.
static void engine_no_throttling(void)
{
typedef struct {
  ULONG Version;
  ULONG ControlMask;
  ULONG StateMask;
  } LE_POWER_THROTTLING;
typedef BOOL (WINAPI *SETPROCINFO)(HANDLE, int, LPVOID, DWORD);
LE_POWER_THROTTLING t;
SETPROCINFO f;
HMODULE k;
k=GetModuleHandleA("kernel32.dll");
f=k != NULL ? (SETPROCINFO)(void*)GetProcAddress(k,"SetProcessInformation") : NULL;
if(f != NULL)
  {
  t.Version=1;               // PROCESS_POWER_THROTTLING_CURRENT_VERSION
  t.ControlMask=1|4;         // EXECUTION_SPEED, IGNORE_TIMER_RESOLUTION
  t.StateMask=0;             // off for both
  f(GetCurrentProcess(),4,&t,sizeof(t));   // 4 = ProcessPowerThrottling
  }
timeBeginPeriod(1);
SetPriorityClass(GetCurrentProcess(),ABOVE_NORMAL_PRIORITY_CLASS);
}
#endif

int modern_engine_open(const char *name)
{
#if(OSNUM == OSNUM_WINDOWS)
HANDLE h;
h=OpenFileMappingA(FILE_MAP_ALL_ACCESS,FALSE,name);
if(h == NULL)return FALSE;
es=(ENGINE_SHARED*)MapViewOfFile(h,FILE_MAP_ALL_ACCESS,0,0,
                                                  sizeof(ENGINE_SHARED));
#else
int fd;
void *p;
fd=shm_open(name,O_RDWR,0600);
if(fd < 0)return FALSE;
p=mmap(NULL,sizeof(ENGINE_SHARED),PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
close(fd);
if(p != MAP_FAILED)es=(ENGINE_SHARED*)p;
#endif
if(es == NULL)return FALSE;
if(es->magic != LE_MAGIC || es->version != LE_VERSION)return FALSE;
es->state=LE_STARTING;
modern_engine=TRUE;
#if(OSNUM == OSNUM_WINDOWS)
engine_no_throttling();
#endif
return TRUE;
}

static void engine_failed(const char *text)
{
if(es->state == LE_ERROR)return;
if(lir_errcod != 0)
  {
// The original program knows better what is wrong.
  es->error_code=lir_errcod;
  es->state=LE_ERROR;
  return;
  }
strncpy(es->error_text,text,sizeof(es->error_text)-1);
es->error_text[sizeof(es->error_text)-1]=0;
es->error_code=-1;
es->state=LE_ERROR;
lir_set_event(EVENT_KILL_ALL);
}

// ********************  text of the original screens  *************

// The original program writes questions on its screen. The screen is not
// shown, but the text is kept so the interface can ask the user.
#define ENGINE_TEXT 150
typedef struct {
int x,y;
char text[256];
}ENGINE_LINE;
static ENGINE_LINE etext[ENGINE_TEXT];
static int etexts=0;

void modern_engine_clear(int first, int last)
{
int i, k;
k=0;
for(i=0; i<etexts; i++)
  {
  if(etext[i].y < first || etext[i].y > last)
    {
    if(k != i)etext[k]=etext[i];
    k++;
    }
  }
etexts=k;
}

void modern_engine_text(int x, int y, const char *txt)
{
int i, k, n;
if(all_threads_started)return;
n=(int)strlen(txt);
k=0;
for(i=0; i<etexts; i++)
  {
  if(etext[i].y != y || etext[i].x >= x+n ||
                         etext[i].x+(int)strlen(etext[i].text) <= x)
    {
    if(k != i)etext[k]=etext[i];
    k++;
    }
  }
etexts=k;
if(k >= ENGINE_TEXT || n == 0 || n > 255)return;
etext[k].x=x;
etext[k].y=y;
strcpy(etext[k].text,txt);
etexts++;
}

static void engine_screen_text(char *s, int size, int positions)
{
int i, j, n, last;
char line[300];
n=0;
s[0]=0;
last=-1;
// Sort by row and column.
for(i=1; i<etexts; i++)
  {
  for(j=i; j > 0 && (etext[j].y < etext[j-1].y ||
         (etext[j].y == etext[j-1].y && etext[j].x < etext[j-1].x)); j--)
    {
    ENGINE_LINE t;
    t=etext[j];
    etext[j]=etext[j-1];
    etext[j-1]=t;
    }
  }
for(i=0; i<etexts; i++)
  {
  if(positions)
    {
    sprintf(line,"%d\t%d\t%s\n",etext[i].y,etext[i].x,etext[i].text);
    }
  else
    {
    sprintf(line,"%s%s",last == -1 ? "" : last == etext[i].y ? " " : "\n",
                                                             etext[i].text);
    }
  last=etext[i].y;
  if(n+(int)strlen(line) >= size)break;
  strcpy(&s[n],line);
  n+=(int)strlen(line);
  }
}

static int setup_step=0;

static int screen_has(const char *txt)
{
int i;
for(i=0; i<etexts; i++)if(strstr(etext[i].text,txt) != NULL)return TRUE;
return FALSE;
}

// The original program waits for a key.
void modern_engine_await(void)
{
char *s;
if(es->task == LE_TASK_RECEIVE)
  {
// That must not happen. Tell what the question was and stop.
  s=malloc(1024);
  if(s != NULL)engine_screen_text(s,1000,FALSE);
  engine_failed(s == NULL || s[0] == 0 ?
                              "The receiver could not be started." : s);
  while(!kill_all_flag)lir_sleep(10000);
  return;
  }
// The first page of the device setup is not needed. Go to the list of
// receivers and leave when one is chosen.
if(es->task == LE_TASK_DEVICE && screen_has("CURRENT A/D and D/A SETUP FOR RX")
             && (setup_step == 0 || es->key_read == es->key_written))
  {
  setup_step++;
  lir_inkey='X';
  if(ui.rx_dadev_no == UNDEFINED_DEVICE_CODE)lir_inkey='Z';
  if(setup_step == 1)lir_inkey=es->task_key;
  return;
  }
if(screen_has("Invalid input settings"))
  {
  engine_failed("The receiver could not be set up. Is it connected, and not used by another program?");
  while(!kill_all_flag)lir_sleep(10000);
  return;
  }
// This is only about a menu that is not used here.
if(etexts <= 3 && screen_has("Do not forget to save with W"))
  {
  lir_inkey=' ';
  return;
  }
if(es->key_read == es->key_written)
  {
  engine_screen_text(es->question,sizeof(es->question)-1,TRUE);
  es->question_seq++;
  }
while(es->key_read == es->key_written)
  {
  lir_sleep(10000);
  if(kill_all_flag)return;
  }
lir_inkey=(int)es->key[es->key_read&255];
es->key_read++;
}

static void engine_stopped(void)
{
if(lir_errcod != 0 && es->state != LE_ERROR)
  {
  es->error_code=lir_errcod;
  es->state=LE_ERROR;
  }
if(es->state != LE_ERROR)es->state=LE_STOPPED;
}

static void engine_type(const char *s)
{
int i;
for(i=0; s[i] != 0; i++)store_in_kbdbuf(s[i]);
store_in_kbdbuf(10);
}

// Receivers that the original program can tune.
static int hardware_tunes(void)
{
return diskread_flag < 2 && (ui.use_extio != 0 ||
   (ui.rx_addev_no > SPECIFIC_DEVICE_CODES &&
                           ui.rx_addev_no != NETWORK_DEVICE_CODE) ||
   (ui.rx_addev_no != NETWORK_DEVICE_CODE &&
    ui.rx_soundcard_radio != RX_SOUNDCARD_RADIO_UNDEFINED &&
    ui.rx_soundcard_radio != RX_SOUNDCARD_RADIO_UNDEFINED_REVERSED));
}

// The frequency of the receiver for a frequency on the band. They differ
// when there is a converter. The reverse of get_center_frequency().
static double receiver_mhz(double band_hz)
{
double f;
f=0.000001*band_hz;
if( (ui.converter_mode & CONVERTER_USE) == 0)return f;
compute_converter_parameters();
if( (ui.converter_mode & CONVERTER_LO_BELOW) == 0)f=converter_offset_mhz-f;
else if( (ui.converter_mode & CONVERTER_UP) == 0)f-=converter_offset_mhz;
else f+=converter_offset_mhz;
if(f < 0.001)f=0.001;
return f;
}

// Called by the thread that does this in the original program.
static void engine_hardware(int what)
{
if(what == VIEW_CENTER)
  {
  fg.passband_center=receiver_mhz(es->center_hz);
  set_hardware_rx_frequency();
  }
else
  {
  fg.gain=es->rf_gain;
  set_hardware_rx_gain();
  }
}

// Called when the frequency window is set up.
void modern_engine_frequency(void)
{
// A recording without its own frequency gets the one the user gave.
if(diskread_flag >= 2 && (freq_from_file || es->center_hz <= 0))return;
if(hardware_tunes())
  {
  if(es->center_hz > 0)fg.passband_center=receiver_mhz(es->center_hz);
  if(es->gain_seq != 0)fg.gain=es->rf_gain;
  return;
  }
fg.passband_direction=es->in_swap ? -1 : 1;
if((ui.rx_input_mode&IQ_DATA) != 0)
  {
  fg.passband_center=receiver_mhz(es->center_hz);
  }
else
  {
  fg.passband_center=0.000001*ui.rx_ad_speed/4;
  fg.passband_direction=1;
  }
}

static void engine_agc(void)
{
static int a=-1, r=-1, h=-1;
double t;
t=baseband_sampling_speed;
if(t <= 0 || (a == es->agc_attack && r == es->agc_release &&
                                                  h == es->agc_hang))return;
a=es->agc_attack;
r=es->agc_release;
h=es->agc_hang;
if(a < 0 || a > 9 || r < 0 || r > 9 || h < 0 || h > 9)return;
bg.agc_attack=a;
bg.agc_release=r;
bg.agc_hang=h;
// The same expressions as in baseb_graph.c
agc_attack_factor1=(float)pow(0.5,1000./(t*(1<<a)));
agc_release_factor=(float)pow(0.5,500./(t*(1<<r)));
agc_attack_factor2=1-agc_attack_factor1;
h=(int)(0.01*t*pow(1.7,(float)h));
if(h > baseband_size/2)h=baseband_size/2;
bg_agc_hang_pts=h;
h=es->agc_hang;
}

static void engine_spectrum(void)
{
int i, n;
float t1;
n=fft1_size;
if(n > LE_MAX_BINS)n=LE_MAX_BINS;
if(engine_copy == NULL || fft1_slowsum == NULL)return;
lir_mutex_lock(MUTEX_FFT1SLOWSUM);
memcpy(engine_copy,fft1_slowsum,(size_t)n*sizeof(float));
lir_mutex_unlock(MUTEX_FFT1SLOWSUM);
t1=1.0F/(4*(float)wg.spek_avgnum);
es->spectrum_seq++;
#if defined(__GNUC__)
__sync_synchronize();
#endif
for(i=0; i<n; i++)
  {
  es->spectrum_db[i]=10*(float)log10(engine_copy[i]*t1+1e-10F);
  }
es->bins=n;
es->bin_hz=fft1_hz_per_point;
es->band_low_hz=0;
if((ui.rx_input_mode&IQ_DATA) != 0 || hardware_tunes())es->band_low_hz=
   (((es->source == LE_SOURCE_RAW && es->center_hz > 0) ||
     (es->source == LE_SOURCE_WAV && !freq_from_file)) ? es->center_hz :
          get_center_frequency()*1000000)-0.5*(double)n*fft1_hz_per_point;
#if defined(__GNUC__)
__sync_synchronize();
#endif
es->spectrum_seq++;
}

static void engine_controls(void)
{
static uint32_t tune=0, filter=0, audio=0, iq=0, center=0, gain=0;
static int old_digital=-1, old_agc=-1, old_blanker=-1;
static float old_level=-1;
int i, k;
if(old_digital == -1)
  {
  tune=es->tune_seq-1;
  filter=es->filter_seq-1;
  audio=es->audio_rec_seq;
  iq=es->iq_rec_seq;
  center=es->center_seq;
  gain=es->gain_seq;
  }
if(old_digital != es->digital)
  {
  old_digital=es->digital;
  modern_digital=(old_digital != 0);
  level_sum=0;
  level_count=0;
  level_factor=0;
  digital_level_set=!modern_digital;
  }
i=es->noise_filter;
if(i < 0 || i > 3 || modern_digital)i=0;
if(i != modern_filter)
  {
  filter_changed=TRUE;
  modern_filter=i;
  }
engine_volume=es->volume;
// The memory for the AGC is there from the start, see below.
// Only when changed here, so the original windows can change them too.
// FM has no AGC, and no memory for it.
k=(rx_mode != MODE_FM && es->digital == 0 && es->agc != 0) ? 1 : 0;
if(k != old_agc)bg.agc_flag=k;
old_agc=k;
if(genparm[SECOND_FFT_ENABLE] != 0)
  {
  k=es->blanker ? 1 : 0;
  if(k != old_blanker)hg.stupid_bln_mode=k;
  old_blanker=k;
// Do not disturb unlock_blanker().
  if(blanker_factor <= 0 && es->blanker_level >= 2 && es->blanker_level <= 1000 &&
                                       es->blanker_level != old_level)
                                     hg.stupid_bln_factor=es->blanker_level;
  old_level=es->blanker_level;
  }
engine_agc();
if(filter != es->filter_seq)
  {
  filter=es->filter_seq;
  bg.filter_flat=es->filter_half;
  bg.filter_curv=es->filter_curve;
  bg.bfo_freq=es->bfo_hz;
  if(mix1_selfreq[0] > 0)bg_update_filter++;
  }
if(center != es->center_seq && view_request == 0 && mouse_task == -1)
  {
  center=es->center_seq;
  if(hardware_tunes())request_view(VIEW_CENTER,0,0);
  return;
  }
if(gain != es->gain_seq && view_request == 0 && mouse_task == -1)
  {
  gain=es->gain_seq;
  if(hardware_tunes())request_view(VIEW_GAIN,0,0);
  return;
  }
if(tune != es->tune_seq && view_request == 0 && mouse_task == -1)
  {
  tune=es->tune_seq;
  start_frequency=(float)es->tune_hz;
  request_view(VIEW_TUNE,0,0);
  }
if(audio != es->audio_rec_seq)
  {
  audio=es->audio_rec_seq;
  store_in_kbdbuf('W');
  if(wav_write_flag == 0)
    {
    lir_sleep(300000);
    engine_type(es->audio_rec_name);
    }
  }
if(iq != es->iq_rec_seq)
  {
  iq=es->iq_rec_seq;
  store_in_kbdbuf('S');
  if(diskwrite_flag == 0)
    {
    lir_sleep(300000);
    engine_type(es->iq_rec_name);
    }
  }
if(diskread_flag >= 2)diskread_pause_flag=es->pause ? 1 : 0;
}

// ******************************  the sound  ******************************
// Called by the output thread with what would have gone to the soundcard.
void modern_audio_out(const char *p, int bytes)
{
int i, n, ch, w;
short int *s;
uint32_t k;
ch=rx_daout_channels;
w=rx_daout_bytes;
if(ch < 1 || ch > 2 || w < 1 || w > 2)return;
n=bytes/(ch*w);
k=__atomic_load_n(&es->audio_written,__ATOMIC_RELAXED);   // only written here
if(genparm[DA_OUTPUT_SPEED] > 0)
  {
  double q;
  q=0;
  if(es->player_ms > 0)
    {
    q=(int32_t)(k-__atomic_load_n(&es->audio_read,__ATOMIC_RELAXED))/(double)genparm[DA_OUTPUT_SPEED]+es->player_ms/1000;
    if(q < 0)q=0;
    }
  modern_output_block(p,bytes,q);
  }
for(i=0; i<n; i++)
  {
  int16_t l, r;
  if(w == 2)
    {
    s=(short int*)p;
    l=s[i*ch];
    r=s[i*ch+ch-1];
    }
  else
    {
    l=(int16_t)(((unsigned char)p[i*ch]-128)<<8);
    r=(int16_t)(((unsigned char)p[i*ch+ch-1]-128)<<8);
    }
  es->audio[2*((k+i)&(LE_AUDIO-1))]=l;
  es->audio[2*((k+i)&(LE_AUDIO-1))+1]=r;
  }
es->audio_rate=genparm[DA_OUTPUT_SPEED];
es->audio_block=n;
// The samples are written; now they may be read. See engine_shared.h.
__atomic_store_n(&es->audio_written,k+n,__ATOMIC_RELEASE);
}

// ------------------------------------------------------------ delay diagnostics
// The delay from the input to the loudspeaker is measured with a test: a
// tone that goes on and off in a known pattern is added to the input, at the
// frequency that is listened to, for 4 s (8 s with long transforms). The sound is collected by the time
// it will be played, and the pattern is looked for in each frequency of it.
// AGC, filters and noise change the loudness, but not when the tone is on.
// Nothing is added to the input except during the test.
#define DT_CHIPS 80
#define DT_CODE_MAX (10*DT_CHIPS) // 100 ms on or off with long transforms, 50 ms else
#define DT_MAXLAG 700      // up to 7 s
#define DT_BINS (DT_CODE_MAX+DT_MAXLAG+20)
#define DT_SLOT 512
#define DT_FREQS (DT_SLOT/2)
static volatile int dt_state=0;     // 0 idle, 1 sending, 2 waiting, 3 analysing
static double dt_start=0;
static double dt_phase=0;
static int dt_chip=5;
#define DT_CODE_BINS (dt_chip*DT_CHIPS)
#define DT_END (DT_CODE_BINS+DT_MAXLAG+20)
static char dt_code[DT_CHIPS];
#define DT_SAMPLES (17*96000)
static float *dt_buf=NULL;          // the sound during the test, by its number
static int dt_k=0, dt_rate=0;
static double dt_qsum=0, dt_offsum=0;
static int dt_qn=0;

static int dt_on(double t)
{
int b;
b=(int)floor((t-dt_start)*100);
if(b < 0 || b >= DT_CODE_BINS)return 0;
return dt_code[b/dt_chip];
}

// From the thread that reads the input, before anything else is done with the block.
void modern_input_block(void)
{
int i, n, ch, rate, iq;
double t, f, ts, w, a;
if(es == NULL)return;
n=snd[RXAD].block_frames;
ch=ui.rx_ad_channels;
rate=ui.rx_ad_speed;
if(n <= 0 || ch <= 0 || rate <= 0)return;
es->d_in_block=(float)(1000.0*n/rate);
if(dt_state != 1)return;
t=current_time();
if(t-dt_start > DT_CODE_BINS*0.01+0.2)
  {
  dt_state=2;
  return;
  }
// The frequency that is listened to. A real tone in the first channel
// is at plus and minus that frequency, so the side of I/Q does not matter.
iq=(ui.rx_input_mode&IQ_DATA) != 0;
f=mix1_selfreq[0];
if(f < 0)return;
if(iq)f=fabs(f-0.5*rate);
w=2*PI_L*f/rate;
a=(ui.rx_input_mode&DWORD_INPUT) == 0 ? 6000 : 6000*65536.0;
for(i=0; i<n; i++)
  {
  ts=t-(double)(n-i)/rate;
  dt_phase+=w;
  if(dt_phase > 2*PI_L)dt_phase-=2*PI_L;
  if(!dt_on(ts))continue;
  if( (ui.rx_input_mode&DWORD_INPUT) == 0)
    {
    short int *s;
    int v;
    s=(short int*)(void*)&timf1_char[timf1p_pa];
    v=s[i*ch]+(int)(a*cos(dt_phase));
    if(v > 32767)v=32767;
    if(v < -32767)v=-32767;
    s[i*ch]=(short int)v;
    }
  else
    {
    int *s;
    double v;
    s=(int*)(void*)&timf1_char[timf1p_pa];
    v=s[i*ch]+a*cos(dt_phase);
    if(v > 2147483000.)v=2147483000.;
    if(v < -2147483000.)v=-2147483000.;
    s[i*ch]=(int)v;
    }
  }
}

// The sound as it is given to the system. queue: seconds until the
// first sample of it is played.
void modern_output_block(const char *p, int bytes, double queue)
{
int i, n, ch, w, rate;
double t, v;
if(es == NULL)return;
ch=rx_daout_channels;
w=rx_daout_bytes;
rate=genparm[DA_OUTPUT_SPEED];
if(ch < 1 || ch > 2 || w < 1 || w > 2 || rate <= 0)return;
es->d_out_queue=(float)(1000*queue);
es->d_out_rate=rate;
if( (dt_state != 1 && dt_state != 2) || dt_buf == NULL)return;
n=bytes/(ch*w);
if(dt_k == 0)dt_rate=rate;
if(rate != dt_rate)return;
// The sound is played without breaks at its rate, so sample k is heard at
// offset+k/rate. The offset is the average of what each block tells.
t=current_time()-dt_start;
dt_offsum+=t+queue-(double)dt_k/rate;
dt_qsum+=queue;
dt_qn++;
for(i=0; i<n && dt_k<DT_SAMPLES; i++)
  {
  if(w == 2)
    {
    v=((short int*)(void*)p)[i*ch];
    }
  else
    {
    v=((int)(unsigned char)p[i*ch]-128)*256;
    }
  dt_buf[dt_k++]=(float)v;
  }
}

// In place, n a power of two.
static void dt_fft(float *re, float *im, int n)
{
int i, j, k, m;
float tr, ti, wr, wi, ur, ui2, t;
for(i=1, j=0; i<n; i++)
  {
  for(k=n>>1; j&k; k>>=1)j^=k;
  j|=k;
  if(i < j)
    {
    t=re[i]; re[i]=re[j]; re[j]=t;
    t=im[i]; im[i]=im[j]; im[j]=t;
    }
  }
for(m=2; m<=n; m<<=1)
  {
  wr=(float)cos(-2*PI_L/m);
  wi=(float)sin(-2*PI_L/m);
  for(i=0; i<n; i+=m)
    {
    ur=1;
    ui2=0;
    for(k=0; k<m/2; k++)
      {
      tr=ur*re[i+k+m/2]-ui2*im[i+k+m/2];
      ti=ur*im[i+k+m/2]+ui2*re[i+k+m/2];
      re[i+k+m/2]=re[i+k]-tr;
      im[i+k+m/2]=im[i+k]-ti;
      re[i+k]+=tr;
      im[i+k]+=ti;
      t=ur*wr-ui2*wi;
      ui2=ur*wi+ui2*wr;
      ur=t;
      }
    }
  }
}

// Finds the pattern in the collected sound.
static void dt_analyse(void)
{
static float re[DT_SLOT], im[DT_SLOT];
float *pw;
char *ok;
double c[DT_CODE_MAX], cm, cs, best, sx, sxx, sxy, r, off;
int b, k, i, m, lag, best_lag, k0;
if(dt_qn == 0 || dt_rate <= 0)
  {
  es->d_match=0;
  es->d_test=4;
  return;
  }
off=dt_offsum/dt_qn;
pw=malloc((size_t)DT_BINS*DT_FREQS*sizeof(float));
ok=malloc(DT_BINS);
if(pw == NULL || ok == NULL)
  {
  free(pw);
  free(ok);
  return;
  }
// The share of each frequency in each 10 ms of sound.
for(b=0; b<DT_END; b++)
  {
  double tot;
  k0=(int)ceil((b*0.01-off)*dt_rate);
  m=dt_rate/100;
  if(m > DT_SLOT)m=DT_SLOT;
  ok[b]=k0 >= 0 && k0+m <= dt_k;
  if(!ok[b])continue;
  for(i=0; i<DT_SLOT; i++)
    {
    re[i]=i < m ? dt_buf[k0+i]*(float)(0.5-0.5*cos(2*PI_L*(i+0.5)/m)) : 0;
    im[i]=0;
    }
  dt_fft(re,im,DT_SLOT);
  tot=1e-3;
  for(k=0; k<DT_FREQS; k++)tot+=re[k]*re[k]+im[k]*im[k];
  for(k=0; k<DT_FREQS; k++)pw[b*DT_FREQS+k]=(float)((re[k]*re[k]+im[k]*im[k])/tot);
  }
cm=0;
for(b=0; b<DT_CODE_BINS; b++)
  {
  c[b]=dt_code[b/dt_chip];
  cm+=c[b];
  }
cm/=DT_CODE_BINS;
cs=0;
for(b=0; b<DT_CODE_BINS; b++)
  {
  c[b]-=cm;
  cs+=c[b]*c[b];
  }
best=0;
best_lag=-1;
for(lag=0; lag<DT_MAXLAG; lag++)
  {
  for(k=1; k<DT_FREQS; k++)
    {
    sx=sxx=sxy=0;
    m=0;
    for(b=0; b<DT_CODE_BINS; b++)
      {
      float v;
      if(!ok[b+lag])continue;
      v=pw[(b+lag)*DT_FREQS+k];
      sx+=v;
      sxx+=v*v;
      sxy+=v*c[b];
      m++;
      }
    if(m < DT_CODE_BINS*3/4)continue;
    sxx-=sx*sx/m;
    if(sxx <= 0)continue;
    r=sxy/sqrt(sxx*cs);
    if(r > best)
      {
      best=r;
      best_lag=lag;
      }
    }
  }
free(pw);
free(ok);
es->d_match=(float)best;
es->d_queue_avg=dt_qn > 0 ? (float)(1000*dt_qsum/dt_qn) : 0;
if(best_lag >= 0 && best > 0.45)
  {
  es->d_measured=(float)(10*best_lag);
  es->d_engine=es->d_measured-es->d_queue_avg;
  es->d_test=3;
  }
else
  {
  es->d_test=4;
  }
}

static void engine_delay(void)
{
static double last=0;
static uint32_t seed=12345;
double now;
int i;
now=current_time();
es->d_out_blocks=snd[RXDA].no_of_blocks;
es->d_out_block=snd[RXDA].block_frames;
// A test is asked for.
if(es->d_test == 1 && dt_state == 0)
  {
  if(dt_buf == NULL)dt_buf=malloc((size_t)DT_SAMPLES*sizeof(float));
  if(dt_buf == NULL || mix1_selfreq[0] < 0)
    {
    es->d_test=4;
    }
  else
    {
// On and off at random, but with as many of each.
    for(i=0; i<DT_CHIPS; i++)
      {
      seed=seed*1103515245+12345;
      dt_code[i]=(char)((seed>>16)&1);
      }
    dt_k=0;
    dt_qsum=0;
    dt_offsum=0;
    dt_qn=0;
    dt_phase=0;
    dt_chip=es->fast ? 5 : 10;
    dt_start=now+0.1;
    es->d_test=2;
    dt_state=1;
    }
  }
if(dt_state == 2 && now-dt_start > (DT_END+30)*0.01)
  {
  dt_state=3;
  dt_analyse();
  dt_state=0;
  }
if(now-last < 1)return;
last=now;
// What waits where, as the original program counts it on its own screen.
make_timing_info();
es->d_part[0]=1000*ad_wttim;
es->d_part[1]=1000*fft1_wttim;
es->d_part[2]=1000*timf2_wttim;
es->d_part[3]=1000*fft2_wttim;
es->d_part[4]=1000*timf3_wttim;
es->d_part[5]=1000*fft3_wttim;
es->d_part[6]=1000*baseb_wttim;
es->d_part[7]=1000*db_wttim;
es->d_part[8]=1000*da_wttim;
es->d_total=1000*total_wttim;
es->d_least=1000*min_wttim;
es->d_margin=1000*da_wait_time;
es->d_fft1=1000*fft1_blocktime;
es->d_fft2=genparm[SECOND_FFT_ENABLE] != 0 ? 1000*fft2_blocktime : 0;
es->d_fft3=timf3_sampling_speed > 0 ? (float)(1000*fft3_new_points/timf3_sampling_speed) : 0;
}

static int find_help_no(void);

// The windows of the original program.
static void engine_windows(void)
{
static double t=0;
static int32_t old[LE_WINDOWS][5];
static int olds=-1;
static uint32_t mouse=0;
int i, n, k, x1, x2, y1, y2;
n=0;
for(i=0; i<no_of_scro && n<LE_WINDOWS; i++)
  {
  k=scro[i].no;
  if(k <= 0 || k > 31)continue;
  es->window[n][0]=k;
  es->window[n][1]=scro[i].x1;
  es->window[n][2]=scro[i].y1;
  es->window[n][3]=scro[i].x2;
  es->window[n][4]=scro[i].y2;
  n++;
  }
if(n != olds || memcmp(old,(void*)es->window,(size_t)n*sizeof(old[0])) != 0)
  {
  memcpy(old,(void*)es->window,(size_t)n*sizeof(old[0]));
  olds=n;
  es->windows=n;
  es->windows_seq++;
  }
// The mouse, as the platform code would set it.
if(mouse != es->mouse_seq)
  {
  mouse=es->mouse_seq;
  new_mouse_x=es->mouse_x;
  new_mouse_y=es->mouse_y;
  if(new_mouse_x < 0)new_mouse_x=0;
  if(new_mouse_y < 0)new_mouse_y=0;
  if(new_mouse_x >= screen_width)new_mouse_x=screen_width-1;
  if(new_mouse_y >= screen_height)new_mouse_y=screen_height-1;
  new_lbutton_state=es->mouse_button == 1;
  new_rbutton_state=es->mouse_button == 2;
#if(OSNUM == OSNUM_WINDOWS)
// As the message loop of the Windows version does.
  if( thread_status_flag[THREAD_SCREEN] == THRFLAG_SEM_WAIT ||
      thread_status_flag[THREAD_SCREEN] == THRFLAG_ACTIVE ||
      thread_status_flag[THREAD_SCREEN] == THRFLAG_IDLE)
    {
    lir_move_mouse_cursor();
    check_mouse_actions();
    }
#else
  lir_set_event(EVENT_MOUSE);
#endif
// The help text for what is below the mouse, as the original shows it
// with F1; the interface shows it when the mouse rests. Only while no
// button is held, as the help routines read the position of the mouse.
  if(es->mouse_button == 0)
    {
    mouse_x=new_mouse_x;
    mouse_y=new_mouse_y;
    es->help_no=find_help_no();
    es->help_seq=es->mouse_seq;
    }
  }
// Numbers typed into an original window. The interface sends only what
// is needed for that, so no key can leave the receive mode.
while(es->task == LE_TASK_RECEIVE && es->key_read != es->key_written)
  {
  store_in_kbdbuf((int)es->key[es->key_read&255]);
  es->key_read++;
  }
if(es->windows_wanted == 0 || current_time()-t < 0.08)return;
t=current_time();
for(i=0; i<n; i++)
  {
  k=es->window[i][0];
  if( (es->windows_wanted&(1U<<k)) == 0)continue;
  x1=es->window[i][1];
  y1=es->window[i][2];
  x2=es->window[i][3];
  y2=es->window[i][4];
  if(x1 < 0)x1=0;
  if(y1 < 0)y1=0;
  if(x2 >= screen_width)x2=screen_width-1;
  if(y2 >= screen_height)y2=screen_height-1;
  if(x2 >= LE_SCREEN_W)x2=LE_SCREEN_W-1;
  if(y2 >= LE_SCREEN_H)y2=LE_SCREEN_H-1;
  if(x2 < x1 || y2 < y1)continue;
  modern_read_screen(x1,y1,x2,y2,(unsigned int*)es->screen,LE_SCREEN_W);
  }
es->screen_seq++;
}

static void engine_work(void)
{
uint32_t gui;
int quiet, shown, blocks, missing, i, k;
double level_time;
double spectrum_time;
gui=es->gui_alive;
quiet=0;
shown=-1;
blocks=-1;
missing=0;
spectrum_time=0;
level_time=0;
while(!kill_all_flag)
  {
  lir_sleep(15000);
  es->engine_alive++;
// Stop when the interface has asked for it or has disappeared.
  quiet++;
  if(gui != es->gui_alive)
    {
    gui=es->gui_alive;
    quiet=0;
    }
  if(es->quit != 0 || quiet > 1300)
    {
    lir_set_event(EVENT_KILL_ALL);
    return;
    }
  if(es->task != LE_TASK_RECEIVE || !all_threads_started || thread_status_flag[THREAD_USER_COMMAND] !=
                                            THRFLAG_ACTIVE)continue;
  if(engine_copy == NULL)engine_copy=malloc(LE_MAX_BINS*sizeof(float));
  es->state=LE_RUNNING;
  ampinfo_flag=1;
  engine_controls();
  engine_windows();
  engine_delay();
  es->agc_now=bg.agc_flag != 0;
  es->blanker_now=genparm[SECOND_FFT_ENABLE] != 0 && hg.stupid_bln_mode != 0;
  if(latest_wg_spectrum != shown && current_time()-spectrum_time > 0.03)
    {
    shown=latest_wg_spectrum;
    spectrum_time=current_time();
    engine_spectrum();
    }
  es->meter_db=s_meter_fast_attack_slow_decay;
  es->cpu_percent=workload;
  es->blanker_percent=stupid_blanker_rate;
  es->tuned_hz=mix1_selfreq[0];
  es->audio_rec=(wav_write_flag > 0);
  es->iq_rec=(diskwrite_flag != 0);
  es->rate=ui.rx_ad_speed;
  es->iq=(ui.rx_input_mode&IQ_DATA) != 0;
  es->rf_channels=ui.rx_rf_channels;
  es->bits=(ui.rx_input_mode&DWORD_INPUT) != 0 ? 24 : 16;
  es->tunable=hardware_tunes();
  es->gain_now=fg.gain;
  es->gain_step=hardware_tunes() ? fg.gain_increment : 0;
  if(current_time()-level_time > 0.3)
    {
    level_time=current_time();
    k=1;
    for(i=0; i<ui.rx_ad_channels && i<4; i++)
      {
      if(rx_ad_maxamp[i] > k)k=rx_ad_maxamp[i];
      rx_ad_maxamp[i]=1;
      }
    es->input_db=20*(float)log10(k/32768.0);
    }
  es->sound_peak=engine_peak;
  engine_peak*=0.9F;
  if(blocks != rxin_block_counter || es->pause)missing=0;
  missing++;
  blocks=rxin_block_counter;
  es->input_missing=(missing > 100);
  }
engine_stopped();
}

#if(OSNUM == OSNUM_WINDOWS)
static DWORD WINAPI engine_loop(PVOID arg)
#else
static void *engine_loop(void *arg)
#endif
{
(void)arg;
engine_work();
// Closing sets more error codes, the first one is already reported.
lir_sleep(100000);
engine_stopped();
return 0;
}

// Volume control. Called for each sample on the way to the soundcard.
static void engine_sound(double *a1, double *a2, double *b1, double *b2)
{
static double v=0;
double p;
v+=0.002*(engine_volume-v);
*a1*=v;
*a2*=v;
p=fabs(*a1)+fabs(*a2);
if(b1 != NULL)
  {
  *b1*=v;
  *b2*=v;
  }
p/=32767*1.4;
if(p > engine_peak)engine_peak=(float)p;
}

// Sampling speed and number of channels in the header of a WAV file.
static int wav_header(const char *path, int *speed, int *channels)
{
unsigned char h[12], f[16];
unsigned int n;
int ok;
FILE *file;
ok=FALSE;
file=fopen(path,"rb");
if(file == NULL)return FALSE;
if(fread(h,1,12,file) == 12 && memcmp(h,"RIFF",4) == 0 &&
                                              memcmp(&h[8],"WAVE",4) == 0)
  {
  while(fread(h,1,8,file) == 8)
    {
    n=h[4]+256U*h[5]+65536U*h[6]+16777216U*h[7];
    if(memcmp(h,"fmt ",4) == 0)
      {
      if(n >= 16 && fread(f,1,16,file) == 16)
        {
        *channels=f[2]+256*f[3];
        *speed=f[4]+256*f[5]+65536*f[6]+16777216*f[7];
        ok=TRUE;
        }
      break;
      }
    if(fseek(file,(long)(n+(n&1)),SEEK_CUR) != 0)break;
    }
  }
fclose(file);
return ok;
}

// The same for the recordings that Linrad makes of its input.
static int raw_header(const char *path, int *speed, int *iq)
{
int i, k[4], ok;
double d[2];
FILE *file;
file=fopen(path,"rb");
if(file == NULL)return FALSE;
ok=FALSE;
if(fread(&i,sizeof(int),1,file) != 1)goto end;
if(i < 0)
  {
  if(i == -3 || i == -4)     // REMEMBER_PERSEUS, REMEMBER_SDR14
    {
    if(fread(&i,sizeof(int),1,file) != 1 || i < 0 || i > 10000)goto end;
    if(fseek(file,i,SEEK_CUR) != 0)goto end;
    }
  if(fread(d,sizeof(double),2,file) != 2)goto end;
  if(fread(&i,sizeof(int),1,file) != 1)goto end;
  if(fread(&i,sizeof(int),1,file) != 1)goto end;
  }
if(fread(k,sizeof(int),3,file) != 3)goto end;
if(i < 0 || k[0] < 1 || k[0] > 2 || k[1] < 1 || k[1] > 4)goto end;
*speed=k[2];
*iq=(i&IQ_DATA) != 0;
ok=(k[2] > 0);
end:;
fclose(file);
return ok;
}

// Write the parameters that the interface has asked for. They are read again
// by the original code, which also checks them.

void fix_limits(int *k, int *m, int parnum);

// Changes made by an expert, one "number value" on each line.
static void expert_changes(void)
{
FILE *file;
int i, k;
char s[40];
sprintf(s,"expert_%d.txt",rx_mode);
file=fopen(s,"r");
if(file == NULL)return;
while(fscanf(file,"%d %d",&i,&k) == 2)
  {
  if(i >= 0 && i < MAX_GENPARM)genparm[i]=k;
  }
fclose(file);
}

// Tell the interface what can be changed.
static void write_parameter_list(const int *normal)
{
FILE *file;
int i, imax, imin;
char s[40];
sprintf(s,"parameters_%d.txt",rx_mode);
file=fopen(s,"w");
if(file == NULL)return;
for(i=0; i<MAX_GENPARM; i++)
  {
  fix_limits(&imax,&imin,i);
  fprintf(file,"%d|%s|%d|%d|%d|%d\n",i,genparm_text[i],genparm[i],normal[i],
                                                                imin,imax);
  }
fclose(file);
}

static int engine_parameters(int speed, int iq)
{
int normal[MAX_GENPARM];
char s[80];
FILE *file;
int i, n;
float span;
static const char *type[]={"","_ag","_wg","_bg","_hg","_pg","_cg","_eg",
                                         "_fg","_mg","_tg","_rg","_nf",NULL};
for(i=0; type[i] != NULL; i++)
  {
  sprintf(s,"%s%s",rxpar_filenames[rx_mode],type[i]);
  remove(s);
  }
for(i=0; i<MAX_GENPARM; i++)genparm[i]=genparm_default[rx_mode][i];
genparm[SECOND_FFT_ENABLE]=es->use_blanker ? 1 : 0;
genparm[AFC_ENABLE]=es->afc ? 1 : 0;
span=(float)(iq ? speed : speed/2);
// In units of 0.01 Hz. This gives some thousand points over the band.
i=(int)(100*span/6000);
if(i < 800)i=800;
// Short transforms for a short delay of the sound, about 40 or 20 ms,
// unless very narrow signals are to be seen.
if(es->fast && i < (es->low_delay ? 5000 : 2500))i=es->low_delay ? 5000 : 2500;
if(i > 20000)i=20000;
genparm[FIRST_FFT_BANDWIDTH]=i;
// The filter needs 12 kHz for sideband, 24 kHz for FM.
n=0;
while(span > (rx_mode == MODE_FM ? 36000 : 18000))
  {
  span*=0.5F;
  n++;
  }
genparm[MIX1_BANDWIDTH_REDUCTION_N]=n;
genparm[DA_OUTPUT_SPEED]=48000;
genparm[MAX_GENPARM]=speed;
genparm[MAX_GENPARM+1]=GENPARM_VERNR;
// The sound waits for the second transform. One as short as the first.
if(es->fast)genparm[SECOND_FFT_NINC]=0;
get_wideband_sizes();
if(kill_all_flag)return FALSE;
i=(fft1_n-4)&0xfffe;
if(genparm[FIRST_BCKFFT_ATT_N] > i)genparm[FIRST_BCKFFT_ATT_N]=i;
if(genparm[SECOND_FFT_ENABLE] != 0 && genparm[SECOND_FFT_ATT_N] > fft2_n-2)
                                      genparm[SECOND_FFT_ATT_N]=fft2_n-2;
// The player of the interface has its own buffer against gaps.
if(es->fast)genparm[OUTPUT_DELAY_MARGIN]=50;
if(es->low_delay)genparm[OUTPUT_DELAY_MARGIN]=20;
for(i=0; i<MAX_GENPARM; i++)normal[i]=genparm[i];
expert_changes();
get_wideband_sizes();
if(kill_all_flag)return FALSE;
write_parameter_list(normal);
file=fopen(rxpar_filenames[rx_mode],"w");
if(file == NULL)return FALSE;
for(i=0; i<MAX_GENPARM+2; i++)
                     fprintf(file,"%s [%d]\n",genparm_text[i],genparm[i]);
fprintf(file,"\nWritten by the Linrad 2026 engine\n");
fclose(file);
return TRUE;
}

// The computer that sends has told what kind of data it is.
void modern_engine_network(void)
{
if(!engine_parameters(ui.rx_ad_speed,(ui.rx_input_mode&IQ_DATA) != 0))
  engine_failed("The settings can not be written. Is the disk full or the folder read-only?");
}

// Keep the answers in the folder of the configuration.
static void engine_save_setup(void)
{
int i, *p;
FILE *file;
p=(int*)(&ui);
ui.check=UI_VERNR;
ui.screen_width_factor=-1600;
ui.screen_height_factor=-1000;
es->rate=ui.rx_ad_speed;
es->iq=(ui.rx_input_mode&IQ_DATA) != 0;
es->rf_channels=ui.rx_rf_channels;
es->device_name[0]=0;
if(ui.rx_addev_no == UNDEFINED_DEVICE_CODE ||
                    ui.rx_addev_no == DISABLED_DEVICE_CODE)
  {
  if(es->task == LE_TASK_DEVICE && ui.use_extio == 0 && es->task_key == 'A')
    {
    engine_failed("No receiver was chosen.");
    return;
    }
  }
else
  {
  display_rx_input_source(es->device_name);
  }
file=fopen(userint_filename,"w");
if(file == NULL)
  {
  engine_failed("The settings can not be written. Is the disk full or the folder read-only?");
  return;
  }
for(i=0; i<MAX_UIPARM; i++)fprintf(file,"%s [%d]\n",uiparm_text[i],p[i]);
parfile_end(file);
es->state=LE_STOPPED;
}

// Called by the main menu instead of waiting for a key. Returns the key to
// use or zero when it is time to stop.
int modern_engine_key(void)
{
int speed, channels, iq;
char s[200];
FILE *file;
if(engine_started != 0)return 0;
engine_started=1;
#if(OSNUM == OSNUM_WINDOWS)
{
HANDLE h;
h=CreateThread(NULL,0,engine_loop,NULL,0,NULL);
if(h != NULL)CloseHandle(h);
}
#else
{
pthread_t id;
if(pthread_create(&id,NULL,engine_loop,NULL) == 0)pthread_detach(id);
}
#endif
ui.tx_enable=0;
if(es->task == LE_TASK_NETWORK)
  {
  if((ui.network_flag&NET_RX_OUTPUT) == 0)ui.network_flag|=NET_RXOUT_RAW16;
  verify_network(TRUE);
  engine_save_setup();
  return 0;
  }
if(es->task == LE_TASK_DEVICE)
  {
  ui.operator_skil=OPERATOR_SKIL_EXPERT;
  sys_func(THRFLAG_SET_RX_IO);
  if(kill_all_flag)return 0;
  engine_save_setup();
  return 0;
  }
rx_mode=es->rx_mode;
if(es->source != LE_SOURCE_DEVICE)
  {
  ui.network_flag&=NET_RX_OUTPUT;
  ui.use_extio=0;
  }
if(!es->net_out)ui.network_flag&=NET_RX_INPUT;
if(es->out_device != LE_SAVED_OUTPUT || ui.rx_dadev_no == UNDEFINED_DEVICE_CODE)
  {
  ui.rx_dadev_no=DISABLED_DEVICE_CODE;
  ui.rx_max_da_bytes=2;
  ui.rx_max_da_channels=2;
  ui.rx_min_da_bytes=1;
  ui.rx_min_da_channels=1;
  ui.rx_min_da_speed=5000;
  ui.rx_max_da_speed=1000000;
  }
#if(OSNUM == OSNUM_WINDOWS)
if(es->out_device >= 0 && modern_use_sound_output(es->out_device) != 0)
  {
  engine_failed("The sound output can not be opened. Another program may use it, or it is not connected.");
  return 0;
  }
#endif
if(es->source == LE_SOURCE_RAW)
  {
  if(!raw_header(es->wav_path,&speed,&iq))
    {
    engine_failed("This is not a recording made by Linrad.");
    return 0;
    }
  ui.rx_addev_no=DISABLED_DEVICE_CODE;
  ui.rx_ad_speed=speed;
  ui.rx_input_mode=iq ? IQ_DATA : 0;
  if(!engine_parameters(speed,iq))goto writeerr;
  file=fopen("adfile","w");
  if(file == NULL)goto writeerr;
  fprintf(file,"%s\n",es->wav_path);
  fclose(file);
  save_uiparm();
  return '1';
  }
if(es->source == LE_SOURCE_WAV)
  {
  if(!wav_header(es->wav_path,&speed,&channels))
    {
    sprintf(s,"This is not a WAV file that Linrad can read.");
    engine_failed(s);
    return 0;
    }
  iq=channels == 2 && es->wav_iq;
  ui.rx_addev_no=DISABLED_DEVICE_CODE;
  ui.rx_rf_channels=1;
  ui.rx_ad_channels=channels;
  ui.rx_input_mode=iq ? IQ_DATA : 0;
  ui.rx_ad_speed=speed;
  if(!engine_parameters(speed,iq))goto writeerr;
  file=fopen("adwav","w");
  if(file == NULL)goto writeerr;
  fprintf(file,"%s\n",es->wav_path);
  fclose(file);
  save_uiparm();
  return '2';
  }
if(es->source == LE_SOURCE_DEVICE)
  {
  if((ui.network_flag&NET_RX_INPUT) != 0)
    {
    save_uiparm();
    return 'A'+rx_mode;
    }
  if(ui.rx_ad_speed <= 0 || (ui.rx_addev_no == UNDEFINED_DEVICE_CODE &&
                                                      ui.use_extio == 0))
    {
    engine_failed("The receiver is not set up. Choose it in the settings.");
    return 0;
    }
  if(!engine_parameters(ui.rx_ad_speed,(ui.rx_input_mode&IQ_DATA) != 0))
                                                            goto writeerr;
  save_uiparm();
  return 'A'+rx_mode;
  }
#if(OSNUM == OSNUM_WINDOWS)
if(modern_use_sound_input(es->in_device,es->in_rate) != 0)
  {
  engine_failed("The sound input can not be opened. Another program may use it, or it is not connected.");
  return 0;
  }
if(es->in_iq)
  {
  ui.rx_ad_channels=2;
  ui.rx_input_mode=IQ_DATA;
  if(es->in_swap)ui.rx_soundcard_radio=RX_SOUNDCARD_RADIO_UNDEFINED_REVERSED;
  }
if(!engine_parameters(es->in_rate,es->in_iq))goto writeerr;
save_uiparm();
return 'A'+rx_mode;
#else
engine_failed("Use the list of SDR receivers for sound input in the Linux version.");
return 0;
#endif
writeerr:;
engine_failed("The settings can not be written. Is the disk full or the folder read-only?");
return 0;
}

// Used instead of the questions about a recording.
void modern_engine_recording(int *repeat, int *iq, int *swap)
{
*repeat=es->wav_repeat;
*iq=es->wav_iq;
*swap=es->wav_swap;
rx_mode=es->rx_mode;
}

// Start with the filter the interface wants.
void modern_engine_baseband(void)
{
bg.filter_flat=es->filter_half;
bg.filter_curv=es->filter_curve;
bg.bfo_freq=es->bfo_hz;
bg.agc_flag=rx_mode == MODE_FM ? 0 : 1;
bg.output_gain=rx_mode == MODE_FM ? 5 : 5000;
}

// The third FFT makes the filter of the sound. Its block is a part of the
// delay, as long as 0.2 to 0.4 s with the usual settings. For the quick
// sound path it is made about as short as the first FFT. Its resolution
// is then 20 Hz (40 Hz with low delay), enough for speech and digital
// modes. Called before make_baseband_graph sizes it; nothing else changes.
void modern_engine_fft3(void)
{
float span, bw, fine;
int n, pixels;
if(es == NULL || timf3_sampling_speed <= 0)return;
fine=timf3_sampling_speed/256;
if(!es->fast)
  {
// Back to the default if an earlier quick start left it coarse.
  if(bg.bandwidth > fine)bg.bandwidth=fine;
  return;
  }
span=es->low_delay ? 0.025F : 0.05F;
bw=2/span;
if(bg.bandwidth < bw)bg.bandwidth=bw;
n=(int)(2*timf3_sampling_speed/bg.bandwidth);
if(n < 16)n=16;
pixels=bg.xright-bg.xleft-6*text_width;
if(pixels < 1)pixels=1;
// The graph must not need more points than the transform has.
bg.pixels_per_point=1;
while(2+pixels/bg.pixels_per_point > n/2 && bg.pixels_per_point < 64)bg.pixels_per_point*=2;
}

// Without a sound card the output thread hands on the sound in blocks of
// up to 85 ms, and waits until the baseband has more than one block. For
// the quick sound path the player of the interface has its own buffer, so
// the blocks are made 10 ms (5 ms with low delay); the sound then comes
// evenly and not in lumps that leave the player empty when one is late.
int modern_engine_fast(void)
{
return es != NULL && es->fast;
}

void modern_engine_da_block(void)
{
int most;
if(es == NULL || !es->fast)return;
most=genparm[DA_OUTPUT_SPEED]/(es->low_delay ? 200 : 100);
while(snd[RXDA].block_frames > most && snd[RXDA].block_frames > 64)
  {
  snd[RXDA].block_frames/=2;
  snd[RXDA].interrupt_rate*=2;
  }
}

// The whole band is processed, the interface does the zooming.
void modern_engine_view(int pixels)
{
wg.first_xpoint=0;
wg.xpoints_per_pixel=(fft1_size+pixels-1)/pixels;
wg.pixels_per_xpoint=wg.xpoints_per_pixel == 1 ? 1 : 0;
}
