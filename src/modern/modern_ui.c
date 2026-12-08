// Copyright (c) 2026 TA2NC (github.com/gobris) and Linrad 2026 contributors
//
// Permission is hereby granted, free of charge, to any person
// obtaining a copy of this software and associated documentation
// files (the "Software"), to deal in the Software without restriction,
// including without limitation the rights to use, copy, modify,
// merge, publish, distribute, sublicense, and/or sell copies of
// the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be
// included in all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
// EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES
// OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
// NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
// HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
// WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
// FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE
// OR OTHER DEALINGS IN THE SOFTWARE.

// This file is included by palette.c so that no makefile needs a new object.
// Linrad stores the screen as palette numbers. Everything below works by
// filling palette positions 60 to 254, which the original leaves empty, so
// the drawing routines for X11, MIT-SHM, framebuffer and Windows are reused.

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "uidef.h"
#include "fft1def.h"
#include "fft3def.h"
#include "sigdef.h"
#include "keyboard_def.h"
#include "thrdef.h"
#include "vernr.h"
#include "modern_fonts.h"
#if(OSNUM == OSNUM_WINDOWS)
#include <windows.h>
#include "wscreen.h"
#endif
#if(OSNUM == OSNUM_LINUX)
#include <sys/types.h>
#include <sys/stat.h>
#include "lscreen.h"
#include "xdef.h"
#endif

#define MODERN_VERNR 1
#define MODERN_PARMS 8
static char modern_filename[]="par_appearance";
static char *modern_parm_text[MODERN_PARMS]={"Theme","Waterfall colours",
         "Font size","Spectrum style","Waterfall auto zero",
         "Main menu style","Window layout","check"};
static const int modern_parm_max[MODERN_PARMS]={2,5,5,2,1,1,1,MODERN_VERNR};
MODERN_PARM modern={0,0,0,0,1,0,0,MODERN_VERNR};
static unsigned char original_palette[3*60];
static int original_saved=FALSE;
static unsigned char *modern_coverage=NULL;
static int modern_text_now=-1;
int modern_color_now=7;
int modern_first_run=FALSE;

// ********************  settings file  ****************************

// The folder for recordings is made when it is needed.
void modern_make_folder(const char *name)
{
#if(OSNUM == OSNUM_WINDOWS)
CreateDirectoryA(name,NULL);
#else
if(mkdir(name,0755) != 0)return;
#endif
}

// Used instead of questions in the terminal when par_userint is missing.
void modern_default_userint(void)
{
ui.vga_mode=12;
ui.mouse_speed=8;
ui.operator_skil=OPERATOR_SKIL_NORMAL;
ui.font_scale=2;
ui.screen_width_factor=90;
ui.screen_height_factor=90;
ui.process_priority=1;
ui.max_blocked_cpus=0;
ui.autostart=0;
if(modern_engine)
  {
// The window is never shown. A large one has room for all graphs.
  ui.screen_width_factor=-1600;
  ui.screen_height_factor=-1000;
  return;
  }
modern_first_run=TRUE;
}

static void modern_defaults(void)
{
memset(&modern,0,sizeof(MODERN_PARM));
modern.autozero=1;
modern.check=MODERN_VERNR;
}

void modern_load(void)
{
FILE *file;
int i, k, val;
int *parm;
char line[256];
modern_defaults();
parm=(int*)(&modern);
file=fopen(modern_filename,"r");
if(file == NULL)return;
while(fgets(line,sizeof(line),file) != NULL)
  {
  for(i=0; i<MODERN_PARMS; i++)
    {
    k=(int)strlen(modern_parm_text[i]);
    if(strncmp(line,modern_parm_text[i],(size_t)k) == 0 &&
       sscanf(&line[k]," [%d]",&val) == 1 &&
       val >= 0 && val <= modern_parm_max[i])parm[i]=val;
    }
  }
fclose(file);
if(modern.check != MODERN_VERNR)modern_defaults();
}

static int modern_save(void)
{
FILE *file;
int i;
int *parm;
parm=(int*)(&modern);
file=fopen(modern_filename,"w");
if(file == NULL)return FALSE;
for(i=0; i<MODERN_PARMS; i++)
  {
  fprintf(file,"%s [%d]\n",modern_parm_text[i],parm[i]);
  }
return fclose(file) == 0;
}

// ********************  palette  **********************************

typedef struct {unsigned char r,g,b;} MODERN_RGB;

