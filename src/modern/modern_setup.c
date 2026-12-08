// Copyright (c) 2026 TA2NC (github.com/gobris) and Linrad 2026 contributors
// MIT license, the same as Linrad. See LICENSE.
//
// Setup wizard, operating profiles and mouse support for the text menus.
// This file is included by menu.c.

void save_uiparm(void);

// ********************  click on text menus  **********************

// The original menus are lines of text like "A = Soundcard". Remember such
// lines when they are written, so they can also be selected with the mouse.

typedef struct {
int x,y,len;
int key;
unsigned char color;
char text[160];
}MODERN_LINE;
#define MODERN_MAX_LINE 100
static MODERN_LINE mline[MODERN_MAX_LINE];
static int mlines=0;
extern int modern_color_now;

void modern_forget_text(void)
{
if(modern_engine)modern_engine_clear(0,1000);
mlines=0;
}

// Return the key for a line of text or zero.
static int menu_key(const char *s)
{
int i, n;
while(*s == ' ')s++;
if(strstr(s,"ress any key") != NULL || strstr(s,"PRESS ANY KEY") != NULL ||
                          strstr(s,"Any other key to exit") != NULL)return ' ';
if(s[0] == 'F' && s[1] >= '1' && s[1] <= '9')
  {
  n=s[1]-'0';
  i=2;
  if(s[2] >= '0' && s[2] <= '2')
    {
    n=10*n+s[2]-'0';
    i=3;
    }
  while(s[i] == ' ')i++;
  if(s[i] == '=' && n <= 10)return F1_KEY+n-1;
  return 0;
  }
if(!((s[0] >= 'A' && s[0] <= 'Z') || (s[0] >= '0' && s[0] <= '9')))return 0;
i=1;
while(s[i] == ' ')i++;
if(s[i] != '=')return 0;
i++;
while(s[i] == '>' || s[i] == ' ')i++;
// Something like "Q=12.5" is a value and not a menu line.
if(!((s[i] >= 'A' && s[i] <= 'Z') || (s[i] >= 'a' && s[i] <= 'z')))return 0;
return s[0];
}

static void add_line(int x, int y, int key, int color, const char *txt)
{
if(mlines >= MODERN_MAX_LINE)return;
mline[mlines].x=x;
mline[mlines].y=y;
mline[mlines].len=(int)strlen(txt);
mline[mlines].key=key;
mline[mlines].color=(unsigned char)color;
strcpy(mline[mlines].text,txt);
mlines++;
}

void modern_record_text(int x, int y, const char *txt)
{
int i, k, len, key, color;
if(modern_engine)modern_engine_text(x,y,txt);
if(!mouse_inhibit && (thread_status_flag[THREAD_SCREEN] == THRFLAG_ACTIVE ||
                      thread_status_flag[THREAD_SCREEN] == THRFLAG_SEM_WAIT ||
                      thread_status_flag[THREAD_SCREEN] == THRFLAG_IDLE))
  {
  mlines=0;
  return;
  }
len=(int)strlen(txt);
// New text replaces old text in the same place.
k=0;
for(i=0; i<mlines; i++)
  {
  if(mline[i].y != y || mline[i].x >= x+len || mline[i].x+mline[i].len <= x)
    {
    if(k != i)mline[k]=mline[i];
    k++;
    }
  }
mlines=k;
if(strstr(txt,"(Y/N)") != NULL && modern.menu == 0 &&
                                       x+len+14 < screen_last_col)
  {
// Only the latest question can be answered.
  k=0;
  for(i=0; i<mlines; i++)
    {
    if(strcmp(mline[i].text,"[Yes]") != 0 && strcmp(mline[i].text,"[No]") != 0)
      {
      if(k != i)mline[k]=mline[i];
      k++;
      }
    }
  mlines=k;
  add_line(x+len+2,y,'Y',11,"[Yes]");
  add_line(x+len+8,y,'N',11,"[No]");
  color=modern_color_now;
  settextcolor(11);
  lir_pixwrite((x+len+2)*text_width,y*text_height+1,"[Yes]");
  lir_pixwrite((x+len+8)*text_width,y*text_height+1,"[No]");
  settextcolor((unsigned char)color);
  return;
  }
key=menu_key(txt);
if(key == 0 || len >= 160)return;
add_line(x,y,key,modern_color_now,txt);
}

static void show_line(int n, int active)
{
int color;
if(n < 0 || n >= mlines)return;
color=modern_color_now;
settextcolor(active ? 15 : mline[n].color);
lir_pixwrite(mline[n].x*text_width,mline[n].y*text_height+1,mline[n].text);
lir_fillbox(mline[n].x*text_width,(mline[n].y+1)*text_height-1,
            mline[n].len*text_width,1,active ? MODERN_ACCENT_COLOR : 0);
settextcolor((unsigned char)color);
}

