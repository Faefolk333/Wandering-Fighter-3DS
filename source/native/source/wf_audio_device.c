#include "wf_audio_device.h"
#include "wf_music.h"
#include <stdlib.h>
#include <string.h>
const char *wf_sound_result_name(WfSoundResult r){
    static const char *names[]={"effects only; music unavailable","disabled","DSP unavailable","WAV bank invalid/missing","audio allocation failed","invalid audio command/asset","DSP output/cache error","effects +20 music tracks ready"};
    return (unsigned)r<=WF_SOUND_FULL_READY?names[r]:"unknown audio error";
}
#ifdef WF_3DS_AUDIO
#ifdef WF_AUDIO_DSP_TEST
#include "../tests/audio_dsp_stub.h"
#else
#include <3ds.h>
#endif
#define STREAM_FRAMES WF_AUDIO_STREAM_FRAMES
#define STREAM_BUFFERS WF_AUDIO_STREAM_BUFFERS
#define STREAM_BYTES (STREAM_FRAMES*2*sizeof(int16_t))
/* Software32-voice effects mixer -> DSP0, bounded music stream -> DSP1.
 * Separate channels let StopMusic preserve queued effects and vice versa.
 * NDSP's24-channel limit
 * does not reduce the source clock to24 voices. No DSP callback touches VM/RAM.
 * Immutable WAV bank is ordinary heap; each channel has12288 linear output bytes.
 * Music keeps one2048-byte decoded block, not a track-sized PCM/SoundFont bank. */