static const MODERN_RGB theme_dark[16]={
{ 13, 17, 23},{ 44, 62, 84},{ 47,110, 84},{ 72,187,201},
{170, 62, 62},{160, 90,180},{200,140, 60},{197,206,216},
{112,124,138},{ 96,156,255},{102,222,142},{116,226,240},
{255,112,112},{226,146,255},{255,214, 98},{244,248,252}};

static const MODERN_RGB theme_contrast[16]={
{  0,  0,  0},{ 46, 70,110},{ 30,140, 90},{ 64,214,230},
{210, 60, 60},{190,100,220},{230,160, 50},{232,236,240},
{150,160,170},{110,170,255},{100,245,140},{120,240,255},
{255,110,110},{240,150,255},{255,225, 80},{255,255,255}};

typedef struct {float pos; unsigned char r,g,b;} MODERN_STOP;
#define MODERN_MAX_STOP 9
static const MODERN_STOP wf_stops[5][MODERN_MAX_STOP]={
// Night: dark blue noise, cyan and yellow signals, red when very strong.
{{0,6,10,24},{0.14F,10,24,60},{0.28F,16,52,112},{0.42F,20,108,168},
 {0.56F,60,190,190},{0.70F,190,230,110},{0.82F,255,214,70},
 {0.92F,255,120,50},{1,255,245,235}},
// Viridis
{{0,68,1,84},{0.125F,71,45,123},{0.25F,59,82,139},{0.375F,44,114,142},
 {0.5F,33,145,140},{0.625F,40,174,128},{0.75F,94,201,98},
 {0.875F,173,220,48},{1,253,231,37}},
// Inferno
{{0,0,0,4},{0.125F,31,12,72},{0.25F,85,15,109},{0.375F,136,34,106},
 {0.5F,186,54,85},{0.625F,227,89,51},{0.75F,249,140,10},
 {0.875F,249,201,50},{1,252,255,164}},
// Ice
{{0,4,8,16},{0.2F,8,30,56},{0.4F,14,70,110},{0.55F,30,120,160},
 {0.7F,90,180,205},{0.85F,180,226,238},{1,255,255,255},
 {1,255,255,255},{1,255,255,255}},
// Grey
{{0,0,0,0},{1,255,255,255},{1,255,255,255},{1,255,255,255},{1,255,255,255},
 {1,255,255,255},{1,255,255,255},{1,255,255,255},{1,255,255,255}}};

static MODERN_RGB waterfall_rgb(int n, float t)
{
const MODERN_STOP *s;
MODERN_RGB c;
int i;
float f;
s=wf_stops[n];
i=0;
while(i < MODERN_MAX_STOP-2 && t > s[i+1].pos)i++;
f=s[i+1].pos-s[i].pos;
if(f > 0)f=(t-s[i].pos)/f;
if(f < 0)f=0;
if(f > 1)f=1;
c.r=(unsigned char)((float)s[i].r+f*(float)(s[i+1].r-s[i].r)+0.5F);
c.g=(unsigned char)((float)s[i].g+f*(float)(s[i+1].g-s[i].g)+0.5F);
c.b=(unsigned char)((float)s[i].b+f*(float)(s[i+1].b-s[i].b)+0.5F);
return c;
}

static MODERN_RGB mix_rgb(MODERN_RGB a, MODERN_RGB b, float f)
{
MODERN_RGB c;
c.r=(unsigned char)((float)a.r+f*(float)(b.r-a.r)+0.5F);
c.g=(unsigned char)((float)a.g+f*(float)(b.g-a.g)+0.5F);
c.b=(unsigned char)((float)a.b+f*(float)(b.b-a.b)+0.5F);
return c;
}