static int line_at(int px, int py)
{
int i, x, y;
x=px/text_width;
y=(py-1)/text_height;
for(i=0; i<mlines; i++)
  {
  if(mline[i].y == y && x >= mline[i].x && x < mline[i].x+mline[i].len &&
     (mline[i].x+mline[i].len)*text_width < screen_width)return i;
  }
return -1;
}

// Wait for a key or for a click on a menu line. Returns FALSE at once if
// there is nothing to click on. The result is in lir_inkey.
int modern_await_click(void)
{
int n, old, pressed;
if(mlines == 0 || modern.menu != 0)return FALSE;
while(new_lbutton_state == 1 && !kill_all_flag)lir_sleep(10000);
old=-1;
pressed=FALSE;
while(!kill_all_flag)
  {
  n=line_at(new_mouse_x,new_mouse_y);
  if(n != old)
    {
    show_line(old,FALSE);
    show_line(n,TRUE);
    old=n;
    lir_refresh_screen();
    }
  lir_sleep(15000);
  test_keyboard();
  if(lir_inkey != 0)break;
  if(new_lbutton_state == 1)
    {
    pressed=TRUE;
    }
  else
    {
    if(pressed && n >= 0)
      {
      lir_inkey=mline[n].key;
      break;
      }
    pressed=FALSE;
    }
  }
lbutton_state=0;
show_line(old,FALSE);
return TRUE;
}

// ********************  explain parameters  ***********************

static int explained=-1;

// Show the help text for a parameter to the right of the list.
static void explain_parameter(int parnum)
{
char *s;
char line[256];
int x, y, w, i, k, n, imax, imin;
if(parnum == explained)return;
explained=parnum;
x=62*text_width;
w=(screen_width-x)/text_width-2;
if(w < 30)return;
if(w > 90)w=90;
lir_fillbox(x-text_width,2*text_height,screen_width-x+text_width,
                           (screen_last_line-2)*text_height,0);
if(parnum < 0)
  {
  settextcolor(8);
  lir_text(62,3,"Point at a parameter to see what it does.");
  settextcolor(7);
  return;
  }
s=malloc(8192);
if(s == NULL)return;
lir_fillbox(x-text_width,3*text_height,1,20*text_height,MODERN_BORDER_COLOR);
settextcolor(15);
strncpy(line,genparm_text[parnum],200);
line[200]=0;
if((int)strlen(line) > w)line[w]=0;
lir_text(62,3,line);
fix_limits(&imax,&imin,parnum);
if(parnum == FIRST_FFT_BANDWIDTH)
  {
  sprintf(line,"Normal value %.2f, allowed %.2f to %.2f",
      0.01*genparm_default[rx_mode][parnum],0.01*imin,0.01*imax);
  }
else
  {
  sprintf(line,"Normal value %d, allowed %d to %d",
                        genparm_default[rx_mode][parnum],imin,imax);
  }
if(parnum == MIX1_BANDWIDTH_REDUCTION_N)
                             sprintf(line,"Allowed %d to %d",imin,imax);
if((int)strlen(line) > w)line[w]=0;
settextcolor(11);
lir_text(62,4,line);
settextcolor(7);
modern_read_help(201+parnum,s,8192);
n=(int)strlen(s);
i=0;
y=6;
while(i < n && y < screen_last_line)
  {
  k=w;
  if(i+k >= n)
    {
    k=n-i;
    }
  else
    {
    while(k > 10 && s[i+k] != ' ')k--;
    }
  memcpy(line,&s[i],(size_t)k);
  line[k]=0;
  lir_text(62,y,line);
  y++;
  i+=k;
  while(s[i] == ' ')i++;
  }
free(s);
}

// ********************  operating profiles  ***********************

