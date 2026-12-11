#include "wf_music.h"
#include <limits.h>
#include <string.h>
static const int steps[89]={7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
static const int adjustments[8]={-1,-1,-1,-1,2,4,6,8};
static uint32_t read32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void write32(uint8_t *p,uint32_t n){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(n>>(i*8));}
static int signed16(const uint8_t *p){int n=p[0]|(int)p[1]<<8;return n<32768?n:n-65536;}
static uint32_t crc32(const uint8_t *p,size_t size){uint32_t crc=UINT32_MAX;for(size_t i=0;i<size;i++){crc^=p[i];for(unsigned bit=0;bit<8;bit++)crc=(crc>>1)^((crc&1)?UINT32_C(0xedb88320):0);}return ~crc;}
static int clamp(int n,int lo,int hi){return n<lo?lo:n>hi?hi:n;}
void wf_music_write_header(uint8_t header[64],int handle,uint32_t frames){
    memset(header,0,64);memcpy(header,"WFMUS01",7);write32(header+8,WF_MUSIC_RATE);write32(header+12,(uint32_t)handle);write32(header+16,frames);write32(header+20,WF_MUSIC_BLOCK_FRAMES);write32(header+24,WF_MUSIC_BLOCK_BYTES);write32(header+28,(frames+511)/512);write32(header+60,crc32(header,60));
}
static bool pcm8_rate(uint32_t rate){return rate==8000||rate==11025||rate==16000||rate==22050||rate==32768||rate==44100||rate==48000;}
static bool info_valid(const WfMusicInfo *i){
    if(i->handle>=20||!i->frames||!i->rate||i->frames>i->rate*900u||i->blocks!=(i->frames+511)/512)return false;
    if(i->format==WF_MUSIC_IMA4)return i->rate==32768&&i->channels==2&&i->block_bytes==524;
    return i->format==WF_MUSIC_PCM8&&pcm8_rate(i->rate)&&(i->channels==1||i->channels==2)&&i->block_bytes==512*i->channels+4;
}
bool wf_music_write_pcm8_header(uint8_t header[64],int handle,uint32_t frames,uint32_t rate,unsigned channels){
    WfMusicInfo i={(uint32_t)handle,frames,(frames+511u)/512u,rate,channels,512u*channels+4,WF_MUSIC_PCM8};
    if(!header||!info_valid(&i))return false;
    memset(header,0,64);memcpy(header,"WFMUS02",7);write32(header+8,rate);write32(header+12,(uint32_t)handle);write32(header+16,frames);write32(header+20,512);write32(header+24,i.block_bytes);write32(header+28,i.blocks);write32(header+32,channels);write32(header+36,8);write32(header+60,crc32(header,60));return true;
}
bool wf_music_header(const uint8_t *data,size_t bytes,WfMusicInfo *out){
    if(!data||!out||bytes!=64||read32(data+20)!=512||read32(data+60)!=crc32(data,60))return false;
    bool legacy=!memcmp(data,"WFMUS01\0",8);if(!legacy&&memcmp(data,"WFMUS02\0",8))return false;
    WfMusicInfo next={read32(data+12),read32(data+16),read32(data+28),read32(data+8),legacy?2:read32(data+32),read32(data+24),legacy?WF_MUSIC_IMA4:WF_MUSIC_PCM8};
    if(!info_valid(&next)||(!legacy&&read32(data+36)!=8))return false;
    for(size_t i=legacy?32:40;i<60;i++)if(data[i])return false;
    *out=next;return true;
}
static int nibble_decode(unsigned nibble,int *predictor,int *index){
    int step=steps[*index],difference=step/8;if(nibble&1)difference+=step/4;if(nibble&2)difference+=step/2;if(nibble&4)difference+=step;
    *predictor=clamp(*predictor+((nibble&8)?-difference:difference),-32768,32767);*index=clamp(*index+adjustments[nibble&7],0,88);return *predictor;
}
bool wf_music_decode(const uint8_t *data,size_t size,int16_t out[1024]){
    if(!data||!out||size!=524||read32(data+520)!=crc32(data,520))return false;
    for(unsigned c=0;c<2;c++){const uint8_t *p=data+c*260;if(p[2]>88||p[3]||(p[259]&0xf0))return false;}
    for(unsigned c=0;c<2;c++){
        const uint8_t *p=data+c*260;int predictor=signed16(p),index=p[2];out[c]=(int16_t)predictor;
        for(unsigned f=1;f<512;f++){unsigned n=f-1,nibble=(p[4+n/2]>>((n&1)*4))&15;out[f*2+c]=(int16_t)nibble_decode(nibble,&predictor,&index);}
    }
    return true;
}
bool wf_music_encode(const int16_t pcm[1024],unsigned indices[2],uint8_t out[524]){
    if(!pcm||!indices||!out||indices[0]>88||indices[1]>88)return false;
    memset(out,0,524);
    for(unsigned c=0;c<2;c++){
        uint8_t *p=out+c*260;int predictor=pcm[c],index=(int)indices[c];uint16_t first=(uint16_t)predictor;p[0]=(uint8_t)first;p[1]=(uint8_t)(first>>8);p[2]=(uint8_t)index;
        for(unsigned f=1;f<512;f++){
            int step=steps[index],difference=(int)pcm[f*2+c]-predictor;unsigned nibble=0;
            if(difference<0){nibble=8;difference=-difference;}
            if(difference>=step){nibble|=4;difference-=step;}step/=2;
            if(difference>=step){nibble|=2;difference-=step;}step/=2;
            if(difference>=step)nibble|=1;
            nibble_decode(nibble,&predictor,&index);unsigned n=f-1;p[4+n/2]|=(uint8_t)(nibble<<((n&1)*4));
        }
        indices[c]=(unsigned)index;
    }
    write32(out+520,crc32(out,520));return true;
}
bool wf_music_decode_pcm8(const uint8_t *data,size_t size,unsigned channels,int16_t out[1024]){
    if(!data||!out||(channels!=1&&channels!=2)||size!=512*channels+4||read32(data+size-4)!=crc32(data,size-4))return false;
    for(unsigned f=0;f<512;f++)for(unsigned c=0;c<2;c++)out[f*2+c]=(int16_t)(((int)data[f*channels+(channels==1?0:c)]-128)*256);
    return true;
}
static bool decode_block(const WfMusicInfo *info,const uint8_t *data,unsigned block,int16_t out[1024]){
    if(info->format==WF_MUSIC_IMA4)return wf_music_decode(data,info->block_bytes,out);
    if(block+1==info->blocks&&info->frames%512){
        for(size_t at=(info->frames%512)*info->channels;at<512*info->channels;at++)if(data[at]!=128)return false;
    }
    return wf_music_decode_pcm8(data,info->block_bytes,info->channels,out);
}
static FILE *track_open(const char *directory,int handle,WfMusicInfo *out){
    if(!directory||strlen(directory)>220||handle<0||handle>=20)return NULL;
    char path[256];snprintf(path,sizeof(path),"%s/music-%d.wfm",directory,handle);FILE *f=fopen(path,"rb");if(!f)return NULL;
    uint8_t header[64];WfMusicInfo info;
    if(fread(header,1,64,f)!=64||!wf_music_header(header,64,&info)||info.handle!=(unsigned)handle||fseek(f,0,SEEK_END)){fclose(f);return NULL;}
    long bytes=ftell(f);if(bytes!=(long)(64+info.blocks*info.block_bytes)||fseek(f,64,SEEK_SET)){fclose(f);return NULL;}
    *out=info;return f;
}
bool wf_music_bank_open(WfMusicBank *bank,const char *directory){
    if(!bank||!directory||strlen(directory)>220||bank->ready)return false;
    WfMusicBank next={0};strcpy(next.directory,directory);
    for(int i=0;i<20;i++){FILE *f=track_open(directory,i,next.tracks+i);if(!f)return false;uint8_t data[WF_MUSIC_MAX_BLOCK_BYTES];int16_t pcm[1024];size_t bytes=next.tracks[i].block_bytes;bool ok=fread(data,1,bytes,f)==bytes&&decode_block(next.tracks+i,data,0,pcm);if(fclose(f))ok=false;if(!ok)return false;}
    next.ready=true;*bank=next;return true;
}
static bool block_read(WfMusicPlayer *p){
    uint8_t data[WF_MUSIC_MAX_BLOCK_BYTES];size_t bytes=p->info.block_bytes;if(!p->file||p->block>=p->info.blocks||fread(data,1,bytes,p->file)!=bytes||!decode_block(&p->info,data,p->block,p->pcm))return false;
    p->block++;p->offset=0;return true;
}
bool wf_music_player_open(WfMusicPlayer *player,const WfMusicBank *bank,int handle,bool loop){
    if(!player||player->file||!bank||!bank->ready||handle<0||handle>=20||!memchr(bank->directory,0,sizeof(bank->directory)))return false;
    WfMusicPlayer next={0};next.file=track_open(bank->directory,handle,&next.info);if(!next.file)return false;
    const WfMusicInfo *known=bank->tracks+handle;
    if(next.info.frames!=known->frames||next.info.blocks!=known->blocks||next.info.rate!=known->rate||next.info.channels!=known->channels||next.info.block_bytes!=known->block_bytes||next.info.format!=known->format||!block_read(&next)){fclose(next.file);return false;}
    next.loop=loop;next.active=true;*player=next;return true;
}
void wf_music_player_stop(WfMusicPlayer *p){if(p){if(p->file)fclose(p->file);memset(p,0,sizeof(*p));}}
bool wf_music_mix(WfMusicPlayer *p,int16_t *out,size_t frames){
    if(!p||!out||frames>4096)return false;
    if(!p->active)return true;
    if(!p->file||!info_valid(&p->info)||p->position>=p->info.frames||p->offset>512||!p->block||p->block>p->info.blocks||p->position!=(p->block-1)*512+p->offset)return false;
    for(size_t f=0;f<frames&&p->active;f++){
        if(p->offset==512&&!block_read(p))return false;
        for(unsigned c=0;c<2;c++)out[f*2+c]=(int16_t)clamp((int)out[f*2+c]+p->pcm[p->offset*2+c],-32768,32767);
        p->offset++;p->position++;
        if(p->position==p->info.frames){
            if(!p->loop)p->active=false;
            else {if(fseek(p->file,64,SEEK_SET))return false;p->position=0;p->block=0;if(!block_read(p))return false;}
        }
    }
    return true;
}