// Compute all colours with 8 bits for each of red, green and blue.
static void modern_colors(MODERN_RGB *c)
{
static const MODERN_RGB trace={120,220,255};
static const MODERN_RGB fill={34,96,150};
static const MODERN_RGB accent={64,160,255};
static const MODERN_RGB black={0,0,0};
int i, j;
if(!original_saved)
  {
// The table is still in its original state with 6 bits, order is BGR.
  memcpy(original_palette,svga_palette,3*60);
  for(i=0; i<3; i++)original_palette[i]=0;
  original_saved=TRUE;
  }
for(i=0; i<256; i++)c[i]=black;
for(i=0; i<60; i++)
  {
  c[i].b=(unsigned char)(original_palette[3*i  ]*255/63);
  c[i].g=(unsigned char)(original_palette[3*i+1]*255/63);
  c[i].r=(unsigned char)(original_palette[3*i+2]*255/63);
  }
switch(modern.theme)
  {
  case MODERN_THEME_DARK:
  for(i=0; i<16; i++)c[i]=theme_dark[i];
  break;

  case MODERN_THEME_CONTRAST:
  for(i=0; i<16; i++)c[i]=theme_contrast[i];
  break;
  }
// The user may have selected a grey background in the global parameters.
if(ui.bkg_color != 0)
  {
  i=12*ui.bkg_color;
  if(i > 255)i=255;
  c[0].r=c[0].g=c[0].b=(unsigned char)i;
  }
for(i=0; i<MODERN_WF_COLORS; i++)
  {
  c[MODERN_WF_FIRST+i]=waterfall_rgb(modern.waterfall > 4 ? 0 :
               modern.waterfall,(float)i/(float)(MODERN_WF_COLORS-1));
  }
for(i=1; i<16; i++)
  {
  for(j=0; j<3; j++)
    {
    c[MODERN_AA_FIRST+3*(i-1)+j]=mix_rgb(c[0],c[i],0.25F*(float)(j+1));
    }
  }
for(i=0; i<MODERN_FILL_COLORS; i++)
  {
  c[MODERN_FILL_FIRST+i]=mix_rgb(c[0],fill,
                  0.75F-0.60F*(float)i/(float)(MODERN_FILL_COLORS-1));
  }
c[MODERN_TRACE_COLOR]=trace;
c[MODERN_ACCENT_COLOR]=accent;
c[MODERN_BORDER_COLOR]=mix_rgb(c[0],c[7],0.22F);
c[MODERN_PEAK_COLOR]=mix_rgb(c[0],c[14],0.8F);
c[MODERN_FRAME_COLOR]=mix_rgb(c[0],c[7],0.42F);
c[MODERN_BLACK]=black;
}

// Call before the system dependent code converts svga_palette.
void modern_palette_6bit(void)
{
MODERN_RGB c[256];
int i;
modern_colors(c);
for(i=0; i<255; i++)
  {
  svga_palette[3*i  ]=c[i].b>>2;
  svga_palette[3*i+1]=c[i].g>>2;
  svga_palette[3*i+2]=c[i].r>>2;
  }
}

// Call after the conversion on screens with 24 bit colours.
void modern_palette_8bit(int rgb_order)
{
MODERN_RGB c[256];
int i;
modern_colors(c);
for(i=0; i<255; i++)
  {
  svga_palette[3*i  ]=rgb_order ? c[i].r : c[i].b;
  svga_palette[3*i+1]=c[i].g;
  svga_palette[3*i+2]=rgb_order ? c[i].b : c[i].r;
  }
}

// Change colours while running. Use only when the entire screen will be
// redrawn. Returns FALSE if the new colours will be used at next start.
static int modern_change_palette(void)
{
#if(OSNUM == OSNUM_WINDOWS)
modern_palette_8bit(TRUE);
modern_win_set_palette();
return TRUE;
#else
if(screen_type == SCREEN_TYPE_SVGALIB || color_depth < 24)return FALSE;
modern_palette_8bit(FALSE);
return TRUE;
#endif
}

// ********************  waterfall  ********************************

// level is the same number the original program used as an index to its
// 23 colours, so the zero and gain controls work as before.
unsigned char modern_waterfall_color(float level)
{
int i;
if(modern.waterfall == 5)
  {
  i=(int)level;
  if(level < 0)i=0;
  if(i >= MAX_COLOR_SCALE)i=MAX_COLOR_SCALE-1;
  return color_scale[i];
  }
// No data yet in this part of the waterfall.
if(level < -60)return 0;
if(!(level > 0))return MODERN_WF_FIRST;
if(level >= (float)MAX_COLOR_SCALE)return MODERN_WF_FIRST+MODERN_WF_COLORS-1;
return (unsigned char)(MODERN_WF_FIRST+
       (int)(level*(float)MODERN_WF_COLORS/(float)MAX_COLOR_SCALE));
}

static int compare_short(const void *a, const void *b)
{
return (int)(*(const short int*)a)-(int)(*(const short int*)b);
}

// Find the waterfall zero that places the noise floor (the median) at
// 20 percent of the colour scale. db_unit is the number of dB for one
// step in data.
int modern_waterfall_zero(const short int *data, int size, float db_unit,
                                               float gain, float *db_zero)
{
#define MODERN_SAMPLES 4096
short int *buf;
int i, n, step;
if(gain <= 0 || size < 16)return FALSE;
buf=malloc(MODERN_SAMPLES*sizeof(short int));
if(buf == NULL)return FALSE;
step=1+size/MODERN_SAMPLES;
n=0;
for(i=0; i<size && n<MODERN_SAMPLES; i+=step)
  {
  if(data[i] != (short int)0x8000)
    {
    buf[n]=data[i];
    n++;
    }
  }
if(n < 16)
  {
  free(buf);
  return FALSE;
  }
qsort(buf,(size_t)n,sizeof(short int),compare_short);
*db_zero=db_unit*(float)buf[n/2]-0.2F*(float)MAX_COLOR_SCALE/gain;
free(buf);
return TRUE;
}