typedef struct {
const char *id;
const char *name;
const char *note;
int mode;
int second_fft;
int afc;
int filter;      // noise filter for the sound, 0 to 3
int digital;     // for programs that decode the sound
}MODERN_PROFILE;
#define MAX_PROFILE 12
static const char profile_key[MAX_PROFILE+1]="123456789ABC";
static const MODERN_PROFILE profile[MAX_PROFILE]={
{"eme","EME and weak CW","noise blanker, frequency tracking",MODE_WCW,1,1,0,0},
{"weakcw","Weak CW, simple","one FFT, less CPU load",MODE_WCW,0,1,0,0},
{"map65","Source for MAP65","noise blanker on, then set up the network",
                                                     MODE_WCW,1,0,0,0},
{"cw","CW contest and DX","noise blanker, filter for hiss",MODE_NCW,1,0,1,0},
{"cwqrm","CW, noisy location","noise blanker, filter for SMPS and LED noise",
                                                     MODE_NCW,1,0,2,0},
{"ssb","SSB contest and DX","noise blanker, filter for hiss",
                                                     MODE_SSB,1,0,1,0},
{"ssbqrm","SSB, noisy location",
             "noise blanker, filter for SMPS and LED noise",MODE_SSB,1,0,2,0},
{"digital","Digital modes: FT8, Q65, MSK144",
      "sound for WSJT-X, 200 to 4800 Hz, no blanker, AGC or filter",
                                                     MODE_SSB,0,0,0,1},
{"beacon","Beacons and drifting carriers","no tracking, wide view",
                                                     MODE_NCW,0,0,0,0},
{"mscw","Meteor scatter CW","high speed",MODE_HSMS,0,0,0,0},
{"fm","FM","",MODE_FM,0,0,0,0},
{"am","AM broadcast","filter for hiss",MODE_AM,0,0,1,0}};

static int file_exists(const char *name)
{
FILE *f;
f=fopen(name,"r");
if(f == NULL)return FALSE;
fclose(f);
return TRUE;
}

// Which profile is in use for each receive mode. The files of the other
// profiles are kept under the names profile_<id>_par_xxx.
static char profile_filename[]="par_profile";
static int active_profile[MODE_QRSS+1];

static void load_active_profiles(void)
{
char line[120], s[40];
FILE *file;
int i, k, mode;
for(i=0; i<=MODE_QRSS; i++)active_profile[i]=-1;
file=fopen(profile_filename,"r");
if(file == NULL)return;
while(fgets(line,sizeof(line),file) != NULL)
  {
  if(sscanf(line,"%d [%39[^]]]",&mode,s) != 2)continue;
  if(mode < 0 || mode > MODE_QRSS)continue;
  for(k=0; k<MAX_PROFILE; k++)
    {
    if(profile[k].mode == mode && strcmp(profile[k].id,s) == 0 &&
         file_exists(rxpar_filenames[mode]))active_profile[mode]=k;
    }
  }
fclose(file);
}

static void save_active_profiles(void)
{
FILE *file;
int i;
file=fopen(profile_filename,"w");
if(file == NULL)return;
for(i=0; i<=MODE_QRSS; i++)
  {
  if(active_profile[i] >= 0)
          fprintf(file,"%d [%s]\n",i,profile[active_profile[i]].id);
  }
fclose(file);
}

// All files for a receive mode: par_xxx, one for each window and the noise
// filter. Returns FALSE when there are no more files.
static int mode_file(int mode, int no, char *s)
{
if(no == 0)
  {
  strcpy(s,rxpar_filenames[mode]);
  return TRUE;
  }
if(no <= MAX_GRAPHTYPES)
  {
  sprintf(s,"%s_%s",rxpar_filenames[mode],graphtype_names[no-1]);
  return TRUE;
  }
if(no == MAX_GRAPHTYPES+1)
  {
  sprintf(s,"%s_nf",rxpar_filenames[mode]);
  return TRUE;
  }
return FALSE;
}

static int move_file(const char *from, const char *to)
{
if(!file_exists(from))return TRUE;
remove(to);
return rename(from,to) == 0;
}

// Put the present files aside and get those of profile no, if there are any.
static int swap_profile_files(int no)
{
char s[80], t[160];
int i, mode, old;
mode=profile[no].mode;
old=active_profile[mode];
i=0;
while(mode_file(mode,i,s))
  {
  if(old >= 0)
    {
    sprintf(t,"profile_%s_%s",profile[old].id,s);
    }
  else
    {
    sprintf(t,"%s.old",s);
    }
  if(!move_file(s,t))return FALSE;
  i++;
  }
i=0;
while(mode_file(mode,i,s))
  {
  sprintf(t,"profile_%s_%s",profile[no].id,s);
  if(!move_file(t,s))return FALSE;
  i++;
  }
return TRUE;
}

// The sampling speed a parameter file was made for.
static int parfile_speed(const char *name)
{
char line[200];
FILE *file;
int k, n;
file=fopen(name,"r");
if(file == NULL)return 0;
n=(int)strlen(genparm_text[MAX_GENPARM]);
k=0;
while(fgets(line,sizeof(line),file) != NULL)
  {
  if(strncmp(line,genparm_text[MAX_GENPARM],(size_t)n) == 0)
                                              sscanf(&line[n]," [%d]",&k);
  }
fclose(file);
return k;
}

