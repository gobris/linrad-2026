// Copyright (c) 2026 TA2NC (github.com/gobris) and Linrad 2026 contributors
// MIT license, the same as Linrad. See LICENSE.
//
// Mouse friendly receive screen: fixed window layout, toolbar, hints, zoom
// with the wheel, peak hold and joined curves. Display code only.
// This file is included by palette.c after modern_ui.c.

#include <math.h>
#include "fft2def.h"
#include "seldef.h"
#include "blnkdef.h"
#include "hwaredef.h"
#include "modern_nr.c"
#if(OSNUM == OSNUM_LINUX)
#include <pthread.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

void init_screensave(void);
void close_screensave(void);

// ********************  fixed window layout  **********************

int modern_toolbar_height(void)
{
if(modern.layout != 0)return 0;
return text_height+9;
}

// First pixel row of the two status lines at the bottom.
static int status_y(void)
{
return (screen_last_line-1)*text_height;
}

typedef struct {int x1,x2,y1,y2;} MODERN_RECT;

static void set_place(WG_PARMS *a, int x1, int x2, int y1, int y2)
{
int *p;
// All window structures start with ytop, ybottom, xleft and xright.
p=(int*)a;
p[0]=y1;
p[1]=y2;
p[2]=x1;
p[3]=x2;
}

// Called each time a window is placed on the screen. Returns TRUE if the
// window has a fixed place. Windows for special purposes are not known here
// and are placed with the original method.
int modern_place_graph(WG_PARMS *a)
{
int top, bottom, mid, afc, hires, x, y, w, wr, wm, wa, wh, minw, minh, free_w;
if(modern.layout != 0)return FALSE;
minw=current_graph_minw;
minh=current_graph_minh;
top=modern_toolbar_height();
bottom=status_y()-4;
if(rx_mode == MODE_TXTEST || rx_mode == MODE_RADAR)return FALSE;
mid=top+(bottom-top)*56/100;
// The lower row needs room for the controls in the baseband window.
if(bottom-mid < 13*text_height)mid=bottom-13*text_height;
if(mid-top < 8*text_height)return FALSE;
if(a == &wg)
  {
  set_place(a,0,screen_last_xpixel,top,mid-2);
  wg.yborder=top+(mid-top)*60/100;
  return TRUE;
  }
hires=(genparm[SECOND_FFT_ENABLE] != 0);
afc=(genparm[AFC_ENABLE] != 0 && genparm[AFC_LOCK_RANGE] != 0);
// Right column: frequency control and coherent graph. Then the meter.
wr=18*text_width;
wm=14*text_width;
free_w=screen_width-wr-wm-4;
if(free_w < 36*text_width+26*text_width*hires+20*text_width*afc)return FALSE;
wh=0;
wa=0;
if(hires)wh=free_w*30/100;
if(hires && wh < 26*text_width)wh=26*text_width;
if(afc || ui.rx_rf_channels == 2)wa=free_w*27/100;
if(wa != 0 && wa < 20*text_width)wa=20*text_width;
w=free_w-wh-wa;
if(w < 36*text_width)return FALSE;
if(a == (void*)&hg)
  {
  set_place(a,0,wh-2,mid,bottom);
  return TRUE;
  }
if(a == (void*)&bg)
  {
  set_place(a,wh,wh+w-2,mid,bottom);
  bg.yborder=mid+(bottom-mid)*36/100;
  return TRUE;
  }
x=wh+w;
if(a == (void*)&ag)
  {
  y=bottom;
  if(ui.rx_rf_channels == 2)
    {
    minh=dpg.size*text_width+(int)(dpg.size*text_height/2.5);
    if(bottom-mid-minh < 6*text_height)return FALSE;
    y=bottom-minh-2;
    }
  set_place(a,x,x+wa-2,mid,y);
  return TRUE;
  }
if(a == (void*)&pg)
  {
  set_place(a,x,x+minw,bottom-minh,bottom);
  return TRUE;
  }
x+=wa;
if(a == (void*)&mg)
  {
  set_place(a,x,x+wm-2,mid,bottom);
  return TRUE;
  }
x+=wm;
if(a == (void*)&fg)
  {
  set_place(a,x,x+minw,mid,mid+minh);
  return TRUE;
  }
if(a == (void*)&cg)
  {
  set_place(a,x,x+minw,bottom-minh,bottom);
  return TRUE;
  }
return FALSE;
}

// In the fixed layout a click on a border line does nothing at all.
static int on_border(void)
{
int i;
for(i=0; i<no_of_scro; i++)
  {
  if(new_mouse_x >= scro[i].x1 && new_mouse_x <= scro[i].x2 &&
     new_mouse_y >= scro[i].y1 && new_mouse_y <= scro[i].y2)
    {
    if(new_mouse_x <= scro[i].x1+2 || new_mouse_x >= scro[i].x2-2 ||
       new_mouse_y <= scro[i].y1+2 || new_mouse_y >= scro[i].y2-2)return TRUE;
    if(scro[i].no == WIDE_GRAPH && abs(new_mouse_y-wg.yborder) <= 1)
                                                               return TRUE;
    if(scro[i].no == BASEBAND_GRAPH && abs(new_mouse_y-bg.yborder) <= 1)
                                                               return TRUE;
    }
  }
return FALSE;
}

static int in_rect(BUTTONS *b)
{
return new_mouse_x >= b[0].x1 && new_mouse_x <= b[0].x2 &&
       new_mouse_y >= b[0].y1 && new_mouse_y <= b[0].y2;
}

// ********************  zoom and scroll  **************************

#define VIEW_ZOOM_IN 1
#define VIEW_ZOOM_OUT 2
#define VIEW_FULL 3
#define VIEW_SCROLL 4
#define VIEW_TUNE 5
#define VIEW_CENTER 6
#define VIEW_GAIN 7
static void engine_hardware(int what);
static float start_frequency;
static double start_time=0;
static volatile int view_request=0;
static int view_x;
static int view_pixels;
static int scale_drag_x;