// ********************  fonts  ************************************

// Return 0 to 3 for an anti-aliased font or -1 for the original fonts.
int modern_font_number(void)
{
if(modern.font == MODERN_FONT_CLASSIC)return -1;
if(modern.font != MODERN_FONT_AUTO)return modern.font-1;
if(screen_height < 850 || screen_width < 1250)return 0;
if(screen_height < 1300)return 1;
if(screen_height < 1900)return 2;
return 3;
}

int modern_expand_font(void)
{
const MODERN_FONT *f;
int i, n;
n=modern_font_number();
modern_coverage=chk_free(modern_coverage);
modern_text_now=-1;
if(n < 0)return FALSE;
f=&modern_fonts[n];
font_w=f->w;
font_h=f->h;
font_xsep=0;
font_ysep=1;
font_size=font_w*font_h;
vga_font=malloc((size_t)(256*font_size));
modern_coverage=malloc((size_t)(256*font_size));
if(vga_font == NULL || modern_coverage == NULL)
  {
  lir_errcod=1035;
  return TRUE;
  }
for(i=0; i<128*font_size; i++)
  {
  modern_coverage[2*i  ]=f->data[i]>>4;
  modern_coverage[2*i+1]=f->data[i]&15;
  }
modern_textcolor(7);
return TRUE;
}

void modern_textcolor(unsigned char color)
{
unsigned char shade[5];
int i, k;
modern_color_now=color;
if(modern_coverage == NULL)
  {
  k=font_w*font_h*256;
  for(i=0; i<k; i++)if(vga_font[i] != 0)vga_font[i]=(char)color;
  return;
  }
if(color == modern_text_now)return;
modern_text_now=color;
shade[0]=0;
shade[4]=color;
for(i=1; i<4; i++)
  {
  if(color >= 1 && color <= 15)
    {
    shade[i]=(unsigned char)(MODERN_AA_FIRST+3*(color-1)+i-1);
    }
  else
    {
    shade[i]=i > 1 ? color : 0;
    }
  }
k=256*font_size;
for(i=0; i<k; i++)vga_font[i]=(char)shade[modern_coverage[i]];
}

// ********************  wide spectrum  ****************************

#define MODERN_MAX_WIDTH 16384
static short int wg_top[MODERN_MAX_WIDTH];
static short int wg_bottom[MODERN_MAX_WIDTH];
static int peak_clear_pending=TRUE;

static int peak_row(int xpix, int y, int redrawn);

// Draw one column of the main spectrum. The curve is drawn as a vertical
// line that joins the value in the column to the left. new_y and old_y are
// screen coordinates. cursor is the colour of a frequency cursor or -1.
void modern_wg_column(int xpix, int new_y, int old_y, int color,
                                                int cursor, int refresh)
{
int i, y, ya, yb, y1, y2, ymin, ymax, left, bkg, peak;
if(xpix < 0 || xpix >= MODERN_MAX_WIDTH)return;
left=new_y;
if(xpix > wg_first_xpixel)left=abs(fft1_spectrum[xpix-1]);
if(left <= wg.yborder || left >= wg.ybottom)left=new_y;
ya=new_y;
yb=new_y;
if(left < new_y)ya=left+1;
if(left > new_y)yb=left-1;
ymin=wg.yborder+1;
ymax=wg.ybottom-1;
// Do not write on the buttons. The first five are the border lines.
for(i=WG_BORDER+1; i<MAX_WGBUTT; i++)
  {
  if(xpix >= wgbutt[i].x1 && xpix <= wgbutt[i].x2 &&
     wgbutt[i].y2 > wg.yborder && wgbutt[i].y1 < wg.ybottom)
    {
    if(wgbutt[i].y1 < (wg.yborder+wg.ybottom)/2)
      {
      if(ymin <= wgbutt[i].y2)ymin=wgbutt[i].y2+1;
      }
    else
      {
      if(ymax >= wgbutt[i].y1)ymax=wgbutt[i].y1-1;
      }
    }
  }
y1=ymin;
y2=ymax;
peak=peak_row(xpix,new_y,peak_clear_pending || old_y == wg.ybottom-1);
// The graph was just redrawn if the old value is at the base line.
if(!refresh && peak < 0 && old_y != wg.ybottom-1)
  {
  y1=wg_top[xpix] < ya ? wg_top[xpix] : ya;
  y2=wg_bottom[xpix] > yb ? wg_bottom[xpix] : yb;
  if(y1 < ymin)y1=ymin;
  if(y2 > ymax)y2=ymax;
  }
for(y=y1; y<=y2; y++)
  {
  if(y >= ya && y <= yb)
    {
    bkg=color;
    }
  else
    {
    bkg=wg_background[y];
    if(y == peak)
      {
      bkg=MODERN_PEAK_COLOR;
      }
    else if(cursor >= 0)
      {
      bkg=cursor;
      }
    else
      {
      if(y > yb && bkg == 0 && modern.spectrum == MODERN_SPECTRUM_FILLED)
        {
        bkg=MODERN_FILL_FIRST+((y-wg.yborder)*MODERN_FILL_COLORS)/
                                           (wg.ybottom-wg.yborder+1);
        }
      }
    }
  lir_setpixel(xpix,y,(unsigned char)bkg);
  }
wg_top[xpix]=(short int)ya;
wg_bottom[xpix]=(short int)yb;
}