static int new_profile_files(int no, int speed)
{
char s[80];
FILE *file;
int i, n, imax, imin, save_mode, save_speed, ok;
float t1;
save_mode=rx_mode;
save_speed=ui.rx_ad_speed;
rx_mode=profile[no].mode;
ui.rx_ad_speed=speed;
i=0;
while(mode_file(rx_mode,i,s))
  {
  remove(s);
  i++;
  }
for(i=0; i<MAX_GENPARM; i++)genparm[i]=genparm_default[rx_mode][i];
genparm[SECOND_FFT_ENABLE]=profile[no].second_fft;
genparm[AFC_ENABLE]=profile[no].afc;
// The default bandwidth reduction is for 96 kHz I/Q.
t1=96000;
if( (ui.rx_input_mode&IQ_DATA) == 0 &&
                       ui.rx_addev_no != DISABLED_DEVICE_CODE)t1*=2;
t1=(float)speed/t1;
n=0;
while(t1 > 1.5F)
  {
  t1*=0.5F;
  n++;
  }
while(t1 < 0.7F)
  {
  t1*=2;
  n--;
  }
// The digital profile has a wider filter.
if(profile[no].digital)n--;
genparm[MIX1_BANDWIDTH_REDUCTION_N]+=n;
// The transforms become very small at a low speed. Use a better resolution.
if(speed < 24000 && genparm[FIRST_FFT_BANDWIDTH] > 1000)
            genparm[FIRST_FFT_BANDWIDTH]=rx_mode == MODE_HSMS ? 4000 : 1000;
// Some limits depend on the size of the transforms.
get_wideband_sizes();
i=(fft1_n-4)&0xfffe;
if(genparm[FIRST_BCKFFT_ATT_N] > i)genparm[FIRST_BCKFFT_ATT_N]=i;
if(genparm[SECOND_FFT_ENABLE] != 0 && genparm[SECOND_FFT_ATT_N] > fft2_n-2)
                                      genparm[SECOND_FFT_ATT_N]=fft2_n-2;
fix_limits(&imax,&imin,MIX1_BANDWIDTH_REDUCTION_N);
if(genparm[MIX1_BANDWIDTH_REDUCTION_N] > imax)
                           genparm[MIX1_BANDWIDTH_REDUCTION_N]=imax;
if(genparm[MIX1_BANDWIDTH_REDUCTION_N] < imin)
                           genparm[MIX1_BANDWIDTH_REDUCTION_N]=imin;
if(ui.rx_max_da_speed > 0)
  {
  if(genparm[DA_OUTPUT_SPEED] < ui.rx_min_da_speed)
                            genparm[DA_OUTPUT_SPEED]=ui.rx_min_da_speed;
  if(genparm[DA_OUTPUT_SPEED] > ui.rx_max_da_speed)
                            genparm[DA_OUTPUT_SPEED]=ui.rx_max_da_speed;
  }
genparm[MAX_GENPARM]=speed;
genparm[MAX_GENPARM+1]=GENPARM_VERNR;
ok=FALSE;
file=fopen(rxpar_filenames[rx_mode],"w");
if(file != NULL)
  {
  for(i=0; i<MAX_GENPARM+2; i++)
                     fprintf(file,"%s [%d]\n",genparm_text[i],genparm[i]);
  parfile_end(file);
  ok=TRUE;
  }
sprintf(s,"%s_nf",rxpar_filenames[rx_mode]);
file=fopen(s,"w");
if(file != NULL)
  {
  fprintf(file,"Noise filter [%d]\nDigital modes [%d]\nSound level set [%d]\n",
                   profile[no].filter,profile[no].digital,1-profile[no].digital);
  fclose(file);
  }
rx_mode=save_mode;
ui.rx_ad_speed=save_speed;
return ok;
}

// A parameter file that was made for a fast receiver gives a very coarse
// spectrum with the sound of a radio.
static int parfile_too_coarse(const char *name)
{
char line[200];
FILE *file;
int k, n;
if(ui.rx_ad_speed <= 0 || ui.rx_ad_speed >= 24000)return FALSE;
file=fopen(name,"r");
if(file == NULL)return FALSE;
n=(int)strlen(genparm_text[FIRST_FFT_BANDWIDTH]);
k=0;
if(fgets(line,sizeof(line),file) != NULL &&
   strncmp(line,genparm_text[FIRST_FFT_BANDWIDTH],(size_t)n) == 0)
                                              sscanf(&line[n]," [%d]",&k);
fclose(file);
return k > 4000;
}

