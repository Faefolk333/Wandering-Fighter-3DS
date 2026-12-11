#include "wf_audio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint16_t le16(const uint8_t *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t le32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static bool pcm_valid(const WfPcm *s){return s&&s->pcm&&s->rate>=4000&&s->rate<=96000&&s->frames&&s->frames<=WF_AUDIO_ASSET_LIMIT&&s->channels>=1&&s->channels<=2&&(s->bits==8||s->bits==16)&&s->bytes==(size_t)s->frames*s->channels*(s->bits/8);}
bool wf_audio_wav(const uint8_t *data,size_t bytes,WfPcm *out){
    if(!data||!out||bytes<12||bytes>WF_AUDIO_ASSET_LIMIT||memcmp(data,"RIFF",4)||memcmp(data+8,"WAVE",4)||le32(data+4)!=bytes-8)return false;
    WfPcm s={0};bool fmt=false,pcm=false;
    for(size_t offset=12;offset<bytes;){
        if(bytes-offset<8)return false;
        const uint8_t *chunk=data+offset;size_t length=le32(chunk+4);offset+=8;
        if(length>bytes-offset)return false;
        if(!memcmp(chunk,"fmt ",4)){
            if(fmt||(length!=16&&length!=18)||le16(data+offset)!=1||(length==18&&le16(data+offset+16)!=0))return false;
            fmt=true;s.channels=le16(data+offset+2);s.rate=le32(data+offset+4);s.bits=le16(data+offset+14);
            if(s.channels<1||s.channels>2||(s.bits!=8&&s.bits!=16)||s.rate<4000||s.rate>96000||le16(data+offset+12)!=s.channels*(s.bits/8)||le32(data+offset+8)!=s.rate*s.channels*(s.bits/8))return false;
        }else if(!memcmp(chunk,"data",4)){
            if(pcm||!length)return false;
            pcm=true;s.pcm=data+offset;s.bytes=length;
        }
        offset+=length;
        /* The owner's MMF bank omits the final pad byte for odd PCM8 data.
         * Admit this exact terminal-data case, never an unpadded interior chunk. */
        if(length&1){if(offset==bytes){if(memcmp(chunk,"data",4))return false;}else offset++;}
    }
    if(!fmt||!pcm||s.bytes%(s.channels*(s.bits/8)))return false;
    s.frames=(uint32_t)(s.bytes/(s.channels*(s.bits/8)));
    if(!pcm_valid(&s))return false;
    *out=s;return true;
}
void wf_audio_bank_free(WfAudioBank *b){if(b){for(size_t i=0;i<WF_AUDIO_SOUND_COUNT;i++)free(b->owned[i]);memset(b,0,sizeof(*b));}}
bool wf_audio_bank_load(WfAudioBank *bank,const char *directory){
    if(!bank||!directory||strlen(directory)>220||bank->bytes)return false;
    for(size_t i=0;i<WF_AUDIO_SOUND_COUNT;i++)if(bank->owned[i]||bank->sounds[i].pcm)return false;
    WfAudioBank next={0};bool ok=true;
    for(int i=0;i<WF_AUDIO_SOUND_COUNT&&ok;i++){
        char path[256];snprintf(path,sizeof(path),"%s/sound-%d.wav",directory,i);FILE *f=fopen(path,"rb");if(!f){ok=false;break;}
        if(fseek(f,0,SEEK_END)){fclose(f);ok=false;break;}long size=ftell(f);
        if(size<12||(size_t)size>WF_AUDIO_ASSET_LIMIT||(size_t)size>WF_AUDIO_BANK_LIMIT-next.bytes||fseek(f,0,SEEK_SET)){fclose(f);ok=false;break;}
        next.owned[i]=malloc((size_t)size);
        ok=next.owned[i]&&fread(next.owned[i],1,(size_t)size,f)==(size_t)size&&fgetc(f)==EOF&&!ferror(f)&&wf_audio_wav(next.owned[i],(size_t)size,next.sounds+i);
        if(fclose(f))ok=false;
        if(ok)next.bytes+=(size_t)size;
    }
    if(!ok){wf_audio_bank_free(&next);return false;}
    *bank=next;return true;
}
void wf_audio_mixer_reset(WfAudioMixer *m){if(m){memset(m,0,sizeof(*m));m->music_handle=-1;}}
static bool mixer_valid(const WfAudioMixer *m,const WfAudioBank *b){
    if(!m||!b||m->music_handle < -1||m->music_handle>=20||m->music_repeat>1)return false;
    for(size_t i=0;i<WF_AUDIO_VOICES;i++)if(m->voices[i].active){const WfAudioVoice *v=m->voices+i;if(v->handle<0||v->handle>=WF_AUDIO_SOUND_COUNT||!pcm_valid(b->sounds+v->handle)||v->position>=((uint64_t)b->sounds[v->handle].frames<<32))return false;}
    return true;
}
bool wf_audio_apply(WfAudioMixer *m,const WfAudioBank *b,const WfAudioCommands *commands){
    if(!mixer_valid(m,b)||!commands||commands->count>WF_AUDIO_COMMAND_CAPACITY)return false;
    /* Preflight: an unknown last command must not start the preceding effects. */
    for(size_t i=0;i<commands->count;i++){
        const WfAudioCommand *c=commands->items+i;
        if((unsigned)c->op>WF_AUDIO_STOP_MUSIC)return false;
        if(c->op==WF_AUDIO_SAMPLE&&(c->handle<0||c->handle>=WF_AUDIO_SOUND_COUNT||c->flags>1||c->repeat!=1||!pcm_valid(b->sounds+c->handle)))return false;
        if(c->op==WF_AUDIO_MUSIC&&(c->handle<0||c->handle>=20||c->flags||c->repeat>1))return false;
        if((c->op==WF_AUDIO_STOP_SAMPLES||c->op==WF_AUDIO_STOP_MUSIC)&&(c->handle||c->flags||c->repeat))return false;
    }
    for(size_t i=0;i<commands->count;i++){
        const WfAudioCommand *c=commands->items+i;
        if(c->op==WF_AUDIO_STOP_SAMPLES)memset(m->voices,0,sizeof(m->voices));
        else if(c->op==WF_AUDIO_STOP_MUSIC){m->music_handle=-1;m->music_repeat=0;}
        else if(c->op==WF_AUDIO_MUSIC){m->music_handle=c->handle;m->music_repeat=c->repeat;}
        else {size_t channel=0;while(channel<WF_AUDIO_VOICES&&m->voices[channel].active)channel++;if(channel==WF_AUDIO_VOICES)channel=0;m->voices[channel]=(WfAudioVoice){.handle=c->handle,.active=true};}
    }
    return true;
}
static int sample(const WfPcm *s,uint32_t frame,unsigned channel){
    size_t index=(size_t)frame*s->channels+(s->channels==1?0:channel);
    if(s->bits==8)return ((int)s->pcm[index]-128)*256;
    unsigned value=le16(s->pcm+index*2);return value<=32767?(int)value:(int)value-65536;
}
static int clamp16(int value){return value < -32768?-32768:value>32767?32767:value;}
bool wf_audio_render(WfAudioMixer *m,const WfAudioBank *b,int16_t *out,size_t frames){
    if(!out||frames>4096||!mixer_valid(m,b))return false;
    for(size_t f=0;f<frames;f++){
        int mixed[2]={0};
        for(size_t v=0;v<WF_AUDIO_VOICES;v++)if(m->voices[v].active){
            WfAudioVoice *voice=m->voices+v;const WfPcm *s=b->sounds+voice->handle;uint32_t frame=(uint32_t)(voice->position>>32),next=frame+1<s->frames?frame+1:frame;
            uint32_t fraction=(uint32_t)voice->position;
            for(unsigned channel=0;channel<2;channel++){
                int first=sample(s,frame,channel),second=sample(s,next,channel);
                /* Signed division truncation is explicit and portable. No
                 * arithmetic right shift of negative samples is assumed. */
                mixed[channel]+=first+(int)(((int64_t)second-first)*fraction/INT64_C(4294967296));
            }
            voice->position+=((uint64_t)s->rate<<32)/WF_AUDIO_RATE;
            if(voice->position>=((uint64_t)s->frames<<32))voice->active=false;
        }
        out[f*2]=(int16_t)clamp16(mixed[0]);out[f*2+1]=(int16_t)clamp16(mixed[1]);
    }
    return true;
}