static float points_per_pixel(void)
{
if(wg.pixels_per_xpoint > 1)return 1.0F/(float)wg.pixels_per_xpoint;
if(wg.xpoints_per_pixel < 1)return 1;
return (float)wg.xpoints_per_pixel;
}

// The range can only be changed by the thread that uses it. Hand over the
// job the same way as a mouse click on the wide graph does it.
static void request_view(int what, int x, int pixels)
{
if(mouse_task != -1 || mouse_inhibit || numinput_flag != 0)return;
if(leftpressed != BUTTON_IDLE || rightpressed != BUTTON_IDLE)return;
if(lbutton_state != 0 || new_lbutton_state != 0)return;
view_x=x;
view_pixels=pixels;
view_request=what;
mouse_task=WIDE_GRAPH;
lir_sched_yield();
if( (ui.network_flag & NET_RXIN_FFT1) != 0)
  {
  lir_set_event(EVENT_FFT1_READY);
  }
else
  {
  lir_set_event(EVENT_TIMF1);
  }
}

static void change_view(int what, int x, int pixels)
{
int i, span, old, tuned, margin, need;
float p, px;
// Linrad only processes the visible range. This many points are needed
// on each side of the station for the baseband window.
need=1+(int)(0.55F*timf3_sampling_speed/fft1_hz_per_point);
modern_wg_save_old();
wg_freq_adjustment_mode=0;
if(x < wg_first_xpixel)x=wg_first_xpixel;
if(x > wg_last_xpixel)x=wg_last_xpixel;
px=(float)(x-wg_first_xpixel);
p=(float)wg.first_xpoint+px*points_per_pixel();
old=wg.first_xpoint;
// The full width is used by make_wide_graph.
wg_xpixels=screen_last_xpixel-6*text_width+1;
if(modern.layout != 0)wg_xpixels=wg_last_xpixel-wg_first_xpixel+1;
switch(what)
  {
  case VIEW_ZOOM_IN:
  for(i=0; i < 1+wg.xpoints_per_pixel/6; i++)
    {
    if(wg_xpixels*points_per_pixel() > (float)(4*need+40))increase_wg_pixels_per_points();
    }
  break;

  case VIEW_ZOOM_OUT:
  for(i=0; i < 1+wg.xpoints_per_pixel/5; i++)
    {
    if(wg_xpixels*points_per_pixel() < (float)fft1_size)
                                          decrease_wg_pixels_per_points();
    }
  break;

  case VIEW_FULL:
  i=0;
  while(i<10000 && wg_xpixels*points_per_pixel() < (float)fft1_size)
    {
    decrease_wg_pixels_per_points();
    i++;
    }
  break;
  }
// Move the station half the way to the middle each time.
if(mix1_selfreq[0] > 0 && what == VIEW_ZOOM_IN)
                             px=0.5F*(px+0.5F*(float)wg_xpixels);
wg.first_xpoint=(int)(p-px*points_per_pixel());
if(what == VIEW_SCROLL)wg.first_xpoint=old-
                               (int)((float)pixels*points_per_pixel());
span=(int)((float)wg_xpixels*points_per_pixel());
// Linrad can only receive inside the visible range, so keep the frequency
// we are listening to on the screen.
if(mix1_selfreq[0] > 0)
  {
  tuned=(int)(mix1_selfreq[0]/fft1_hz_per_point);
  margin=need+span/50;
  if(margin > span/2)margin=span/2;
  if(wg.first_xpoint > tuned-margin)wg.first_xpoint=tuned-margin;
  if(wg.first_xpoint < tuned+margin-span)wg.first_xpoint=tuned+margin-span;
  }
if(wg.first_xpoint > fft1_size-span)wg.first_xpoint=fft1_size-span;
if(wg.first_xpoint < 0)wg.first_xpoint=0;
make_wide_graph(TRUE);
}

static void view_activity(void)
{
if(leftpressed != BUTTON_RELEASED)return;
leftpressed=BUTTON_IDLE;
mouse_active_flag=0;
if(view_request == VIEW_CENTER || view_request == VIEW_GAIN)
  {
  engine_hardware(view_request);
  }
else if(view_request == VIEW_TUNE)
  {
  new_mix1_curx[0]=-1;
  if(start_frequency < mix1_lowest_fq)start_frequency=mix1_lowest_fq;
  if(start_frequency > mix1_highest_fq)start_frequency=mix1_highest_fq;
  if(make_new_signal(0,start_frequency))
    {
    sc[SC_FREQ_READOUT]++;
    if(genparm[SECOND_FFT_ENABLE] != 0)sc[SC_HG_FQ_SCALE]++;
    sc[SC_BG_FQ_SCALE]++;
    awake_screen();
    }
  if(new_baseb_flag == -1)baseb_reset_counter++;
  }
else
  {
  change_view(view_request,view_x,view_pixels);
  }
view_request=0;
}

static void scale_drag_activity(void)
{
if(leftpressed != BUTTON_RELEASED)return;
leftpressed=BUTTON_IDLE;
mouse_active_flag=0;
if(abs(mouse_x-scale_drag_x) > 2)change_view(VIEW_SCROLL,0,
                                                 mouse_x-scale_drag_x);
}

// First thing to do when the wide graph gets a mouse task.
int modern_view_task(void)
{
if(view_request == 0)return FALSE;
current_mouse_activity=view_activity;
mouse_active_flag=1;
return TRUE;
}

// The mouse was pressed in the wide graph. Is it on the frequency scale?
int modern_scale_drag(void)
{
if(modern.layout != 0 || !in_rect(&wgbutt[WG_FREQ_ADJUSTMENT_MODE]))
                                                              return FALSE;
scale_drag_x=mouse_x;
current_mouse_activity=scale_drag_activity;
mouse_active_flag=1;
return TRUE;
}