// Make profile no the one in use for its receive mode.
static int use_profile(int no, char *msg)
{
int mode, speed, old_speed;
mode=profile[no].mode;
// Recordings tell their speed when they are played. Most are 96 kHz.
speed=ui.rx_ad_speed > 0 ? ui.rx_ad_speed : 96000;
if(active_profile[mode] != no)
  {
  if(!swap_profile_files(no))
    {
    strcpy(msg,"Could not move the settings files. Is the folder read-only?");
    return FALSE;
    }
  active_profile[mode]=no;
  }
old_speed=parfile_speed(rxpar_filenames[mode]);
if(old_speed == 0 || parfile_too_coarse(rxpar_filenames[mode]) ||
         (ui.rx_ad_speed > 0 && abs(old_speed-speed) > 0.0002*speed))
  {
  if(!new_profile_files(no,speed))
    {
    sprintf(msg,"Could not write %s.",rxpar_filenames[mode]);
    return FALSE;
    }
  }
save_active_profiles();
sprintf(msg,"%s is ready. Start it with %c in the main menu.%s",
   profile[no].name,'A'+mode,
   strcmp(profile[no].id,"map65") == 0 ? " Use N and T for the network." : "");
return TRUE;
}

static int input_ready(void)
{
return ui.rx_addev_no != UNDEFINED_DEVICE_CODE && ui.rx_ad_speed > 0;
}

// Returns the receive mode of the profile the user selects or -1.
static int profile_page(char *msg)
{
static char num[MAX_PROFILE][2];
char note[MAX_PROFILE][160];
int i, y, w, n;
load_active_profiles();
clear_screen();
modern_page("What do you want to receive?",
                "click or press the key, Enter to go back");
y=4*text_height;
w=screen_width-4*text_width;
for(i=0; i<MAX_PROFILE; i++)
  {
  sprintf(note[i],"%s%s",profile[i].note,
     active_profile[profile[i].mode] == i ? "   (in use)" : "");
  num[i][0]=profile_key[i];
  num[i][1]=0;
  y=modern_item(profile_key[i],2*text_width,y,w,1,num[i],profile[i].name,
                                                                  note[i]);
  }
y+=text_height/2;
modern_item(10,2*text_width,y,w,5,"Enter","Back",NULL);
y+=3*text_height;
modern_write_at(2*text_width,y,8,
   "Each profile keeps its own settings, noise filter and frequency.");
y+=text_height;
modern_write_at(2*text_width,y,8,
   "Calibrate the receiver later for the best result: C after leaving a mode.");
modern_page_wait();
if(kill_all_flag)return -1;
n=lir_inkey;
lir_inkey=0;
if(n >= 'a' && n <= 'z')n+='A'-'a';
for(i=0; i<MAX_PROFILE; i++)
  {
  if(n == profile_key[i])
    {
    if(use_profile(i,msg))return profile[i].mode;
    return -1;
    }
  }
return -1;
}

// A receive mode was selected directly in the menu. Make sure that its files
// fit the receiver so the original parameter screens are not needed.
void modern_prepare_mode(int mode)
{
char msg[200];
int i, old_speed;
if(mode < 0 || mode > MODE_QRSS || diskread_flag >= 2 ||
   ui.rx_ad_speed <= 0 || (ui.network_flag&NET_RX_INPUT) != 0)return;
load_active_profiles();
old_speed=parfile_speed(rxpar_filenames[mode]);
if(old_speed != 0 && !parfile_too_coarse(rxpar_filenames[mode]) &&
         abs(old_speed-ui.rx_ad_speed) <= 0.0002*ui.rx_ad_speed)return;
i=active_profile[mode];
if(i < 0)
  {
  i=0;
  while(i < MAX_PROFILE && profile[i].mode != mode)i++;
  if(i == MAX_PROFILE)return;
  }
use_profile(i,msg);
}

// P in the main menu. Returns the receive mode to start or -1.
int modern_choose_profile(void)
{
char msg[200];
int mode, y;
msg[0]=0;
mode=-1;
if(ui.rx_addev_no != UNDEFINED_DEVICE_CODE)mode=profile_page(msg);
if(kill_all_flag)return -1;
if(ui.rx_addev_no == UNDEFINED_DEVICE_CODE)strcpy(msg,
     "Choose the receiver first, with Q or U. The settings depend on it.");
if(mode >= 0 && ui.rx_addev_no != DISABLED_DEVICE_CODE)return mode;
if(msg[0] == 0)return -1;
// Recordings are started from the menu.
if(mode >= 0)sprintf(msg,
     "Ready. Play the recording, then choose %c for the mode.",'A'+mode);
clear_screen();
modern_page("Profiles","");
y=4*text_height;
modern_write_at(2*text_width,y,15,msg);
modern_item(10,2*text_width,y+3*text_height,40*text_width,5,"Enter","Continue",
                                                                       NULL);
modern_page_wait();
lir_inkey=0;
return -1;
}