// Frames around windows and buttons are less bright than the text.
unsigned char modern_frame_color(unsigned char color)
{
if(color == 7 && modern.theme != MODERN_THEME_CLASSIC)
                                              return MODERN_FRAME_COLOR;
return color;
}

// ********************  baseband spectrum  ************************

static short int bg_top[MODERN_MAX_WIDTH];
static short int bg_bottom[MODERN_MAX_WIDTH];

// Colour of a point in the baseband spectrum when the curve is not there.
static unsigned char bg_point_color(int x, int y)
{
if(bg_filterfunc_y[x] == y)return 14;
if(bg_carrfilter_y[x] == y)return 58;
if( (x == curv_xpixel && y >= bg_y4 && y < bg_y3) ||
    (x == flat_xpixel && y >= bg_ymax && y < bg_y4) )return 14;
if( (x == bfo_xpixel && y >= bg_y3 && y < bg_y2) ||
    (x == bfo10_xpixel && y >= bg_y2 && y < bg_y1) ||
    (x == bfo100_xpixel && y >= bg_y1) )return 12;
return bg_background[y];
}

// Draw one column of the baseband spectrum for a single receive channel.
// Columns must be drawn from left to right.
void modern_bg_column(int xpix, int new_y, int ymin, int ymax)
{
int y, ya, yb, left;
if(xpix < 0 || xpix >= MODERN_MAX_WIDTH)return;
left=new_y;
if(xpix > bg_first_xpixel)left=fft3_spectrum[xpix-1];
if(left < ymin || left > ymax)left=new_y;
ya=new_y;
yb=new_y;
if(left < new_y)ya=left+1;
if(left > new_y)yb=left-1;
// Do not write on the squelch buttons.
if(xpix >= bgbutt[BG_SQUELCH_LEVEL].x1 &&
                   ymin <= bgbutt[BG_SQUELCH_LEVEL].y2)
                                    ymin=bgbutt[BG_SQUELCH_LEVEL].y2+1;
for(y=bg_top[xpix]; y<=bg_bottom[xpix]; y++)
  {
  if(y >= ymin && y <= ymax && (y < ya || y > yb))
                          lir_setpixel(xpix,y,bg_point_color(xpix,y));
  }
for(y=ya; y<=yb; y++)
  {
  if(y >= ymin && y <= ymax)lir_setpixel(xpix,y,MODERN_TRACE_COLOR);
  }
bg_top[xpix]=(short int)ya;
bg_bottom[xpix]=(short int)yb;
}

// ********************  main menu  ********************************

static void modern_write(int x, int y, unsigned char color, const char *txt,
                                                            int max_chars)
{
char s[256];
strncpy(s,txt,sizeof(s)-1);
s[sizeof(s)-1]=0;
if(max_chars > (screen_width-x)/text_width)
                                     max_chars=(screen_width-x)/text_width;
if(max_chars <= 0)return;
if(max_chars < (int)sizeof(s))s[max_chars]=0;
settextcolor(color);
lir_pixwrite(x,y,s);
}

static void modern_frame(int x, int y, int w, int h, unsigned char color)
{
lir_fillbox(x,y,w,1,color);
lir_fillbox(x,y+h-1,w,1,color);
lir_fillbox(x,y,1,h,color);
lir_fillbox(x+w-1,y,1,h,color);
}