// direction is 1 when the wheel is turned towards the user.
void modern_wheel(int direction)
{
if(modern.layout != 0 || mouse_inhibit || rx_mode == MODE_TXTEST ||
                                           rx_mode == MODE_RADAR)goto tune;
if(in_rect(&wgbutt[WG_WATERF_ZERO]))
  {
  wg.waterfall_db_zero+=(float)direction;
  goto wg_waterfall;
  }
if(in_rect(&wgbutt[WG_WATERF_GAIN]))
  {
  wg.waterfall_db_gain*=direction > 0 ? 0.87F : 1.15F;
  if(wg.waterfall_db_gain < 0.05F)wg.waterfall_db_gain=0.05F;
  if(wg.waterfall_db_gain > 9.9F)wg.waterfall_db_gain=9.9F;
wg_waterfall:;
  make_modepar_file(GRAPHTYPE_WG);
  sc[SC_WG_WATERF_REDRAW]++;
  return;
  }
if(in_rect(&bgbutt[BG_WATERF_ZERO]))
  {
  bg.waterfall_zero+=(float)direction;
  goto bg_waterfall;
  }
if(in_rect(&bgbutt[BG_WATERF_GAIN]))
  {
  bg.waterfall_gain*=direction > 0 ? 0.87F : 1.15F;
  if(bg.waterfall_gain < 0.05F)bg.waterfall_gain=0.05F;
  if(bg.waterfall_gain > 9.9F)bg.waterfall_gain=9.9F;
bg_waterfall:;
  make_bg_waterf_cfac();
  make_modepar_file(GRAPHTYPE_BG);
  sc[SC_BG_BUTTONS]++;
  sc[SC_BG_WATERF_REDRAW]++;
  return;
  }
if(new_mouse_x >= wg.xleft && new_mouse_x <= wg.xright &&
   new_mouse_y >= wg.ytop && new_mouse_y <= wg.ybottom)
  {
  // Zoom around the station we listen to, it has to stay on the screen.
  request_view(direction > 0 ? VIEW_ZOOM_OUT : VIEW_ZOOM_IN,
               mix1_selfreq[0] > 0 ? modern_tuned_pixel() : new_mouse_x,0);
  return;
  }
tune:;
step_rx_frequency(direction);
}

// ********************  change colours while running  *************

static volatile int palette_request=0;
volatile int modern_level_request=0;
static int peak_hold=FALSE;

#if(OSNUM == OSNUM_LINUX)
// The screen memory holds real colours. Replace the old waterfall colours.
static void recolor_screen(MODERN_RGB *old)
{
unsigned int key[512], k;
unsigned char val[512];
unsigned char *p;
int i, j, n;
memset(val,0,sizeof(val));
memset(key,0,sizeof(key));
for(i=0; i<MODERN_WF_COLORS; i++)
  {
  k=(unsigned int)old[i].b+((unsigned int)old[i].g<<8)+
                                          ((unsigned int)old[i].r<<16);
  j=(int)((k*2654435761U)>>23);
  while(val[j] != 0 && key[j] != k)j=(j+1)&511;
  key[j]=k;
  if(val[j] == 0)val[j]=(unsigned char)(MODERN_WF_FIRST+i);
  }
n=screen_width*screen_height;
for(i=0; i<n; i++)
  {
  p=&mempix_char[4*i];
  k=(unsigned int)p[0]+((unsigned int)p[1]<<8)+((unsigned int)p[2]<<16);
  j=(int)((k*2654435761U)>>23);
  while(val[j] != 0 && key[j] != k)j=(j+1)&511;
  if(val[j] != 0)
    {
    p[0]=svga_palette[3*val[j]  ];
    p[1]=svga_palette[3*val[j]+1];
    p[2]=svga_palette[3*val[j]+2];
    }
  }
}
#endif

static void next_waterfall_palette(void)
{
MODERN_RGB old[MODERN_WF_COLORS];
int i, was;
was=modern.waterfall;
for(i=0; i<MODERN_WF_COLORS; i++)old[i]=waterfall_rgb(was > 4 ? 0 : was,
                                  (float)i/(float)(MODERN_WF_COLORS-1));
unconditional_hide_mouse();
modern.waterfall=was >= 4 ? 0 : was+1;
if(!modern_change_palette())
  {
  modern.waterfall=was;
  return;
  }
#if(OSNUM == OSNUM_LINUX)
recolor_screen(old);
#else
(void)old;
#endif
modern_save();
if(was == 5)
  {
  sc[SC_WG_WATERF_REDRAW]++;
  sc[SC_BG_WATERF_REDRAW]++;
  }
lir_refresh_entire_screen();
}

// ********************  toolbar  **********************************

typedef struct {
int key;
const char *text;
const char *hint;
int x1,x2;
}TOOL;
#define TOOL_PEAK 2
#define TOOL_RECORD 7
#define TOOL_AUDIO 8
#define TOOL_FILTER 9
#define MAX_TOOL 11
static TOOL tool[MAX_TOOL]={
{'X',"Menu","Stop and go back to the menu. Key X",0,0},
{'P',"Colours","Next waterfall colours. Key P",0,0},
{'H',"Peak","Show the highest level at each frequency, click again to clear. Key H",0,0},
{'L',"Level","Adjust the waterfall to the present noise floor. Key L",0,0},
{'I',"Zoom +","See a narrower range. Or turn the wheel over the spectrum. Key I",0,0},
{'O',"Zoom -","See a wider range. Or turn the wheel over the spectrum. Key O",0,0},
{'K',"Full","See the entire range. Key K",0,0},
{'S',"Rec IQ","Record the input signal to a file, again to stop. Key S",0,0},
{'W',"Rec audio","Record the sound to a WAV file, again to stop. Key W",0,0},
{'D',"Filter: SMPS/LED","Noise filter for the sound: off, hiss, SMPS/LED, strong. Key D",0,0},
{'J',"Help","Show all keyboard commands. Key J",0,0}};

