// Simple choice of soundcards for Windows. Part of Linrad 2026, MIT license.
// Included by wsetad.c.
//
// For sound from a radio Windows may well convert the sampling speed, so
// none of the questions needed for an SDR on a soundcard are asked.

int modern_sound_devices(int output, char names[][40], int max)
{
WAVEINCAPSA wic;
WAVEOUTCAPSA woc;
unsigned int i, n;
n=output ? waveOutGetNumDevs() : waveInGetNumDevs();
if(n > (unsigned int)max)n=(unsigned int)max;
for(i=0; i<n; i++)
  {
  strcpy(names[i],"(not available)");
  if(output)
    {
    if(waveOutGetDevCapsA(i,&woc,sizeof(woc)) == MMSYSERR_NOERROR)
                                       strncpy(names[i],woc.szPname,39);
    }
  else
    {
    if(waveInGetDevCapsA(i,&wic,sizeof(wic)) == MMSYSERR_NOERROR)
                                       strncpy(names[i],wic.szPname,39);
    }
  names[i][39]=0;
  }
return (int)n;
}

// Returns zero or the reason why the device can not be used.
int modern_use_sound_input(int dev, int speed)
{
WAVEFORMATEX wf;
HWAVEIN h;
MMRESULT err;
memset(&wf,0,sizeof(wf));
wf.wFormatTag=WAVE_FORMAT_PCM;
wf.nChannels=1;
wf.nSamplesPerSec=(DWORD)speed;
wf.wBitsPerSample=16;
wf.nBlockAlign=2;
wf.nAvgBytesPerSec=(DWORD)(2*speed);
h=NULL;
err=waveInOpen(&h,(UINT)dev,&wf,0,0,CALLBACK_NULL);
if(err != MMSYSERR_NOERROR)return (int)err;
waveInClose(h);
ui.use_alsa&=~(PORTAUDIO_RX_IN+RXAD_USE_EXTENSIBLE);
ui.use_extio=0;
ui.network_flag&=~NET_RX_INPUT;
ui.rx_addev_no=dev;
ui.rx_ad_speed=speed;
ui.rx_input_mode=0;
ui.rx_rf_channels=1;
ui.rx_ad_channels=1;
ui.sample_shift=0;
ui.rx_soundcard_radio=RX_SOUNDCARD_RADIO_UNDEFINED;
ui.tx_addev_no=UNDEFINED_DEVICE_CODE;
ui.tx_dadev_no=UNDEFINED_DEVICE_CODE;
ui.tx_enable=0;
return 0;
}

int modern_use_sound_output(int dev)
{
WAVEFORMATEX wf;
HWAVEOUT h;
MMRESULT err;
memset(&wf,0,sizeof(wf));
wf.wFormatTag=WAVE_FORMAT_PCM;
wf.nChannels=2;
wf.nSamplesPerSec=48000;
wf.wBitsPerSample=16;
wf.nBlockAlign=4;
wf.nAvgBytesPerSec=4*48000;
h=NULL;
err=waveOutOpen(&h,(UINT)dev,&wf,0,0,CALLBACK_NULL);
if(err != MMSYSERR_NOERROR)return (int)err;
waveOutClose(h);
ui.use_alsa&=~PORTAUDIO_RX_OUT;
ui.rx_dadev_no=dev;
ui.rx_max_da_channels=2;
ui.rx_min_da_channels=1;
ui.rx_max_da_bytes=2;
ui.rx_min_da_bytes=1;
ui.rx_min_da_speed=8000;
ui.rx_max_da_speed=96000;
return 0;
}
