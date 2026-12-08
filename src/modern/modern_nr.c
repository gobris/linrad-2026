// Noise filter for the loudspeaker. Part of Linrad 2026, MIT license.
//
// The filter works on the sound only, after the point where Linrad sends
// the baseband to the network. The FFTs, the noise blanker and everything
// that is sent to MAP65 or other programs do not pass through here. When the
// filter is off the samples are not touched at all.
//
// Three independent parts:
//
// Pulses   Switch mode power supplies, LED lamps and dimmers are often
//          noisy only during a part of each half period of the mains. The
//          average noise level is measured over the half period, 100 or
//          120 times per second, and the gain is reduced where the noise is
//          stronger. The exact mains frequency is tracked.
// Carriers Steady tones, as from switching frequencies, are lowered to the
//          level of the noise around them. Not for CW.
// Hiss     The noise floor is followed at each frequency and frequencies
//          where nothing stands out from it are attenuated.
//
// This file has no Linrad dependencies so it can be tested separately.

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define NR_MAXN 8192
#define NR_FOLD 32
#define NR_MINWIN 8
#define NR_PI 3.14159265358979

typedef struct {
int pulses;        // 0=off, 1=normal, 2=strong
int carriers;      // 0=off, 1=on
float hiss_db;     // 0=off, otherwise largest attenuation in dB
int cw;            // longer time constants
}NR_CONFIG;

typedef struct {
double step;       // periods per sample
double nominal;
double phase;
double re, im;     // the modulation at the repetition frequency
double old_angle;
int have_angle;
float level[NR_FOLD];
float gain[NR_FOLD];
float depth;       // dB
}NR_MAINS;

typedef struct {
int n, hop, pos, fill;
double rate;
NR_CONFIG cfg;
NR_MAINS mains[2];
int use;           // which of mains[]
int count;         // samples to next update of the mains gain
float fast, mean;
float in[2][2*NR_MAXN];
float out[2][2*NR_MAXN];
float win[NR_MAXN];
float tcos[NR_MAXN/2], tsin[NR_MAXN/2];
float fx[2][2*NR_MAXN];
float pwr[NR_MAXN];
float smooth[NR_MAXN];
float minnow[NR_MAXN];
float minwin[NR_MINWIN][NR_MAXN];
float noise[NR_MAXN];
float level[NR_MAXN];
float slow[NR_MAXN];
float var[NR_MAXN];
float base[NR_MAXN];
float oldclean[NR_MAXN];
float gain[NR_MAXN];
float cut[NR_MAXN];
unsigned char tone[NR_MAXN];
int win_frames, frame, win_no;
long frames;
}NR_STATE;

// Carriers are removed in a first step because they would hide the pulses.
static NR_STATE *nr_step[2]={NULL,NULL};
static NR_STATE *nr=NULL;

// Forward transform for sign=1, inverse without scaling for sign=-1.
static void nr_fft(float *z, int n, int sign)
{
int i, j, k, m, step;
float tr, ti, wr, wi;
j=0;
for(i=1; i<n; i++)
  {
  k=n>>1;
  while(j & k)
    {
    j^=k;
    k>>=1;
    }
  j|=k;
  if(i < j)
    {
    tr=z[2*i];
    ti=z[2*i+1];
    z[2*i]=z[2*j];
    z[2*i+1]=z[2*j+1];
    z[2*j]=tr;
    z[2*j+1]=ti;
    }
  }
for(m=1; m<n; m<<=1)
  {
  step=n/(2*m);
  for(k=0; k<m; k++)
    {
    wr=nr->tcos[k*step];
    wi=-(float)sign*nr->tsin[k*step];
    for(i=k; i<n; i+=2*m)
      {
      j=i+m;
      tr=wr*z[2*j]-wi*z[2*j+1];
      ti=wr*z[2*j+1]+wi*z[2*j];
      z[2*j]=z[2*i]-tr;
      z[2*j+1]=z[2*i+1]-ti;
      z[2*i]+=tr;
      z[2*i+1]+=ti;
      }
    }
  }
}