// ********************  noise filter for the sound  ***************

// The settings belong to the receive mode and are stored in par_xxx_nf.
int modern_filter=0;
int modern_digital=FALSE;
static int digital_level_set=TRUE;
static int filter_changed=FALSE;
static double level_sum=0;
static int level_count=0;
static volatile float level_factor=0;

static void filter_filename(char *s)
{
sprintf(s,"%s_nf",rxpar_filenames[rx_mode]);
}

static void load_filter(void)
{
char s[80], line[120];
FILE *file;
int i;
if(modern_engine)return;
modern_filter=0;
modern_digital=FALSE;
digital_level_set=TRUE;
if(rx_mode < 0 || rx_mode > MODE_QRSS)return;
filter_filename(s);
file=fopen(s,"r");
if(file == NULL)return;
while(fgets(line,sizeof(line),file) != NULL)
  {
  if(sscanf(line,"Noise filter [%d]",&i) == 1 && i >= 0 && i <= 3)
                                                         modern_filter=i;
  if(sscanf(line,"Digital modes [%d]",&i) == 1)modern_digital=(i == 1);
  if(sscanf(line,"Sound level set [%d]",&i) == 1)digital_level_set=(i != 0);
  }
fclose(file);
if(modern_digital)modern_filter=0;
}

static void save_filter(void)
{
char s[80];
FILE *file;
if(modern_engine)return;
if(rx_mode < 0 || rx_mode > MODE_QRSS)return;
filter_filename(s);
file=fopen(s,"w");
if(file == NULL)return;
fprintf(file,"Noise filter [%d]\nDigital modes [%d]\nSound level set [%d]\n",
               modern_filter,modern_digital ? 1 : 0,digital_level_set ? 1 : 0);
fclose(file);
}

// Sound from an ordinary radio on one channel of a soundcard.
int modern_audio_input(void)
{
return diskread_flag < 2 && (ui.rx_input_mode&IQ_DATA) == 0 &&
       (ui.network_flag&NET_RX_INPUT) == 0 && ui.use_extio == 0 &&
       ui.rx_addev_no >= 0 && ui.rx_addev_no < SPECIFIC_DEVICE_CODES &&
       ui.rx_rf_channels == 1 &&
       ui.rx_soundcard_radio == RX_SOUNDCARD_RADIO_UNDEFINED;
}

static void next_filter(void)
{
// Programs that decode digital modes need the sound unchanged.
if(modern_digital)return;
modern_filter=(modern_filter+1)&3;
filter_changed=TRUE;
save_filter();
}

// Called by init_baseband_graph() when there are no stored values.
void modern_baseband_defaults(void)
{
load_filter();
if(!modern_digital)return;
// Flat from 200 to 4800 Hz and constant gain.
bg.filter_flat=2300;
bg.filter_curv=0;
bg.agc_flag=0;
bg.output_gain=500;
}

// Called by rx_output() for each sample on the way to the soundcard, after
// the network has got its copy. b1 and b2 are NULL with one channel.
static void sound_filter(double *a1, double *a2, double *b1, double *b2)
{
NR_CONFIG cfg;
double x[4], rate;
int morse, channels;
if(modern_digital)
  {
  if(digital_level_set || level_factor > 0)return;
  level_sum+=*a1**a1+*a2**a2;
  level_count++;
  rate=(double)genparm[DA_OUTPUT_SPEED]/daout_upsamp;
// Skip the first second, the filters are not yet filled with data.
  if(level_count == (int)rate)level_sum=0;
  if(level_count < (int)(4*rate))return;
  level_sum=sqrt(level_sum/(6*rate));
  level_count=0;
// Noise at 40 to 50 dB in WSJT-X leaves room for strong signals.
  if(level_sum > 0.0001)level_factor=(float)(200/level_sum);
  level_sum=0;
  return;
  }
if(modern_filter == 0)return;
if(filter_changed)
  {
  filter_changed=FALSE;
  nr_reset();
  }
memset(&cfg,0,sizeof(cfg));
morse=rx_mode == MODE_WCW || rx_mode == MODE_NCW || rx_mode == MODE_QRSS ||
                                                      rx_mode == MODE_HSMS;
cfg.cw=morse && rx_mode != MODE_HSMS;
if(modern_filter == 1)cfg.hiss_db=9;
if(modern_filter == 2)cfg.hiss_db=6;
if(modern_filter == 3)cfg.hiss_db=15;
if(modern_filter > 1)
  {
// After an FM detector the noise no longer follows the mains.
  if(rx_mode != MODE_FM)cfg.pulses=modern_filter-1;
// A Morse signal is also a tone.
  if(!morse && rx_mode != MODE_FM)cfg.carriers=1;
  }
// High speed telegraphy is shorter than the blocks used for hiss.
if(rx_mode == MODE_HSMS)cfg.hiss_db=0;
channels=b1 == NULL ? 1 : 2;
x[0]=*a1;
x[1]=*a2;
if(channels == 2)
  {
  x[2]=*b1;
  x[3]=*b2;
  }
nr_sample(x,channels,(double)genparm[DA_OUTPUT_SPEED]/daout_upsamp,&cfg);
*a1=x[0];
*a2=x[1];
if(channels == 2)
  {
  *b1=x[2];
  *b2=x[3];
  }
}

static float blanker_factor=0;
#include "engine.c"

void modern_sound_filter(double *a1, double *a2, double *b1, double *b2)
{
sound_filter(a1,a2,b1,b2);
if(modern_engine)engine_sound(a1,a2,b1,b2);
}