typedef struct {
int key;
int x,y,w;
int chip;
const char *name;
const char *label;
const char *note;
}MODERN_ITEM;
#define MODERN_MAX_ITEM 40
static MODERN_ITEM item[MODERN_MAX_ITEM];
static int items=0;
static int hover=-1;
static int modern_menu_active=FALSE;

static int modern_row(void)
{
return text_height+8;
}

static void draw_item(int n, int active)
{
MODERN_ITEM *p;
int x, h, chars;
p=&item[n];
h=text_height+2;
lir_fillbox(p->x,p->y,4,h,active ? MODERN_ACCENT_COLOR : 0);
x=p->x+10;
modern_frame(x,p->y,p->chip*text_width+8,h,
                        active ? MODERN_ACCENT_COLOR : MODERN_BORDER_COLOR);
modern_write(x+4,p->y+1,active ? 15 : 11,p->name,p->chip);
x+=p->chip*text_width+8+text_width;
chars=(p->x+p->w-x)/text_width-1;
modern_write(x,p->y+1,active ? 15 : 7,p->label,chars);
if(p->note != NULL)
  {
  chars-=(int)strlen(p->label)+2;
  x+=((int)strlen(p->label)+2)*text_width;
  modern_write(x,p->y+1,active ? 7 : 8,p->note,chars);
  }
}

static int add_item(int key, int x, int y, int w, int chip, const char *name,
                                     const char *label, const char *note)
{
if(items >= MODERN_MAX_ITEM)return y;
item[items].key=key;
item[items].x=x;
item[items].y=y;
item[items].w=w;
item[items].chip=chip;
item[items].name=name;
item[items].label=label;
item[items].note=note;
draw_item(items,FALSE);
items++;
return y+modern_row();
}

static int item_at(int x, int y)
{
int i;
for(i=0; i<items; i++)
  {
  if(x >= item[i].x && x < item[i].x+item[i].w &&
     y >= item[i].y-3 && y < item[i].y+modern_row()-3)return i;
  }
return -1;
}

// Wait for a key or for a click on an item. Result in lir_inkey.
static void modern_wait(void)
{
int n, pressed;
hover=-1;
pressed=FALSE;
// Do not react on a click that was made on a previous screen.
while(new_lbutton_state == 1 && !kill_all_flag)lir_sleep(10000);
lbutton_state=0;
while(!kill_all_flag)
  {
  n=item_at(new_mouse_x,new_mouse_y);
  if(n != hover)
    {
    if(hover >= 0)draw_item(hover,FALSE);
    if(n >= 0)draw_item(n,TRUE);
    hover=n;
    settextcolor(7);
    }
  lir_refresh_screen();
  lir_sleep(15000);
  if(new_lbutton_state == 1)
    {
    pressed=TRUE;
    }
  else
    {
    if(pressed)
      {
      pressed=FALSE;
      if(n >= 0)
        {
        lir_inkey=item[n].key;
        break;
        }
      }
    }
  test_keyboard();
  if(lir_inkey != 0)break;
  }
lbutton_state=0;
settextcolor(7);
}

static const char *mode_label(int i)
{
static const char *en[MAX_RX_MODE]={"Weak signal CW","Normal CW",
    "Meteor scatter CW","SSB","FM","AM","QRSS CW","TX test",
    "Soundcard test","Analog hardware tune","Radar"};
return en[i];
}

static const char *mode_note(int i)
{
static const char *en[MAX_RX_MODE]={"EME, very weak CW","","high speed","","",
                                    "","very slow CW","spectrum","","",""};
return en[i];
}

static void modern_header(const char *title, const char *right)
{
int w, y;
y=text_height;
modern_write(2*text_width,y,15,title,60);
w=2*text_width+((int)strlen(title)+3)*text_width;
modern_write(w,y,8,right,(screen_width-w)/text_width-2);
y+=text_height+text_height/2;
lir_fillbox(0,y,screen_width-1,1,MODERN_BORDER_COLOR);
lir_fillbox(2*text_width,y-1,(w-5*text_width),3,MODERN_ACCENT_COLOR);
}