static void nr_start(double rate, const NR_CONFIG *cfg)
{
int i;
double t;
memset(nr,0,sizeof(NR_STATE));
nr->rate=rate;
nr->cfg=*cfg;
// Frames of 35 to 70 ms, twice as long for CW.
t=cfg->cw ? 0.07 : 0.035;
nr->n=64;
while(nr->n < t*rate && nr->n < NR_MAXN)nr->n*=2;
nr->hop=nr->n/2;
for(i=0; i<nr->n; i++)
  {
// The window is used twice, before and after the filter.
  nr->win[i]=(float)sin(NR_PI*(i+0.5)/nr->n);
  nr->gain[i]=1;
  nr->cut[i]=1;
  }
for(i=0; i<nr->n/2; i++)
  {
  nr->tcos[i]=(float)cos(2*NR_PI*i/nr->n);
  nr->tsin[i]=(float)sin(2*NR_PI*i/nr->n);
  }
// The minimum is searched over 1.5 seconds, 4 seconds for CW.
t=(cfg->cw ? 4.0 : 1.5)*rate/nr->hop;
nr->win_frames=(int)(t/NR_MINWIN)+1;
for(i=0; i<2; i++)
  {
  nr->mains[i].nominal=(i == 0 ? 100.0 : 120.0)/rate;
  nr->mains[i].step=nr->mains[i].nominal;
  }
for(i=0; i<NR_FOLD; i++)
  {
  nr->mains[0].gain[i]=1;
  nr->mains[1].gain[i]=1;
  }
}

static int nr_cmp(const void *a, const void *b)
{
float x, y;
x=*(const float*)a;
y=*(const float*)b;
return (x > y)-(x < y);
}

// Once every quarter of a second. Follow the mains frequency and compute
// the gain for each part of the half period.
static void nr_mains_update(NR_MAINS *m)
{
float sm[NR_FOLD], so[NR_FOLD];
double angle, t, limit;
float ref, hi;
int i;
angle=atan2(m->im,m->re);
if(2*sqrt(m->re*m->re+m->im*m->im) < 1.5)
  {
// No clear modulation. Go back to the nominal frequency.
  m->step+=0.1*(m->nominal-m->step);
  }
else if(m->have_angle)
  {
  t=angle-m->old_angle;
  while(t > NR_PI)t-=2*NR_PI;
  while(t < -NR_PI)t+=2*NR_PI;
// The modulation fell behind t radians during a quarter of a second.
  m->step-=0.3*t/(2*NR_PI*0.25*nr->rate);
  limit=0.01*m->nominal;
  if(m->step > m->nominal+limit)m->step=m->nominal+limit;
  if(m->step < m->nominal-limit)m->step=m->nominal-limit;
  }
m->old_angle=angle;
m->have_angle=1;
for(i=0; i<NR_FOLD; i++)
  {
  sm[i]=(m->level[(i+NR_FOLD-1)%NR_FOLD]+2*m->level[i]+
                                     m->level[(i+1)%NR_FOLD])*0.25F;
  so[i]=sm[i];
  }
qsort(so,NR_FOLD,sizeof(float),nr_cmp);
ref=so[NR_FOLD/4];
hi=so[NR_FOLD-2];
m->depth=hi-ref;
for(i=0; i<NR_FOLD; i++)
  {
  t=0;
// Ordinary noise gives differences of one or two dB.
  if(m->depth > 3.0F && sm[i]-ref > 1.5F)t=sm[i]-ref;
  if(nr->cfg.pulses == 2)t*=1.5;
  if(t > 40)t=40;
  m->gain[i]=(float)pow(10.0,-0.05*t);
  }
}

