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
const char *name;
const char *note;
int mode;
int second_fft;
int afc;
}MODERN_PROFILE;
#define MAX_PROFILE 9
// Only the second FFT and AFC differ from the original values for each mode.
static const MODERN_PROFILE profile[MAX_PROFILE]={
{"EME and weak CW","noise blanker, frequency tracking",MODE_WCW,1,1},
{"Weak CW, simple","one FFT, less CPU load",MODE_WCW,0,1},
{"Source for MAP65","noise blanker on, then set up the network",MODE_WCW,1,0},
{"CW contest and DX","noise blanker",MODE_NCW,1,0},
{"SSB contest and DX","noise blanker",MODE_SSB,1,0},
{"Beacons and drifting carriers","no tracking, wide view",MODE_NCW,0,0},
{"Meteor scatter CW","high speed",MODE_HSMS,0,0},
{"FM","",MODE_FM,0,0},
{"AM broadcast","",MODE_AM,0,0}};

static int file_exists(const char *name)
{
FILE *f;
f=fopen(name,"r");
if(f == NULL)return FALSE;
fclose(f);
return TRUE;
}

static int write_profile(int no, char *msg)
{
char bak[80];
FILE *file;
int i, n, imax, imin, save_mode;
float t1;
save_mode=rx_mode;
rx_mode=profile[no].mode;
for(i=0; i<MAX_GENPARM; i++)genparm[i]=genparm_default[rx_mode][i];
genparm[SECOND_FFT_ENABLE]=profile[no].second_fft;
genparm[AFC_ENABLE]=profile[no].afc;
// The default bandwidth reduction is for 96 kHz I/Q.
t1=96000;
if( (ui.rx_input_mode&IQ_DATA) == 0)t1*=2;
t1=(float)ui.rx_ad_speed/t1;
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
genparm[MIX1_BANDWIDTH_REDUCTION_N]+=n;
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
genparm[MAX_GENPARM]=ui.rx_ad_speed;
genparm[MAX_GENPARM+1]=GENPARM_VERNR;
sprintf(bak,"%s.old",rxpar_filenames[rx_mode]);
if(file_exists(rxpar_filenames[rx_mode]))
  {
  remove(bak);
  if(rename(rxpar_filenames[rx_mode],bak) != 0)
    {
    sprintf(msg,"Could not rename %s. Nothing changed.",
                                              rxpar_filenames[rx_mode]);
    rx_mode=save_mode;
    return FALSE;
    }
  }
file=fopen(rxpar_filenames[rx_mode],"w");
if(file == NULL)
  {
  sprintf(msg,"Could not write %s.",rxpar_filenames[rx_mode]);
  rename(bak,rxpar_filenames[rx_mode]);
  rx_mode=save_mode;
  return FALSE;
  }
for(i=0; i<MAX_GENPARM+2; i++)
                     fprintf(file,"%s [%d]\n",genparm_text[i],genparm[i]);
parfile_end(file);
sprintf(msg,"Ready. Start it with %c in the main menu.%s",'A'+rx_mode,
   no == 2 ? " Use N and T for the network." : "");
rx_mode=save_mode;
return TRUE;
}

static int input_ready(void)
{
return ui.rx_addev_no != UNDEFINED_DEVICE_CODE && ui.rx_ad_speed > 0;
}

static void profile_page(char *msg)
{
static const char *num[MAX_PROFILE]={"1","2","3","4","5","6","7","8","9"};
char note[MAX_PROFILE][120];
int i, y, w, n;
clear_screen();
modern_page("What do you want to receive?",
                "click or press a number, Enter to go back");
y=4*text_height;
w=screen_width-4*text_width;
for(i=0; i<MAX_PROFILE; i++)
  {
  sprintf(note[i],"%s%s",profile[i].note,
     file_exists(rxpar_filenames[profile[i].mode]) ?
     "   (replaces your settings for this mode)" : "");
  y=modern_item('1'+i,2*text_width,y,w,1,num[i],profile[i].name,note[i]);
  }
y+=text_height/2;
modern_item(10,2*text_width,y,w,5,"Enter","Back",NULL);
y+=3*text_height;
modern_write_at(2*text_width,y,8,
   "A settings file that is replaced is kept with .old added to its name.");
y+=text_height;
modern_write_at(2*text_width,y,8,
   "Calibrate the receiver later for the best result: C after leaving a mode.");
modern_page_wait();
if(kill_all_flag)return;
n=lir_inkey-'1';
if(n >= 0 && n < MAX_PROFILE)write_profile(n,msg);
lir_inkey=0;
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

static void hardware_page(void)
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
y+=text_height;
modern_write_at(2*text_width,y,8,
         "To play recordings only: A, then Z (Disable), then Z for no sound.");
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

void modern_setup_wizard(void)
{
static const int size[5]={100,90,80,65,50};
static const char *level[3]={"Newcomer, only the most important settings",
                  "Normal","Expert, all settings"};
char source[256], input[320], output[80], window[80], profiles[200], msg[200];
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
  }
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
y=modern_item('1',2*text_width,y,w,1,"1","Sound output",output);
y=modern_item('2',2*text_width,y,w,1,"2","Operating modes",profiles);
y+=text_height/2;
i=ui.operator_skil-OPERATOR_SKIL_NEWCOMER;
if(i < 0 || i > 2)i=1;
y=modern_item('3',2*text_width,y,w,1,"3","Experience",level[i]);
y=modern_item('4',2*text_width,y,w,1,"4","Window size",window);
y=modern_item('5',2*text_width,y,w,1,"5","Appearance","colours, text size");
y+=text_height/2;
y=modern_item(10,2*text_width,y,w,5,"Enter","Save and go to the main menu",
                                                                    NULL);
y+=text_height;
if(msg[0] != 0)modern_write_at(2*text_width,y,14,msg);
modern_page_wait();
if(kill_all_flag)return;
msg[0]=0;
switch(lir_inkey)
  {
  case '1':
  hardware_page();
  if(kill_all_flag)return;
  break;

  case '2':
  if(ui.rx_ad_speed <= 0)
    {
    strcpy(msg,ui.rx_addev_no == DISABLED_DEVICE_CODE ?
          "Recordings get their settings the first time you play them." :
          "Choose the receiver input first. The settings depend on it.");
    break;
    }
  profile_page(msg);
  if(kill_all_flag)return;
  break;

  case '3':
  ui.operator_skil++;
  if(ui.operator_skil > OPERATOR_SKIL_EXPERT)
                                  ui.operator_skil=OPERATOR_SKIL_NEWCOMER;
  break;

  case '4':
  n=0;
  while(n < 5 && size[n] != ui.screen_width_factor)n++;
  n++;
  if(n >= 5)n=0;
  ui.screen_width_factor=size[n];
  ui.screen_height_factor=size[n];
  break;

  case '5':
  modern_appearance_menu();
  if(kill_all_flag)return;
  break;

  case 10:
  case 13:
  case 'X':
  case 'x':
  case X_ESC_SYM:
  save_uiparm();
  if(save_userint())
    {
    modern_first_run=FALSE;
    lir_inkey=0;
    return;
    }
  sprintf(msg,"Could not write %s in the current folder.",userint_filename);
  break;
  }
save_uiparm();
uiparm_change_flag=TRUE;
goto redraw;
}