// ********************  setup wizard  *****************************

static int save_userint(void)
{
FILE *file;
int i;
int *uiparm;
uiparm=(int*)(&ui);
file=fopen(userint_filename,"w");
if(file == NULL)return FALSE;
ui.check=UI_VERNR;
for(i=0; i<MAX_UIPARM; i++)
                     fprintf(file,"%s [%d]\n",uiparm_text[i],uiparm[i]);
parfile_end(file);
uiparm_change_flag=FALSE;
return TRUE;
}

int modern_start_mode=-1;

#if(OSNUM == OSNUM_WINDOWS)
#define MAX_SOUND 20
static const char sound_key[MAX_SOUND+1]="123456789ABCDEFGHIJK";

static const char *sound_error(int err)
{
switch(err)
  {
  case 2:
  return "The device is not connected. Choose another one.";

  case 4:
  return "Another program uses this device. Close it and try again.";

  case 32:
  return "The device does not support the format. Choose another one.";
  }
return "Windows can not open this device. Choose another one.";
}

// List the soundcards. Returns the number of the device, -1 for back and -2
// for no sound.
static int sound_page(int output, const char *msg)
{
static char names[MAX_SOUND][40], num[MAX_SOUND][2];
int i, n, y, w, key;
n=modern_sound_devices(output,names,MAX_SOUND);
clear_screen();
modern_page(output ? "Where should the sound come out?" :
                     "Where does the radio come in?",
                     "click or press the key, Enter to go back");
y=4*text_height;
w=screen_width-4*text_width;
if(n == 0)
  {
  modern_write_at(2*text_width,y,14,output ?
         "Windows reports no sound output." :
         "Windows reports no sound input. Connect the radio and come back.");
  y+=2*text_height;
  }
for(i=0; i<n; i++)
  {
  num[i][0]=sound_key[i];
  num[i][1]=0;
  y=modern_item(sound_key[i],2*text_width,y,w,1,num[i],names[i],
         strstr(names[i],"USB Audio CODEC") != NULL ?
                                       "the USB sound of most radios" : "");
  }
if(output)
  {
  y+=text_height/2;
  y=modern_item('Z',2*text_width,y,w,1,"Z","No sound","only the graphs");
  }
y+=text_height/2;
y=modern_item(10,2*text_width,y,w,5,"Enter","Back",NULL);
y+=text_height;
if(msg[0] != 0)modern_write_at(2*text_width,y,12,msg);
y+=2*text_height;
if(output)
  {
  modern_write_at(2*text_width,y,8,
    "Choose the loudspeaker or headphones of the computer, not the radio.");
  y+=text_height;
  modern_write_at(2*text_width,y,8,
    "For WSJT-X, choose the input side of a virtual audio cable.");
  }
else
  {
  modern_write_at(2*text_width,y,8,
    "Radio on a USB cable: usually named USB Audio CODEC.");
  y+=text_height;
  modern_write_at(2*text_width,y,8,
    "Loudspeaker of the radio: the microphone or line input.");
  }
modern_page_wait();
if(kill_all_flag)return -1;
key=lir_inkey;
lir_inkey=0;
if(key >= 'a' && key <= 'z')key+='A'-'a';
if(output && key == 'Z')return -2;
for(i=0; i<n; i++)if(key == sound_key[i])return i;
return -1;
}

static int output_page(void)
{
int i, err;
const char *msg;
msg="";
again:;
i=sound_page(TRUE,msg);
if(kill_all_flag || i == -1)return FALSE;
if(i == -2)
  {
  ui.rx_dadev_no=DISABLED_DEVICE_CODE;
  ui.rx_max_da_bytes=2;
  ui.rx_max_da_channels=2;
  ui.rx_min_da_bytes=1;
  ui.rx_min_da_channels=1;
  ui.rx_min_da_speed=5000;
  ui.rx_max_da_speed=1000000;
  }
else
  {
  err=modern_use_sound_output(i);
  if(err != 0)
    {
    msg=sound_error(err);
    goto again;
    }
  }
save_uiparm();
uiparm_change_flag=TRUE;
return TRUE;
}