// Draw the main menu. Returns a text line below the menu for messages, or
// zero if the window is too small or the original menu is selected.
int modern_main_menu(char *source)
{
static char modekey[MAX_RX_MODE][2];
char s[256];
int i, x, y, w, ytop, ymax, newco, expert, gap;
modern_menu_active=FALSE;
items=0;
gap=2*text_width;
w=(screen_width-4*gap)/3;
if(modern.menu == 1 || w < 34*text_width ||
                screen_height < 20*modern_row()+5*text_height)return 0;
newco=(ui.operator_skil == OPERATOR_SKIL_NEWCOMER);
expert=(ui.operator_skil == OPERATOR_SKIL_EXPERT);
sprintf(s,"%s   %s%s",
      newco ? "newcomer mode" :
      expert ? "expert mode" : "normal mode",
      source,(ui.network_flag&NET_RX_OUTPUT) != 0 ?
      "   NETWORK OUTPUT ON" : "");
modern_header(PROGRAM_NAME,s);
ytop=4*text_height;
ymax=ytop;
// Column 1, receive modes.
x=gap;
y=ytop;
modern_write(x,y,14,"RECEIVE",30);
y+=2*text_height;
y=add_item('P',x,y,w,1,"P","Profiles","EME, contest, WSJT-X");
if(ui.rx_addev_no != DISABLED_DEVICE_CODE)
  {
  for(i=0; i<MAX_RX_MODE; i++)
    {
    if(newco && newcomer_rx_modes[i] == 0)continue;
    if(!expert && i == MODE_TUNE)continue;
    modekey[i][0]=(char)('A'+i);
    modekey[i][1]=0;
    y=add_item('A'+i,x,y,w,1,modekey[i],mode_label(i),mode_note(i));
    }
  }
if(y > ymax)ymax=y;
// Column 2, recordings and network.
x+=w+gap;
y=ytop;
if((ui.network_flag&NET_RX_INPUT) == 0)
  {
  modern_write(x,y,14,"RECORDINGS",30);
  y+=2*text_height;
  y=add_item('2',x,y,w,1,"2","Play first WAV",
                                        "list: adwav");
  y=add_item('4',x,y,w,1,"4","Choose WAV",
                                        "list: adwav");
  y=add_item('1',x,y,w,1,"1","Play first RAW",
                                        "list: adfile");
  y=add_item('3',x,y,w,1,"3","Choose RAW",
                                        "list: adfile");
  if(!newco)
    {
    y=add_item('5',x,y,w,1,"5",
                     "Convert RAW to WAV",NULL);
#if OPENCL_PRESENT == 1
#if(OSNUM == OSNUM_LINUX)
    y=add_item('6',x,y,w,1,"6","Test OpenCL",
                                     "see terminal");
#endif
#endif
#if HAVE_CUFFT == 1
#if(OSNUM == OSNUM_LINUX)
    y=add_item('7',x,y,w,1,"7","Test CUDA",
                                     "see terminal");
#endif
#endif
    }
  y+=text_height;
  }
if(!newco)
  {
  modern_write(x,y,14,"NETWORK AND EME",30);
  y+=2*text_height;
  y=add_item('T',x,y,w,1,"T",
        (ui.network_flag&NET_RX_OUTPUT) != 0 ?
        "Network output: ON" :
        "Network output: off",
        "MAP65 etc.");
  y=add_item('N',x,y,w,1,"N","Network setup",NULL);
  y=add_item('M',x,y,w,1,"M",
        "Moon tracking, EME database",NULL);
  }
if(y > ymax)ymax=y;
// Column 3, settings and help.
x+=w+gap;
y=ytop;
modern_write(x,y,14,"SETTINGS",30);
y+=2*text_height;
y=add_item('Q',x,y,w,1,"Q","Setup wizard","start here");
y=add_item('U',x,y,w,1,"U",
       "Receiver hardware and sound",NULL);
if(expert)y=add_item('V',x,y,w,1,"V","Transmit setup",
                                                                     NULL);
y=add_item('S',x,y,w,1,"S",
       "Window size and CPU",NULL);
y=add_item('Y',x,y,w,1,"Y","Appearance",
       "colours, font");
if(!newco && (ui.network_flag&NET_RX_INPUT) == 0 &&
                          ui.rx_soundcard_radio == RX_SOUNDCARD_RADIO_WSE)
  {
  y=add_item('Z',x,y,w,1,"Z","WSE hardware test",NULL);
  }
y=add_item('W',x,y,w,1,"W","Save settings",
       "par_userint");
y+=text_height;
modern_write(x,y,14,"HELP",30);
y+=2*text_height;
y=add_item(F1_KEY,x,y,w,3,"F1","Keyboard commands",
                                                                     NULL);
if(!newco)
  {
  y=add_item(F7_KEY,x,y,w,3,"F7","Show colours",NULL);
  y=add_item(F9_KEY,x,y,w,3,"F9","Emergency light",
                                                                     NULL);
  }
y=add_item(X_ESC_SYM,x,y,w,3,"ESC","Quit",NULL);
if(y > ymax)ymax=y;
modern_write(gap,ymax+text_height/2,8,
   "Click an item or press its key.",80);
settextcolor(7);
modern_menu_active=TRUE;
return ymax/text_height+2;
}