// Called by the screen thread. Set the sound level once for digital modes.
static void set_digital_level(void)
{
if(!modern_digital || digital_level_set || level_factor <= 0)return;
bg.output_gain*=level_factor;
digital_level_set=TRUE;
level_factor=0;
save_filter();
make_modepar_file(GRAPHTYPE_BG);
sc[SC_FFT3_SCALE]++;
}

static int tool_hover=-1;
static int tool_drawn_state=-1;
static int hint_no=-1;
static int hint_x=-1;
static int hint_y=-1;
static int readout_x=-1;
static int toolbar_visible=FALSE;
volatile int modern_help_query=FALSE;
int modern_help_no;

static int tool_at(int x, int y)
{
int i;
if(modern.layout != 0 || !toolbar_visible ||
                                y >= modern_toolbar_height()-2)return -1;
for(i=0; i<MAX_TOOL; i++)
  {
  if(x >= tool[i].x1 && x <= tool[i].x2)return i;
  }
return -1;
}

static int tool_state(void)
{
return (peak_hold ? 1 : 0)+(diskwrite_flag ? 2 : 0)+
       (wav_write_flag != 0 ? 4 : 0)+8*modern_filter+(modern_digital ? 64 : 0);
}

static void draw_toolbar(void)
{
static const char *filter_text[4]={"Filter: off     ","Filter: hiss    ",
                                  "Filter: SMPS/LED","Filter: strong  "};
const char *text;
int i, x, h, on;
h=modern_toolbar_height()-4;
hide_mouse(0,screen_last_xpixel,0,h+4);
x=2;
for(i=0; i<MAX_TOOL; i++)
  {
  tool[i].x1=x;
  tool[i].x2=x+((int)strlen(tool[i].text)+1)*text_width+2;
  on=(i == TOOL_PEAK && peak_hold) || (i == TOOL_RECORD && diskwrite_flag) ||
                                 (i == TOOL_AUDIO && wav_write_flag != 0);
  text=tool[i].text;
  if(i == TOOL_FILTER)text=modern_digital ? "Filter: digital " :
                                                filter_text[modern_filter];
  if(tool[i].x2 < screen_last_xpixel)
    {
    modern_frame(tool[i].x1,1,tool[i].x2-tool[i].x1+1,h,
        i == tool_hover ? MODERN_ACCENT_COLOR : MODERN_FRAME_COLOR);
    settextcolor((unsigned char)(on ? 12 : (i == tool_hover ? 15 : 7)));
    lir_pixwrite(x+text_width/2+1,3,(char*)text);
    }
  x=tool[i].x2+5;
  }
settextcolor(7);
tool_drawn_state=tool_state();
}

// Called for each mouse event. Returns TRUE if Linrad should not see it.
int modern_mouse_press(void)
{
static int ignore=FALSE;
int i;
if(new_lbutton_state == 0 && new_rbutton_state == 0)
  {
  ignore=FALSE;
  return FALSE;
  }
// Ignore everything until the button is released, so nothing happens if
// the mouse is moved away from the border line or the toolbar.
if(ignore)return TRUE;
if(mouse_inhibit || mouse_task != -1)return FALSE;
if(modern.layout != 0 || rx_mode == MODE_TXTEST || rx_mode == MODE_RADAR)
                                                              return FALSE;
if(numinput_flag != 0)return FALSE;
if(new_lbutton_state == 1 && lbutton_state == 0)
  {
  i=tool_at(new_mouse_x,new_mouse_y);
  if(i >= 0)
    {
    store_in_kbdbuf(tool[i].key);
    ignore=TRUE;
    return TRUE;
    }
  ignore=on_border();
  return ignore;
  }
if(new_rbutton_state == 1 && rbutton_state == 0)ignore=on_border();
return ignore;
}

// Keys for the functions above. Returns TRUE if the key is used here.
int modern_rx_key(int key)
{
if(rx_mode == MODE_TXTEST || rx_mode == MODE_RADAR)return FALSE;
switch(key)
  {
  case 'P':
  palette_request=1;
  return TRUE;

  case 'H':
  peak_hold=!peak_hold;
  modern_clear_peak();
  return TRUE;

  case 'L':
  modern_level_request=1;
  return TRUE;

  case 'D':
  next_filter();
  return TRUE;

  case 'I':
  request_view(VIEW_ZOOM_IN,modern_tuned_pixel(),0);
  return TRUE;

  case 'O':
  request_view(VIEW_ZOOM_OUT,modern_tuned_pixel(),0);
  return TRUE;

  case 'K':
  request_view(VIEW_FULL,modern_tuned_pixel(),0);
  return TRUE;

  case 'J':
  mouse_inhibit=TRUE;
  init_screensave();
  if(kill_all_flag)return TRUE;
  help_message(1);
  if(kill_all_flag)return TRUE;
  close_screensave();
  lir_refresh_screen();
  mouse_inhibit=FALSE;
  return TRUE;
  }
return FALSE;
}

int modern_tuned_pixel(void)
{
int x;
x=(wg_first_xpixel+wg_last_xpixel)/2;
if(mix1_selfreq[0] > 0 && wg_hz_per_pixel > 0)x=wg_first_xpixel+
           (int)((mix1_selfreq[0]-wg_first_frequency)/wg_hz_per_pixel);
return x;
}

// ********************  peak hold  ********************************

static short int wg_peak[MODERN_MAX_WIDTH];

void modern_clear_peak(void)
{
peak_clear_pending=TRUE;
}

// Update the peak in one column. Returns the row or -1.
static int peak_row(int xpix, int y, int redrawn)
{
if(!peak_hold)return -1;
if(redrawn || wg_peak[xpix] <= wg.yborder || wg_peak[xpix] > y)
                                              wg_peak[xpix]=(short int)y;
return wg_peak[xpix];
}