static float nr_pulse_gain(float power)
{
NR_MAINS *m;
float db, k, g, x;
double a, fr;
int i, j, b;
// A leaky average in dB is not disturbed much by the wanted signal.
db=4.342945F*(float)log(power+1e-10F);
k=(float)(1.0/(0.02*nr->rate));
nr->mean+=k*0.02F*(db-nr->mean);
x=(float)(1.0/(0.0007*nr->rate));
if(x > 1)x=1;
nr->fast+=x*(power-nr->fast);
g=1;
for(i=0; i<2; i++)
  {
  m=&nr->mains[i];
  m->phase+=m->step;
  if(m->phase >= 1)m->phase-=1;
  b=(int)(m->phase*NR_FOLD);
  if(b >= NR_FOLD)b=NR_FOLD-1;
// Each part of the half period gets 1/NR_FOLD of the samples.
  x=(float)(NR_FOLD/(1.5*nr->rate));
  if(nr->frames < 60)x*=4;
  m->level[b]+=x*(db-m->level[b]);
  a=2*NR_PI*m->phase;
  x=(float)(1.0/(0.4*nr->rate));
  m->re+=x*((db-nr->mean)*cos(a)-m->re);
  m->im+=x*((db-nr->mean)*sin(a)-m->im);
  if(i == nr->use)
    {
// Interpolate so the gain has no steps.
    fr=m->phase*NR_FOLD-0.5;
    if(fr < 0)fr+=NR_FOLD;
    j=(int)fr;
    fr-=j;
    g=(float)((1-fr)*m->gain[j%NR_FOLD]+fr*m->gain[(j+1)%NR_FOLD]);
    if(g < 1)
      {
// A signal well above the noise should pass unchanged.
      x=4.342945F*(float)log(nr->fast+1e-10F)-m->level[b];
      if(x > 10)
        {
        x=x > 16 ? 1 : (x-10)/6;
        g+=(1-g)*x;
        }
      }
    }
  }
nr->count--;
if(nr->count <= 0)
  {
  nr->count=(int)(0.25*nr->rate);
  nr_mains_update(&nr->mains[0]);
  nr_mains_update(&nr->mains[1]);
  if(nr->mains[1-nr->use].depth > nr->mains[nr->use].depth+1)
                                                      nr->use=1-nr->use;
  }
return g;
}

// The middle value of the points around each point. Computed for every fourth
// point only, the result is smooth.
static void nr_middle(const float *x, float *y, int halfwidth)
{
float s[33];
int i, j, k, n;
n=nr->n;
if(halfwidth < 6)halfwidth=6;
for(i=0; i<n; i+=4)
  {
  for(j=-8; j<=8; j++)s[j+8]=x[(i+2+(j*halfwidth)/8+n)&(n-1)];
  qsort(s,17,sizeof(float),nr_cmp);
  for(k=0; k<4; k++)y[i+k]=s[8];
  }
}

// Find tones that are always there. Their level is steady, unlike speech.
static void nr_find_tones(void)
{
float x, k, db;
int i, j, n, w, hw;
n=nr->n;
x=nr->cfg.cw ? 4.0F : 2.0F;
k=(float)(nr->hop/(x*nr->rate));
if(nr->frames < 1/k)k=1.0F/(float)(nr->frames+1);
for(i=0; i<n; i++)
  {
  db=4.342945F*(float)log(nr->pwr[i]+1e-10F)-nr->slow[i];
  nr->slow[i]+=k*db;
  nr->var[i]+=k*(db*db-nr->var[i]);
  }
if((nr->frames&3) != 0)return;
// The level around each point, the lower part of the range to both sides.
hw=(int)(350.0*n/nr->rate);
nr_middle(nr->slow,nr->base,hw);
for(i=0; i<n; i++)
  {
  x=nr->slow[i]-nr->base[i];
  if(nr->frames*nr->hop < 1.5*nr->rate)
    {
    nr->tone[i]=0;
    }
  else
    {
    if(x > 8 && nr->var[i] < 30)nr->tone[i]=1;
    if(x < 5 || nr->var[i] > 60)nr->tone[i]=0;
    }
  }
for(i=0; i<n; i++)nr->cut[i]=1;
for(i=0; i<n; i++)
  {
  if(nr->tone[i] == 0)continue;
// Include the sides of the tone.
  for(w=-1; w<=1; w+=2)
    {
    for(j=0; j<12; j++)
      {
      hw=(i+w*j+n)&(n-1);
      x=nr->slow[hw]-nr->base[hw];
      if(x < 1.5F)break;
      nr->cut[hw]=(float)pow(10.0,-0.05*(x+3));
      }
    }
  }
}