void modern_menu_wait(void)
{
if(!modern_menu_active)
  {
  to_upper_await_keyboard();
  return;
  }
modern_wait();
lir_inkey=to_upper(lir_inkey);
}

void modern_page(const char *title, const char *right)
{
items=0;
modern_header(title,right);
}

int modern_item(int key, int x, int y, int w, int chip, const char *name,
                                     const char *label, const char *note)
{
return add_item(key,x,y,w,chip,name,label,note);
}

void modern_page_wait(void)
{
modern_wait();
}

void modern_write_at(int x, int y, unsigned char color, const char *txt)
{
modern_write(x,y,color,txt,250);
}

// ********************  appearance menu  **************************

static void modern_preview(int y)
{
int i, k, x, w, h;
char s[80];
x=2*text_width;
w=(screen_width-4*text_width)/MAX_COLOR_SCALE;
if(w > 5*text_width)w=5*text_width;
h=2*text_height;
modern_write(x,y,8,"Waterfall: noise to strong signal",60);
y+=text_height+4;
for(i=0; i<w*MAX_COLOR_SCALE; i++)
  {
  lir_fillbox(x+i,y,1,h,modern_waterfall_color((float)i/(float)w));
  }
y+=h+text_height/2;
for(k=0; k<6; k++)
  {
  static const unsigned char color[6]={7,15,14,10,11,12};
  sprintf(s,"144.%03d MHz",100+25*k);
  modern_write(x+k*13*text_width,y,color[k],s,13);
  }
}

void modern_appearance_menu(void)
{
static const char *en[MODERN_PARMS-1][6]={
{"Dark","High contrast","Classic Linrad",NULL,NULL,NULL},
{"Night","Viridis","Inferno","Ice","Grey","Classic Linrad (23 colours)"},
{"Automatic","Small","Medium","Large","Extra large","Classic Linrad"},
{"Filled curve","Line","Classic dots",NULL,NULL,NULL},
{"Off","On",NULL,NULL,NULL,NULL},
{"Modern","Classic Linrad",NULL,NULL,NULL,NULL},
{"Automatic, locked","Free, drag the borders",NULL,NULL,NULL,NULL}};
static const char *en_name[MODERN_PARMS-1]={"Theme","Waterfall colours","Text size",
   "Spectrum","Set waterfall zero at start","Main menu",
   "Receive windows"};
static const char *num[MODERN_PARMS-1]={"1","2","3","4","5","6","7"};
int i, y, w, n, live, saved;
int *parm;
parm=(int*)(&modern);
live=TRUE;
saved=TRUE;
redraw:;
clear_screen();
items=0;
modern_header("Appearance",
        "click or press 1 to 7 to change, Enter to go back");
y=4*text_height;
w=screen_width-4*text_width;
if(w > 80*text_width)w=80*text_width;
for(i=0; i<MODERN_PARMS-1; i++)
  {
  y=add_item('1'+i,2*text_width,y,w,1,num[i],en_name[i],
                       en[i][parm[i]]);
  }
y+=text_height/2;
y=add_item(10,2*text_width,y,w,5,"Enter","Back",NULL);
y+=text_height;
modern_preview(y);
y+=5*text_height;
if(!live)modern_write(2*text_width,y,14,
    "Restart Linrad to see the change.",70);
if(!saved)modern_write(2*text_width,y+text_height,12,
    "Could not write par_appearance.",70);
modern_wait();
if(kill_all_flag)return;
n=lir_inkey-'1';
if(n >= 0 && n < MODERN_PARMS-1)
  {
  parm[n]++;
  if(parm[n] > modern_parm_max[n])parm[n]=0;
  saved=modern_save();
  if(n < 2)live=modern_change_palette();
#if(OSNUM == OSNUM_WINDOWS)
  if(n == 2 && (modern.font != MODERN_FONT_CLASSIC || ui.font_scale != 0))
#else
  if(n == 2)
#endif
    {
    init_font(ui.font_scale);
    if(lir_errcod != 0)return;
    }
#if(OSNUM == OSNUM_WINDOWS)
  else
    {
// A Windows font is selected in the global parameters.
    if(n == 2)live=FALSE;
    }
#endif
  goto redraw;
  }
if(lir_inkey != 10 && lir_inkey != 13 && lir_inkey != X_ESC_SYM)goto redraw;
// Make sure the main menu does not see the key used to leave this menu.
lir_inkey=0;
}