// ********************  joined curves  ****************************

// The windows below are drawn by the original code with one dot for each
// column. Add vertical lines that join the dots, and remove them again
// before the dots are moved.
static short int join_y1[4][MODERN_MAX_WIDTH];
static short int join_y2[4][MODERN_MAX_WIDTH];
static int join_x1[2]={0,0};
static int join_x2[2]={-1,-1};

static unsigned char hg_point_color(int x, int y)
{
if(x == afc_curx && y >= hg_cury0 && y < hg_cury2)return afc_cursor_color;
if(x == hg_center && y >= hg_cury1 && y < hg_cury2)return 8;
return hg_background[y];
}

// graph: 0 = high resolution graph, 1 = baseband graph
void modern_join_erase(int graph)
{
int x, y, k, ch, ymin, ymax;
if(modern.spectrum == MODERN_SPECTRUM_DOTS)return;
ymin=graph == 0 ? hg_ymax : bg_ymax;
ymax=graph == 0 ? hg_y0 : bg_y0;
for(x=join_x1[graph]; x<=join_x2[graph]; x++)
  {
  for(ch=0; ch<2; ch++)
    {
    k=2*graph+ch;
    for(y=join_y1[k][x]; y<=join_y2[k][x]; y++)
      {
      if(y >= ymin && y <= ymax)lir_setpixel(x,y,graph == 0 ?
                        hg_point_color(x,y) : bg_point_color(x,y));
      }
    join_y1[k][x]=1;
    join_y2[k][x]=0;
    }
  }
join_x2[graph]=-1;
}

static void join_channel(int graph, int ch, int channels, short int *s,
              int x1, int x2, int ymin, int ymax, unsigned char color)
{
int x, y, k, a, b, t, lim;
k=2*graph+ch;
for(x=x1+1; x<=x2; x++)
  {
  a=s[channels*(x-1)+ch];
  b=s[channels*x+ch];
  if(a < ymin || a > ymax || b < ymin || b > ymax)continue;
  if(a > b)
    {
    t=a;
    a=b;
    b=t;
    }
// Do not write on the buttons.
  lim=ymin;
  if(graph == 1 && x >= bgbutt[BG_SQUELCH_LEVEL].x1 &&
       lim <= bgbutt[BG_SQUELCH_LEVEL].y2)lim=bgbutt[BG_SQUELCH_LEVEL].y2+1;
  if(a < lim)a=lim;
  if(graph == 0 && (x >= hgbutt[HG_SPECTRUM_GAIN].x1 ||
        x <= hgbutt[show_map65 ? HG_MAP65_STRONG : HG_SPECTRUM_ZERO].x2) &&
        b >= hgbutt[HG_SPECTRUM_GAIN].y1)b=hgbutt[HG_SPECTRUM_GAIN].y1-1;
  for(y=a; y<=b; y++)lir_setpixel(x,y,color);
  join_y1[k][x]=(short int)a;
  join_y2[k][x]=(short int)b;
  }
}

void modern_join_draw(int graph, int channels, int x1, int x2)
{
int x, k;
if(modern.spectrum == MODERN_SPECTRUM_DOTS)return;
if(x1 < 0 || x2 >= MODERN_MAX_WIDTH)return;
for(x=x1; x<=x2; x++)
  {
  for(k=2*graph; k<2*graph+2; k++)
    {
    join_y1[k][x]=1;
    join_y2[k][x]=0;
    }
  }
if(graph == 0)
  {
  if(channels == 2)join_channel(0,1,2,hg_spectrum,x1,x2,hg_ymax,hg_y0,13);
  join_channel(0,0,channels,hg_spectrum,x1,x2,hg_ymax,hg_y0,
               (unsigned char)(channels == 2 ? 10 : MODERN_TRACE_COLOR));
  }
else
  {
  join_channel(1,1,2,fft3_spectrum,x1,x2,bg_ymax,bg_y0,13);
  join_channel(1,0,2,fft3_spectrum,x1,x2,bg_ymax,bg_y0,10);
  }
join_x1[graph]=x1;
join_x2[graph]=x2;
}

// ********************  hints and readout  ************************

// Find the help text for what is below the mouse pointer.
static int find_help_no(void)
{
int i, sx, sy;
sx=mouse_x;
sy=mouse_y;
modern_help_no=-1;
for(i=0; i<no_of_scro; i++)
  {
  if(scro[i].x1 <= sx && scro[i].x2 >= sx &&
     scro[i].y1 <= sy && scro[i].y2 >= sy &&
     (scro[i].no != METER_GRAPH || mg_flag != 0))
    {
    modern_help_query=TRUE;
    switch(scro[i].no)
      {
      case WIDE_GRAPH: help_on_wide_graph(); break;
      case HIRES_GRAPH: help_on_hires_graph(); break;
      case AFC_GRAPH: help_on_afc_graph(); break;
      case BASEBAND_GRAPH: help_on_baseband_graph(); break;
      case POL_GRAPH: help_on_pol_graph(); break;
      case COH_GRAPH: help_on_coherent_graph(); break;
      case FREQ_GRAPH: help_on_freq_graph(); break;
      case METER_GRAPH: help_on_meter_graph(); break;
      }
    modern_help_query=FALSE;
    }
  }
return modern_help_no;
}