static void nr_hiss(void)
{
float gmin, p, post, prio, g, floor_db;
int i, j, n;
n=nr->n;
floor_db=nr->cfg.hiss_db;
gmin=(float)pow(10.0,-0.05*floor_db);
for(i=0; i<n; i++)
  {
  p=0.25F*nr->pwr[(i+n-1)&(n-1)]+0.5F*nr->pwr[i]+0.25F*nr->pwr[(i+1)&(n-1)];
  if(nr->frames == 0)
    {
    nr->smooth[i]=p;
    nr->minnow[i]=p;
    for(j=0; j<NR_MINWIN; j++)nr->minwin[j][i]=p;
    }
  nr->smooth[i]+=0.15F*(p-nr->smooth[i]);
  if(nr->smooth[i] < nr->minnow[i])nr->minnow[i]=nr->smooth[i];
  }
nr->frame++;
if(nr->frame >= nr->win_frames)
  {
  nr->frame=0;
  for(i=0; i<n; i++)
    {
    nr->minwin[nr->win_no][i]=nr->minnow[i];
    nr->minnow[i]=nr->smooth[i];
    }
  nr->win_no=(nr->win_no+1)%NR_MINWIN;
  }
for(i=0; i<n; i++)
  {
  p=nr->minnow[i];
  for(j=0; j<NR_MINWIN; j++)if(nr->minwin[j][i] < p)p=nr->minwin[j][i];
// The minimum is below the average.
  nr->noise[i]=1.7F*p+1e-10F;
  }
if(nr->cfg.cw)
  {
// There may be no pause long enough in a Morse signal. The noise is the same
// at the frequencies around it.
  if((nr->frames&3) == 0)nr_middle(nr->noise,nr->level,
                                           (int)(100.0*n/nr->rate));
  for(i=0; i<n; i++)
    {
    if(nr->noise[i] > 1.3F*nr->level[i]+1e-10F)
                                nr->noise[i]=1.3F*nr->level[i]+1e-10F;
    }
  }
for(i=0; i<n; i++)
  {
  post=nr->pwr[i]/nr->noise[i];
  prio=post-1;
  if(prio < 0)prio=0;
  prio=0.96F*nr->oldclean[i]/nr->noise[i]+0.04F*prio;
  g=prio/(1+prio);
  if(g < gmin)g=gmin;
  nr->gain[i]=g;
  nr->oldclean[i]=g*g*nr->pwr[i];
  }
}

static void nr_frame(int channels)
{
int c, i, n;
float g, scale;
n=nr->n;
for(i=0; i<n; i++)nr->pwr[i]=0;
for(c=0; c<channels; c++)
  {
  for(i=0; i<n; i++)
    {
    nr->fx[c][2*i]=nr->in[c][2*i]*nr->win[i];
    nr->fx[c][2*i+1]=nr->in[c][2*i+1]*nr->win[i];
    }
  nr_fft(nr->fx[c],n,1);
// The same gain for both ears keeps the direction.
  for(i=0; i<n; i++)nr->pwr[i]+=nr->fx[c][2*i]*nr->fx[c][2*i]+
                                nr->fx[c][2*i+1]*nr->fx[c][2*i+1];
  }
if(nr->cfg.carriers)
  {
  nr_find_tones();
  for(i=0; i<n; i++)nr->pwr[i]*=nr->cut[i]*nr->cut[i];
  }
if(nr->cfg.hiss_db > 0)nr_hiss();
scale=1.0F/(float)n;
for(c=0; c<channels; c++)
  {
  for(i=0; i<n; i++)
    {
    g=nr->gain[i]*nr->cut[i]*scale;
    nr->fx[c][2*i]*=g;
    nr->fx[c][2*i+1]*=g;
    }
  nr_fft(nr->fx[c],n,-1);
  for(i=0; i<n; i++)
    {
    nr->out[c][2*i]+=nr->fx[c][2*i]*nr->win[i];
    nr->out[c][2*i+1]+=nr->fx[c][2*i+1]*nr->win[i];
    }
  }
nr->frames++;
}