struct WfAudioDevice {WfAudioBank bank;WfAudioMixer mixer;WfMusicBank music_bank;WfMusicPlayer music;ndspWaveBuf wave[STREAM_BUFFERS],music_wave[STREAM_BUFFERS];int16_t *pcm,*music_pcm;unsigned next,music_next;bool dsp,paused;};
void wf_audio_device_pause(WfAudioDevice*d,bool paused){if(d&&d->dsp){ndspChnSetPaused(0,paused);ndspChnSetPaused(1,paused);d->paused=paused;}}
static void clear_queue(WfAudioDevice *d){ndspChnWaveBufClear(0);memset(d->wave,0,sizeof(d->wave));d->next=0;}
static void clear_music_queue(WfAudioDevice *d){ndspChnWaveBufClear(1);memset(d->music_wave,0,sizeof(d->music_wave));d->music_next=0;}
void wf_audio_device_close(WfAudioDevice *d){
    if(!d)return;
    /* Exit/join DSP before freeing memory it may still read. */
    if(d->dsp){ndspChnWaveBufClear(0);ndspChnWaveBufClear(1);ndspExit();}
    if(d->pcm)linearFree(d->pcm);
    if(d->music_pcm)linearFree(d->music_pcm);
    wf_music_player_stop(&d->music);
    wf_audio_bank_free(&d->bank);free(d);
}
WfAudioDevice *wf_audio_device_open(const char *directory,WfSoundResult *status){
    if(!status)return NULL;
    *status=WF_SOUND_MEMORY_ERROR;WfAudioDevice *d=calloc(1,sizeof(*d));if(!d)return NULL;
    if(R_FAILED(ndspInit())){*status=WF_SOUND_DSP_ERROR;wf_audio_device_close(d);return NULL;}d->dsp=true;
    if(!wf_audio_bank_load(&d->bank,directory)){*status=WF_SOUND_BANK_ERROR;wf_audio_device_close(d);return NULL;}
    d->pcm=linearAlloc(STREAM_BYTES*STREAM_BUFFERS);if(!d->pcm){wf_audio_device_close(d);return NULL;}
    wf_audio_mixer_reset(&d->mixer);ndspSetOutputMode(NDSP_OUTPUT_STEREO);ndspChnReset(0);ndspChnSetInterp(0,NDSP_INTERP_LINEAR);ndspChnSetRate(0,WF_AUDIO_RATE);ndspChnSetFormat(0,NDSP_FORMAT_STEREO_PCM16);
    float mix[12]={1,1};ndspChnSetMix(0,mix);*status=WF_SOUND_EFFECTS_READY;
    if(wf_music_bank_open(&d->music_bank,directory)){
        d->music_pcm=linearAlloc(STREAM_BYTES*STREAM_BUFFERS);if(!d->music_pcm){*status=WF_SOUND_MEMORY_ERROR;wf_audio_device_close(d);return NULL;}
        ndspChnReset(1);ndspChnSetInterp(1,NDSP_INTERP_LINEAR);ndspChnSetRate(1,WF_AUDIO_RATE);ndspChnSetFormat(1,NDSP_FORMAT_STEREO_PCM16);ndspChnSetMix(1,mix);*status=WF_SOUND_FULL_READY;
    }
    return d;
}
bool wf_audio_device_submit(WfAudioDevice *d,const WfAudioCommands *commands){
    if(!d||!d->dsp)return false;
    WfAudioMixer next=d->mixer;if(!wf_audio_apply(&next,&d->bank,commands))return false;
    /* Preflight new music file/header/first block before mutating effects,
     * clearing either queue or closing the previous music stream. Only the
     * final music command within this atomic tick reaches output. */
    int music_command=-1;for(size_t i=0;i<commands->count;i++)if(commands->items[i].op==WF_AUDIO_MUSIC||commands->items[i].op==WF_AUDIO_STOP_MUSIC)music_command=(int)i;
    WfMusicPlayer candidate={0};
    if(music_command>=0&&d->music_bank.ready&&commands->items[music_command].op==WF_AUDIO_MUSIC){const WfAudioCommand *c=commands->items+music_command;if(!wf_music_player_open(&candidate,&d->music_bank,c->handle,c->repeat==0))return false;}
    d->mixer=next;
    /* StopSamples removes queued effects too, but keeps the music channel.
     * Events after the stop are still in the mixer for the next pump. Music
     * changes never clear effects. Render-ahead data can be discarded (~94ms
     * at32768Hz, ~384ms at8000Hz); source rate never changes effects' clock. */
    for(size_t i=0;i<commands->count;i++)if(commands->items[i].op==WF_AUDIO_STOP_SAMPLES){clear_queue(d);break;}
    if(music_command>=0&&d->music_bank.ready){clear_music_queue(d);wf_music_player_stop(&d->music);d->music=candidate;if(candidate.active)ndspChnSetRate(1,(float)candidate.info.rate);}
    return true;
}
bool wf_audio_device_pump(WfAudioDevice *d){
    if(!d||!d->dsp||!d->pcm||d->next>=STREAM_BUFFERS)return false;
    if(d->paused)return true;
    /* Refill in ring order, including after a delayed frame. Never overwrite a
     * QUEUED/PLAYING buffer or mix in the DSP callback thread. nsamples=frames,
     * not stereo halfwords (matches devkitPro's official streaming example). */
    for(unsigned i=0;i<STREAM_BUFFERS;i++){
        ndspWaveBuf *w=d->wave+d->next;if(w->status!=NDSP_WBUF_FREE&&w->status!=NDSP_WBUF_DONE)break;
        int16_t *pcm=d->pcm+d->next*STREAM_FRAMES*2;
        if(!wf_audio_render(&d->mixer,&d->bank,pcm,STREAM_FRAMES))return false;
        memset(w,0,sizeof(*w));w->data_pcm16=pcm;w->nsamples=STREAM_FRAMES;
        if(R_FAILED(DSP_FlushDataCache(pcm,STREAM_BYTES)))return false; /* Caller closes device; never queue stale PCM. */
        ndspChnWaveBufAdd(0,w);d->next=(d->next+1)%STREAM_BUFFERS;
    }
    if(d->music_bank.ready){
        if(!d->music_pcm||d->music_next>=STREAM_BUFFERS)return false;
        for(unsigned i=0;i<STREAM_BUFFERS;i++){
            ndspWaveBuf *w=d->music_wave+d->music_next;if(w->status!=NDSP_WBUF_FREE&&w->status!=NDSP_WBUF_DONE)break;
            int16_t *pcm=d->music_pcm+d->music_next*STREAM_FRAMES*2;memset(pcm,0,STREAM_BYTES);
            if(!wf_music_mix(&d->music,pcm,STREAM_FRAMES))return false;
            memset(w,0,sizeof(*w));w->data_pcm16=pcm;w->nsamples=STREAM_FRAMES;if(R_FAILED(DSP_FlushDataCache(pcm,STREAM_BYTES)))return false;
            ndspChnWaveBufAdd(1,w);d->music_next=(d->music_next+1)%STREAM_BUFFERS;
        }
    }
    return true;
}
void wf_audio_device_reset(WfAudioDevice *d){if(d&&d->dsp){clear_queue(d);clear_music_queue(d);wf_music_player_stop(&d->music);wf_audio_mixer_reset(&d->mixer);wf_audio_device_pause(d,false);}}
#else
/* Portable archive has no actual hardware. Device tests compile the real path
 * with explicit DSP stubs; host success is not physical-console playback. */
struct WfAudioDevice {int unused;};
WfAudioDevice *wf_audio_device_open(const char *directory,WfSoundResult *status){(void)directory;if(status)*status=WF_SOUND_DISABLED;return NULL;}
bool wf_audio_device_submit(WfAudioDevice *d,const WfAudioCommands *c){(void)d;(void)c;return false;}
bool wf_audio_device_pump(WfAudioDevice *d){(void)d;return false;}
void wf_audio_device_reset(WfAudioDevice *d){(void)d;}
void wf_audio_device_pause(WfAudioDevice*d,bool paused){(void)d;(void)paused;}
void wf_audio_device_close(WfAudioDevice *d){(void)d;}
#endif