// Read a help text as one long line. Returns FALSE if it is missing.
int modern_read_help(int no, char *out, int size)
{
FILE *f;
char line[512], tag[16];
int n, k, found;
out[0]=0;
f=fopen("help.lir","r");
if(f == NULL)return FALSE;
sprintf(tag,"[%d]",no);
k=(int)strlen(tag);
n=0;
found=FALSE;
while(fgets(line,sizeof(line),f) != NULL)
  {
  char *p;
  p=line;
  if(found && line[0] == '[')break;
  if(!found)
    {
    if(strncmp(line,tag,(size_t)k) != 0)continue;
    found=TRUE;
    p=line+k;
    }
  while(*p != 0 && n < size-2)
    {
    if(*p == '\n' || *p == '\r')
      {
      p++;
      continue;
      }
    out[n]=*p;
    n++;
    p++;
    }
  if(n > 0 && n < size-2 && out[n-1] != ' ')
    {
    out[n]=' ';
    n++;
    }
  }
fclose(f);
out[n]=0;
return found;
}

static void write_status(int line, int col, unsigned char color,
                                                         const char *txt)
{
char s[256];
int y, w;
y=(screen_last_line-1+line)*text_height;
w=screen_last_xpixel-col*text_width;
if(w <= 0)return;
hide_mouse(col*text_width,screen_last_xpixel,y,y+text_height);
lir_fillbox(col*text_width,y,w,text_height,0);
strncpy(s,txt,sizeof(s)-1);
s[sizeof(s)-1]=0;
w/=text_width;
if(w < (int)sizeof(s))s[w]=0;
settextcolor(color);
lir_pixwrite(col*text_width,y+1,s);
settextcolor(7);
}

static void update_hint(void)
{
char s[256];
int no;
if(new_mouse_x == hint_x && new_mouse_y == hint_y && hint_no != -1)return;
hint_x=new_mouse_x;
hint_y=new_mouse_y;
if(tool_hover >= 0)
  {
  no=100000+tool_hover;
  if(no != hint_no)write_status(0,0,7,tool[tool_hover].hint);
  hint_no=no;
  return;
  }
if(new_mouse_x >= wg_first_xpixel && new_mouse_x <= wg_last_xpixel &&
   new_mouse_y >= wg.ytop && new_mouse_y <= wg.ybottom && !on_border())
  {
  no=0;
  while(no < MAX_WGBUTT && !in_rect(&wgbutt[no]))no++;
  if(no == MAX_WGBUTT || no == WG_FREQ_ADJUSTMENT_MODE)
    {
    no=no == MAX_WGBUTT ? 200000 : 200001;
    if(no != hint_no)write_status(0,0,7,no == 200000 ?
 "Click to listen here. Wheel: zoom around the station. Drag the frequency scale to scroll." :
 "Drag left or right to scroll. Wheel: zoom.");
    hint_no=no;
    return;
    }
  }
no=find_help_no();
if(on_border() || no < 0)no=0;
if(no == hint_no)return;
hint_no=no;
s[0]=0;
if(no > 0)
  {
  modern_read_help(no,s,(int)sizeof(s));
// Show complete sentences only, as many as there is room for.
  if((int)strlen(s) > screen_last_col)
    {
    int i;
    i=screen_last_col-1;
    while(i > 20 && s[i] != '.')i--;
    if(i > 20)s[i+1]=0;
    }
  }
else
  {
  strcpy(s,"Point at something to see what it does.");
  }
write_status(0,0,(unsigned char)(no > 0 ? 7 : 8),s);
}

static void update_readout(void)
{
char s[100];
double f;
float db;
int y;
if(new_mouse_x < wg_first_xpixel || new_mouse_x > wg_last_xpixel ||
               new_mouse_y < wg.ytop || new_mouse_y > wg.ybottom)
  {
  if(readout_x == 0)return;
  readout_x=0;
  write_status(1,66,8,"");
  return;
  }
readout_x=new_mouse_x;
f=0.000001*(double)(wg_first_frequency+
              (float)(new_mouse_x-wg_first_xpixel)*wg_hz_per_pixel);
f+=0.1*(double)frequency_scale_offset;
y=abs(fft1_spectrum[new_mouse_x]);
db=(float)(20*log10(wg.yzero))+(float)(wg.ybottom-y)*wg_db_per_pixel;
sprintf(s,"Pointer %.5f MHz  %.1f dB",f,db);
write_status(1,66,11,s);
}

// When a new frequency is selected, narrowband_dsp() tells do_fft3(),
// do_mix2() and rx_output() to pause and waits until they have done so.
// do_fft3() does not look at the request while it has data to process or
// when the frequency differs from the previous one, and a thread that is
// just about to wait for an event can miss the call. The baseband then stops
// for ever. This small thread helps them out. It does not depend on the
// screen. The data that is skipped is discarded by narrowband_dsp() anyway.
static void guard_threads(void)
{
if(thread_command_flag[THREAD_FFT3] == THRFLAG_IDLE &&
   (thread_status_flag[THREAD_FFT3] == THRFLAG_SEM_WAIT ||
    thread_status_flag[THREAD_FFT3] == THRFLAG_ACTIVE))
  {
  timf3_px=timf3_pa;
  lir_set_event(EVENT_FFT3);
  }
if(thread_command_flag[THREAD_MIX2] == THRFLAG_IDLE &&
   thread_status_flag[THREAD_MIX2] == THRFLAG_SEM_WAIT)
                                              lir_set_event(EVENT_MIX2);
if(thread_command_flag[THREAD_RX_OUTPUT] == THRFLAG_IDLE &&
   thread_status_flag[THREAD_RX_OUTPUT] == THRFLAG_SEM_WAIT)
                                              lir_set_event(EVENT_BASEB);
}

static int guard_running=FALSE;

#if(OSNUM == OSNUM_WINDOWS)
static DWORD WINAPI guard_loop(PVOID arg)
#else
static void *guard_loop(void *arg)
#endif
{
int i;
(void)arg;
i=0;
while(!kill_all_flag)
  {
  lir_sleep(5000);
// Leave the normal procedure 20 ms to finish before helping.
  if(thread_command_flag[THREAD_NARROWBAND_DSP] == THRFLAG_ACTIVE &&
     (thread_command_flag[THREAD_FFT3] == THRFLAG_IDLE ||
      thread_command_flag[THREAD_MIX2] == THRFLAG_IDLE))
    {
    i++;
    if(i > 4)guard_threads();
    }
  else
    {
    i=0;
    }
  }
guard_running=FALSE;
return 0;
}