static int input_page(void)
{
int i, err;
const char *msg;
msg="";
again:;
i=sound_page(FALSE,msg);
if(kill_all_flag || i < 0)return FALSE;
// The sound of a radio is not wider than 6 kHz.
err=modern_use_sound_input(i,12000);
if(err != 0)
  {
  msg=sound_error(err);
  goto again;
  }
save_uiparm();
uiparm_change_flag=TRUE;
return TRUE;
}
#endif

static void sdr_page(void)
{
int y;
clear_screen();
modern_page("Receiver and sound","what happens on the next screen");
y=4*text_height;
modern_write_at(2*text_width,y,15,"1.  Choose A, then your receiver in the list.");
y+=3*text_height/2;
modern_write_at(2*text_width,y,15,
         "2.  Answer the questions about sampling rate and gain.");
y+=3*text_height/2;
modern_write_at(2*text_width,y,15,
         "3.  Choose B for the loudspeaker, or Z if you want no sound.");
y+=3*text_height/2;
modern_write_at(2*text_width,y,15,"4.  Choose X to come back here.");
y+=2*text_height;
modern_write_at(2*text_width,y,8,
         "Lines that start with a letter can be clicked with the mouse.");
y+=2*text_height;
modern_item(10,2*text_width,y,40*text_width,5,"Enter","Continue",NULL);
modern_page_wait();
if(kill_all_flag)return;
clear_screen();
sys_func(THRFLAG_SET_RX_IO);
if(kill_all_flag)return;
verify_network(FALSE);
save_uiparm();
uiparm_change_flag=TRUE;
}

// Returns TRUE when both input and output are chosen.
static int hardware_page(void)
{
#if(OSNUM == OSNUM_WINDOWS)
int y, w;
clear_screen();
modern_page("What is connected to the computer?",
                         "click or press the key, Enter to go back");
y=4*text_height;
w=screen_width-4*text_width;
y=modern_item('1',2*text_width,y,w,1,"1","An ordinary radio, by its sound",
                    "IC-705, FT-991, TS-590: USB cable or loudspeaker output");
y=modern_item('2',2*text_width,y,w,1,"2","An SDR receiver",
                    "RTL-SDR, Airspy, SDRplay, Perseus, network, I/Q on a soundcard");
y=modern_item('3',2*text_width,y,w,1,"3","Nothing, I only play recordings","");
y+=text_height/2;
modern_item(10,2*text_width,y,w,5,"Enter","Back",NULL);
modern_page_wait();
if(kill_all_flag)return FALSE;
switch(lir_inkey)
  {
  case '1':
  if(!input_page())return FALSE;
  return output_page();

  case '2':
  sdr_page();
  return FALSE;

  case '3':
  ui.rx_addev_no=DISABLED_DEVICE_CODE;
  ui.rx_ad_speed=0;
  ui.network_flag&=~NET_RX_INPUT;
  save_uiparm();
  output_page();
  return FALSE;
  }
return FALSE;
#else
sdr_page();
return FALSE;
#endif
}

// U in the main menu. Returns FALSE when the original screen should be used.
int modern_choose_hardware(void)
{
#if(OSNUM == OSNUM_WINDOWS)
modern_setup_wizard();
return TRUE;
#else
return FALSE;
#endif
}