// Linrad is compiled with an option that lets the compiler ignore values
// that are not numbers. Look at the exponent instead.
static int nr_bad(double x)
{
unsigned long long u;
memcpy(&u,&x,sizeof(u));
return ((u>>52)&0x7ff) > 1023+50;
}

static void nr_one_step(double *x, int channels, double rate,
                                                     const NR_CONFIG *cfg)
{
int c, i, h;
float g, p;
if(fabs(nr->rate-rate) > 0.001*rate || nr->cfg.cw != cfg->cw)
  {
  nr_start(rate,cfg);
  }
if(memcmp(&nr->cfg,cfg,sizeof(NR_CONFIG)) != 0)
  {
  nr->cfg=*cfg;
  for(i=0; i<nr->n; i++)
    {
    nr->cut[i]=1;
    nr->gain[i]=1;
    nr->tone[i]=0;
    }
  }
// A value that is not a number would stay in the averages for ever.
p=0;
for(i=0; i<2*channels; i++)
  {
  if(nr_bad(x[i]))x[i]=0;
  p+=(float)(x[i]*x[i]);
  }
g=1;
if(cfg->pulses)g=nr_pulse_gain(p);
h=nr->hop;
for(c=0; c<channels; c++)
  {
  nr->in[c][2*(h+nr->pos)]=g*(float)x[2*c];
  nr->in[c][2*(h+nr->pos)+1]=g*(float)x[2*c+1];
  x[2*c]=nr->out[c][2*nr->pos];
  x[2*c+1]=nr->out[c][2*nr->pos+1];
  }
nr->pos++;
if(nr->pos < h)return;
nr->pos=0;
for(c=0; c<channels; c++)
  {
  memmove(nr->out[c],&nr->out[c][2*h],(size_t)(2*h)*sizeof(float));
  memset(&nr->out[c][2*h],0,(size_t)(2*h)*sizeof(float));
  }
nr_frame(channels);
for(c=0; c<channels; c++)
  {
  memmove(nr->in[c],&nr->in[c][2*h],(size_t)(2*h)*sizeof(float));
  }
}

// Process one sample of one or two complex channels. rate is the number of
// samples per second.
static void nr_sample(double *x, int channels, double rate,
                                                     const NR_CONFIG *cfg)
{
NR_CONFIG c;
int i;
for(i=0; i<2; i++)
  {
  if(nr_step[i] == NULL)
    {
    nr_step[i]=calloc(1,sizeof(NR_STATE));
    if(nr_step[i] == NULL)return;
    nr_step[i]->rate=-1;
    }
  }
memset(&c,0,sizeof(c));
c.cw=cfg->cw;
if(cfg->carriers)
  {
  c.carriers=1;
  nr=nr_step[0];
  nr_one_step(x,channels,rate,&c);
  c.carriers=0;
  }
if(cfg->pulses || cfg->hiss_db > 0)
  {
  c.pulses=cfg->pulses;
  c.hiss_db=cfg->hiss_db;
  nr=nr_step[1];
  nr_one_step(x,channels,rate,&c);
  }
}

// Forget old sound. The next call starts from the beginning.
static void nr_reset(void)
{
int i;
for(i=0; i<2; i++)if(nr_step[i] != NULL)nr_step[i]->rate=-1;
}