static void start_guard(void)
{
#if(OSNUM == OSNUM_WINDOWS)
HANDLE h;
#else
pthread_t id;
#endif
if(guard_running)return;
guard_running=TRUE;
#if(OSNUM == OSNUM_WINDOWS)
h=CreateThread(NULL,0,guard_loop,NULL,0,NULL);
if(h == NULL)guard_running=FALSE; else CloseHandle(h);
#else
if(pthread_create(&id,NULL,guard_loop,NULL) != 0)
  {
  guard_running=FALSE;
  }
else
  {
  pthread_detach(id);
  }
#endif
}

// ********************  keep the screen out of the way  ***********

// The signal processing has to wait while the screen thread holds the mutex
// for the averaged spectrum. Copy the spectrum and release the mutex before
// the drawing starts.
static float *spectrum_copy=NULL;
static int spectrum_copy_size=0;

// The drawing code averages over several points and looks a little outside
// the spectrum at the edges. Fill that margin with the outermost values.
#define SPECTRUM_MARGIN 4096

float *modern_copy_spectrum(void)
{
int i, n;
float *x;
n=fft1_size;
if(n > spectrum_copy_size)
  {
  free(spectrum_copy);
  spectrum_copy=malloc((size_t)(n+2*SPECTRUM_MARGIN)*sizeof(float));
  spectrum_copy_size=spectrum_copy == NULL ? 0 : n;
  }
if(spectrum_copy == NULL)return NULL;
x=&spectrum_copy[SPECTRUM_MARGIN];
lir_mutex_lock(MUTEX_FFT1SLOWSUM);
memcpy(x,fft1_slowsum,(size_t)n*sizeof(float));
lir_mutex_unlock(MUTEX_FFT1SLOWSUM);
for(i=0; i<SPECTRUM_MARGIN; i++)
  {
  spectrum_copy[i]=x[0];
  x[n+i]=x[n-1];
  }
return x;
}

// Let all other threads go first when the computer is busy.
static void lower_screen_priority(void)
{
#if(OSNUM == OSNUM_WINDOWS)
SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
#elif defined(__linux__)
setpriority(PRIO_PROCESS,(id_t)syscall(SYS_gettid),5);
#endif
}

// The automatic noise blanker can lock up when the input level is high. It
// removes everything, finds that there is no noise and stays there. Raise
// the limit in steps until the real noise floor is measured, then go back
// to the factor selected by the user.
static double blanker_time=0;
static double level_time=0;

static void unlock_blanker(void)
{
double t1;
t1=current_time();
if(level_time != 0 && t1 > level_time)
  {
  level_time=0;
  if(modern.autozero != 0)modern_level_request=1;
  }
if(genparm[SECOND_FFT_ENABLE] == 0 || hg.stupid_bln_mode != 1)
  {
  if(blanker_factor > 0)hg.stupid_bln_factor=blanker_factor;
  blanker_factor=0;
  blanker_time=t1;
  return;
  }
if(blanker_factor <= 0 && stupid_blanker_rate < 80)
  {
  blanker_time=t1;
  return;
  }
if(t1-blanker_time < 1.5)return;
blanker_time=t1;
if(stupid_blanker_rate < 20)
  {
  hg.stupid_bln_factor=blanker_factor;
  blanker_factor=0;
  level_time=t1+8;
  return;
  }
if(blanker_factor <= 0)blanker_factor=hg.stupid_bln_factor;
if(hg.stupid_bln_factor < 2000)hg.stupid_bln_factor*=4;
}

// Tune to the latest station when reception starts. Sound from a radio is
// received as it is, with zero beat at 0 Hz.
static void tune_at_start(void)
{
if(modern_engine)return;
if(start_time == 0)return;
if(mix1_selfreq[0] > 0)
  {
  start_time=0;
  return;
  }
if(current_time()-start_time < 1.5)return;
start_frequency=(float)fg.tune_frequency;
if(start_frequency <= 0)
  {
  if(!modern_audio_input())
    {
    start_time=0;
    return;
    }
  start_frequency=700;
  if(rx_mode == MODE_SSB)start_frequency=(float)fabs(bg.bfo_freq);
  if(rx_mode == MODE_FM || rx_mode == MODE_AM)start_frequency=3000;
  }
request_view(VIEW_TUNE,0,0);
start_time=current_time();
}

// Called by the screen thread when the main spectrum has been updated.
void modern_rx_update(void)
{
int i;
if(palette_request != 0)
  {
  palette_request=0;
  next_waterfall_palette();
  }
peak_clear_pending=FALSE;
if(modern.layout != 0)return;
tune_at_start();
unlock_blanker();
set_digital_level();
i=tool_at(new_mouse_x,new_mouse_y);
if(i != tool_hover || tool_state() != tool_drawn_state || !toolbar_visible)
  {
  tool_hover=i;
  draw_toolbar();
  toolbar_visible=TRUE;
  }
if(!mouse_inhibit && numinput_flag == 0)
  {
  update_hint();
  update_readout();
  }
}

// Called when the screen thread starts.
void modern_rx_start(void)
{
load_filter();
start_time=current_time();
filter_changed=TRUE;
level_sum=0;
level_count=0;
level_factor=0;
start_guard();
lower_screen_priority();
toolbar_visible=FALSE;
tool_hover=-1;
hint_no=-1;
readout_x=-1;
peak_hold=FALSE;
view_request=0;
palette_request=0;
join_x2[0]=-1;
join_x2[1]=-1;
blanker_factor=0;
blanker_time=current_time();
level_time=0;
}