void modern_setup_wizard(void)
{
static const int size[5]={100,90,80,65,50};
static const char *level[3]={"Newcomer, only the most important settings",
                  "Normal","Expert, all settings"};
char source[256], input[320], output[80], window[80], profiles[200], msg[200];
#if(OSNUM == OSNUM_WINDOWS)
static char sound[MAX_SOUND][40];
#endif
int i, y, w, n;
msg[0]=0;
lir_set_title("Setup");
redraw:;
clear_screen();
modern_page("Setup","click or press a key, Enter when you are ready");
display_rx_input_source(source);
if(input_ready())
  {
  sprintf(input,"%s, %d Hz",source,ui.rx_ad_speed);
  }
else
  {
  strcpy(input,ui.rx_addev_no == DISABLED_DEVICE_CODE ?
                          "recordings only" : "TO DO: choose your receiver");
  }
switch(ui.rx_dadev_no)
  {
  case UNDEFINED_DEVICE_CODE:
  strcpy(output,"TO DO: choose the loudspeaker, or no sound");
  break;

  case DISABLED_DEVICE_CODE:
  strcpy(output,"no sound");
  break;

  default:
  sprintf(output,"device %d",ui.rx_dadev_no);
#if(OSNUM == OSNUM_WINDOWS)
  n=modern_sound_devices(TRUE,sound,MAX_SOUND);
  if((ui.use_alsa&PORTAUDIO_RX_OUT) == 0 && ui.rx_dadev_no >= 0 &&
               ui.rx_dadev_no < n)strcpy(output,sound[ui.rx_dadev_no]);
#endif
  }
#if(OSNUM == OSNUM_WINDOWS)
n=modern_sound_devices(FALSE,sound,MAX_SOUND);
if(modern_audio_input() && (ui.use_alsa&PORTAUDIO_RX_IN) == 0 &&
      ui.rx_addev_no < n)sprintf(input,"Radio sound from %s",
                                                   sound[ui.rx_addev_no]);
#endif
profiles[0]=0;
for(i=0; i<=MODE_QRSS; i++)
  {
  if(file_exists(rxpar_filenames[i]))
    {
    if(profiles[0] != 0)strcat(profiles,", ");
    strcat(profiles,rxmodes[i]);
    }
  }
if(profiles[0] == 0)strcpy(profiles,ui.rx_addev_no == DISABLED_DEVICE_CODE ?
   "chosen when you play a recording" : "TO DO: choose what to receive");
if(ui.screen_width_factor > 0)
  {
  sprintf(window,"%d%% of the screen, used at the next start",
                                                 ui.screen_width_factor);
  }
else
  {
  sprintf(window,"%d x %d pixels, used at the next start",
                      -ui.screen_width_factor,-ui.screen_height_factor);
  }
y=4*text_height;
w=screen_width-4*text_width;
y=modern_item('1',2*text_width,y,w,1,"1","Receiver input",input);
#if(OSNUM == OSNUM_WINDOWS)
y=modern_item('2',2*text_width,y,w,1,"2","Sound output",output);
#else
y=modern_item('2',2*text_width,y,w,1,"2","Sound output",output);
#endif
y=modern_item('3',2*text_width,y,w,1,"3","Profile",profiles);
y+=text_height/2;
i=ui.operator_skil-OPERATOR_SKIL_NEWCOMER;
if(i < 0 || i > 2)i=1;
y=modern_item('4',2*text_width,y,w,1,"4","Experience",level[i]);
y=modern_item('5',2*text_width,y,w,1,"5","Window size",window);
y=modern_item('6',2*text_width,y,w,1,"6","Appearance","colours, text size");
y+=text_height/2;
y=modern_item(10,2*text_width,y,w,5,"Enter","Save and go to the main menu",
                                                                    NULL);
y+=text_height;
if(msg[0] == 0 && ui.rx_addev_no == UNDEFINED_DEVICE_CODE)strcpy(msg,
 "Start with 1. The spectrum and waterfall open when you have chosen a profile.");
if(msg[0] != 0)modern_write_at(2*text_width,y,14,msg);
modern_page_wait();
if(kill_all_flag)return;
msg[0]=0;
switch(lir_inkey)
  {
  case '1':
  if(!hardware_page())
    {
    if(kill_all_flag)return;
    break;
    }
  goto choose_profile;

  case '2':
#if(OSNUM == OSNUM_WINDOWS)
  output_page();
#else
  sdr_page();
#endif
  if(kill_all_flag)return;
  break;

  case '3':
  if(ui.rx_ad_speed <= 0 && ui.rx_addev_no != DISABLED_DEVICE_CODE)
    {
    strcpy(msg,"Choose the receiver input first. The settings depend on it.");
    break;
    }
choose_profile:;
  i=profile_page(msg);
  if(kill_all_flag)return;
  if(i >= 0 && input_ready() && ui.rx_dadev_no != UNDEFINED_DEVICE_CODE)
    {
// Everything is there, start to receive.
    modern_start_mode=i;
    goto save_and_leave;
    }
  break;

  case '4':
  ui.operator_skil++;
  if(ui.operator_skil > OPERATOR_SKIL_EXPERT)
                                  ui.operator_skil=OPERATOR_SKIL_NEWCOMER;
  break;

  case '5':
  n=0;
  while(n < 5 && size[n] != ui.screen_width_factor)n++;
  n++;
  if(n >= 5)n=0;
  ui.screen_width_factor=size[n];
  ui.screen_height_factor=size[n];
  break;

  case '6':
  modern_appearance_menu();
  if(kill_all_flag)return;
  break;

  case 10:
  case 13:
  case 'X':
  case 'x':
  case X_ESC_SYM:
save_and_leave:;
  save_uiparm();
  if(save_userint())
    {
    modern_first_run=FALSE;
    lir_inkey=0;
    return;
    }
  modern_start_mode=-1;
  sprintf(msg,"Could not write %s in the current folder.",userint_filename);
  break;
  }
save_uiparm();
uiparm_change_flag=TRUE;
goto redraw;
}
