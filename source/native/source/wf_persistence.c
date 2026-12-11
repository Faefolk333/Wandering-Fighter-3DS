#define _POSIX_C_SOURCE 200809L
#include "wf_persistence.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif
_Static_assert(CHAR_BIT==8,"checkpoint bytes");
static const uint8_t magic[8]={'W','F','C','K','P','0','1',0};
static uint32_t u32(const uint8_t *p){return(uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put32(uint8_t *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(v>>(8*i));}
static uint64_t u64(const uint8_t *p){return(uint64_t)u32(p)|(uint64_t)u32(p+4)<<32;}
static void put64(uint8_t *p,uint64_t v){put32(p,(uint32_t)v);put32(p+4,(uint32_t)(v>>32));}
static uint32_t checksum(const uint8_t *p,size_t n){uint32_t c=UINT32_MAX;for(size_t i=0;i<n;i++){if(i>=24&&i<28)continue;c^=p[i];for(unsigned b=0;b<8;b++)c=(c>>1)^(UINT32_C(0xedb88320)&(uint32_t)-(int32_t)(c&1));}return~c;}
static bool valid_store(const WfSaveStore *s){
    if(!s||s->count>s->capacity||s->capacity>64||(s->capacity&&!s->entries))return false;
    for(size_t i=0;i<s->count;i++){
        const WfSaveEntry *e=s->entries+i;WfIniCursor cursor={0};
        if(!memchr(e->filename,0,64)||!memchr(e->group,0,64)||!memchr(e->item,0,64)||!wf_save_select(&cursor,e->filename))return false;
        for(size_t j=0;j<i;j++)if(!strcmp(e->filename,s->entries[j].filename)&&!strcmp(e->group,s->entries[j].group)&&!strcmp(e->item,s->entries[j].item))return false;
    }return true;
}
static bool same(const WfSaveEntry *a,size_t an,const WfSaveEntry *b,size_t bn){if(an!=bn)return false;for(size_t i=0;i<an;i++)if(a[i].value!=b[i].value||strcmp(a[i].filename,b[i].filename)||strcmp(a[i].group,b[i].group)||strcmp(a[i].item,b[i].item))return false;return true;}
static bool valid_context(const WfPersistence *p){
    if(!p->io.read||!p->io.write||p->active < -1||p->active>1||p->count>64||(p->active>=0&&!p->sequence))return false;
    for(int i=0;i<2;i++)if(!p->paths[i][0]||!memchr(p->paths[i],0,sizeof(p->paths[i])))return false;
    const WfSaveStore store={.entries=(WfSaveEntry*)p->committed,.count=p->count,.capacity=64};return valid_store(&store);
}
bool wf_checkpoint_encode(const WfSaveStore *s,uint64_t sequence,uint8_t *out,size_t capacity,size_t *bytes){
    if(!valid_store(s)||!sequence||!out||!bytes)return false;
    size_t n=32+s->count*196;if(capacity<n)return false;memset(out,0,n);memcpy(out,magic,8);put64(out+8,sequence);put32(out+16,(uint32_t)s->count);put32(out+20,(uint32_t)(n-32));
    for(size_t i=0;i<s->count;i++){uint8_t *p=out+32+i*196;memcpy(p,s->entries[i].filename,strlen(s->entries[i].filename));memcpy(p+64,s->entries[i].group,strlen(s->entries[i].group));memcpy(p+128,s->entries[i].item,strlen(s->entries[i].item));put32(p+192,(uint32_t)s->entries[i].value);}
    put32(out+24,checksum(out,n));*bytes=n;return true;
}
static bool name_decode(char *out,const uint8_t *p){const uint8_t *end=memchr(p,0,64);if(!end)return false;for(const uint8_t *q=end;q<p+64;q++)if(*q)return false;memcpy(out,p,64);return true;}
bool wf_checkpoint_decode(const uint8_t *data,size_t bytes,WfSaveStore *s,uint64_t *sequence){
    if(!data||!s||!sequence||s->count>s->capacity||s->capacity>64||(s->capacity&&!s->entries)||bytes<32||bytes>WF_CHECKPOINT_MAX_BYTES||memcmp(data,magic,8)||!u64(data+8)||u32(data+28))return false;
    uint32_t count=u32(data+16);if(count>64||count>s->capacity||u32(data+20)!=count*196||bytes!=32+count*196||checksum(data,bytes)!=u32(data+24))return false;
    WfSaveEntry *entries=calloc(64,sizeof(*entries));if(!entries)return false;bool ok=true;
    for(size_t i=0;i<count&&ok;i++){const uint8_t *p=data+32+i*196;ok=name_decode(entries[i].filename,p)&&name_decode(entries[i].group,p+64)&&name_decode(entries[i].item,p+128);uint32_t v=u32(p+192);entries[i].value=(int32_t)(v<=INT32_MAX?(int64_t)v:(int64_t)v-INT64_C(4294967296));}
    WfSaveStore fresh={.entries=entries,.count=count,.capacity=64};ok=ok&&valid_store(&fresh);
    if(ok){if(count)memcpy(s->entries,entries,count*sizeof(*entries));s->count=count;s->dirty=false;*sequence=u64(data+8);}free(entries);return ok;
}
static WfFileResult disk_read(void *context,const char *path,uint8_t *data,size_t capacity,size_t *bytes){
    (void)context;errno=0;FILE *f=fopen(path,"rb");if(!f)return errno==ENOENT?WF_FILE_MISSING:WF_FILE_ERROR;
    size_t n=fread(data,1,capacity,f);int extra=fgetc(f);bool ok=extra==EOF&&!ferror(f);if(fclose(f))ok=false;if(!ok)return WF_FILE_ERROR;*bytes=n;return WF_FILE_OK;
}
static bool disk_write(void *context,const char *path,const uint8_t *data,size_t bytes){
    (void)context;FILE *f=fopen(path,"wb");if(!f)return false;bool ok=fwrite(data,1,bytes,f)==bytes&&!ferror(f);
    if(fflush(f))ok=false;
#ifdef _WIN32
    if(_commit(_fileno(f)))ok=false;
#else
    if(fsync(fileno(f)))ok=false;
#endif
    if(fclose(f))ok=false;
    return ok;
}
typedef struct {WfSaveEntry entries[64];WfSaveStore store;uint64_t sequence;uint32_t crc;WfDiskResult state;} Slot;
static bool slots_read(WfPersistence *p,Slot *slots){
    uint8_t *data=malloc(WF_CHECKPOINT_MAX_BYTES);if(!data)return false;
    for(int i=0;i<2;i++){
        Slot *s=slots+i;s->store=(WfSaveStore){.entries=s->entries,.capacity=64};size_t bytes=0;WfFileResult r=p->io.read(p->io.context,p->paths[i],data,WF_CHECKPOINT_MAX_BYTES,&bytes);
        s->state=r==WF_FILE_MISSING?WF_DISK_EMPTY:r!=WF_FILE_OK?WF_DISK_IO_ERROR:!wf_checkpoint_decode(data,bytes,&s->store,&s->sequence)?WF_DISK_CORRUPT:WF_DISK_LOADED;
        if(s->state==WF_DISK_LOADED)s->crc=u32(data+24);
    }free(data);return true;
}
static void remember(WfPersistence *p,const WfSaveStore *s,int active,uint64_t sequence){if(s->count)memcpy(p->committed,s->entries,s->count*sizeof(*s->entries));p->count=s->count;p->active=active;p->sequence=sequence;p->attempted=p->pending=false;p->retry_at=0;}
WfDiskResult wf_persistence_open_io(WfPersistence *p,const char *directory,WfSaveStore *store,const WfCheckpointIo *io){
    if(!p||!directory||!directory[0]||!valid_store(store)||!io||!io->read||!io->write)return WF_DISK_INVALID;
    WfPersistence *fresh=calloc(1,sizeof(*fresh));Slot *slots=calloc(2,sizeof(*slots));if(!fresh||!slots){free(fresh);free(slots);return WF_DISK_IO_ERROR;}
    fresh->io=*io;fresh->active=-1;bool ok=true;for(int i=0;i<2;i++){int n=snprintf(fresh->paths[i],sizeof(fresh->paths[i]),"%s/save-%c.wfs",directory,'a'+i);if(n<0||(size_t)n>=sizeof(fresh->paths[i]))ok=false;}
    if(!ok){free(fresh);free(slots);return WF_DISK_INVALID;}
    WfDiskResult result=WF_DISK_IO_ERROR;
    if(slots_read(fresh,slots)){
        int chosen=slots[0].state==WF_DISK_LOADED?0:-1;if(slots[1].state==WF_DISK_LOADED&&(chosen<0||slots[1].sequence>slots[0].sequence))chosen=1;
        if(chosen<0)result=slots[0].state==WF_DISK_EMPTY&&slots[1].state==WF_DISK_EMPTY?WF_DISK_EMPTY:slots[0].state==WF_DISK_IO_ERROR||slots[1].state==WF_DISK_IO_ERROR?WF_DISK_IO_ERROR:WF_DISK_CORRUPT;
        else if(slots[0].state==WF_DISK_LOADED&&slots[1].state==WF_DISK_LOADED&&slots[0].sequence==slots[1].sequence&&!same(slots[0].entries,slots[0].store.count,slots[1].entries,slots[1].store.count))result=WF_DISK_CONFLICT;
        else if(slots[chosen].store.count>store->capacity)result=WF_DISK_INVALID;
        else{
            Slot *s=slots+chosen;remember(fresh,&s->store,chosen,s->sequence);if(s->store.count)memcpy(store->entries,s->entries,s->store.count*sizeof(*store->entries));store->count=s->store.count;store->dirty=false;
            result=slots[1-chosen].state==WF_DISK_IO_ERROR?WF_DISK_READ_ONLY:slots[1-chosen].state==WF_DISK_CORRUPT?WF_DISK_RECOVERED:WF_DISK_LOADED;
        }
    }
    fresh->ready=result==WF_DISK_EMPTY||result==WF_DISK_LOADED||result==WF_DISK_RECOVERED;fresh->last_result=result;*p=*fresh;free(fresh);free(slots);return result;
}
WfDiskResult wf_persistence_open(WfPersistence *p,const char *directory,WfSaveStore *store){const WfCheckpointIo io={NULL,disk_read,disk_write};return wf_persistence_open_io(p,directory,store,&io);}
WfDiskResult wf_persistence_flush(WfPersistence *p,WfSaveStore *store){
    if(!p||!valid_store(store))return WF_DISK_INVALID;
    if(!p->ready)return WF_DISK_DISABLED;
    if(!valid_context(p))return WF_DISK_INVALID;
    if(!store->dirty)return WF_DISK_CLEAN;
    if(p->active>=0&&same(p->committed,p->count,store->entries,store->count)){store->dirty=false;p->pending=false;return p->last_result=WF_DISK_UNCHANGED;}
    if(p->sequence==UINT64_MAX)return p->last_result=WF_DISK_SEQUENCE_FULL;
    Slot *slots=calloc(2,sizeof(*slots));uint8_t *data=malloc(WF_CHECKPOINT_MAX_BYTES);if(!slots||!data){free(slots);free(data);return p->last_result=WF_DISK_IO_ERROR;}
    size_t bytes=0;int target=p->active==0?1:0;uint64_t sequence=p->sequence+1;WfDiskResult result=WF_DISK_IO_ERROR;
    if(!wf_checkpoint_encode(store,sequence,data,WF_CHECKPOINT_MAX_BYTES,&bytes))result=WF_DISK_INVALID;
    else if(slots_read(p,slots)){
        bool conflict=false;
        if(p->active>=0){Slot *old=slots+p->active;conflict=old->state!=WF_DISK_LOADED||old->sequence!=p->sequence||!same(old->entries,old->store.count,p->committed,p->count);}
        else conflict=slots[1-target].state!=WF_DISK_EMPTY;
        Slot *next=slots+target;
        if(next->state==WF_DISK_LOADED&&next->sequence>p->sequence)conflict|=next->sequence!=sequence||!(same(next->entries,next->store.count,store->entries,store->count)||(p->attempted&&next->crc==p->attempted_crc));
        if(p->active<0&&next->state==WF_DISK_CORRUPT&&!p->attempted)conflict=true;
        if(slots[0].state==WF_DISK_IO_ERROR||slots[1].state==WF_DISK_IO_ERROR)result=WF_DISK_IO_ERROR;
        else if(conflict)result=WF_DISK_CONFLICT;
        else{
            p->attempted=true;p->attempted_crc=u32(data+24);
            if(p->io.write(p->io.context,p->paths[target],data,bytes)&&slots_read(p,slots)&&slots[target].state==WF_DISK_LOADED&&slots[target].sequence==sequence&&same(slots[target].entries,slots[target].store.count,store->entries,store->count)){
                remember(p,store,target,sequence);store->dirty=false;result=WF_DISK_SAVED;
            }
        }
    }free(data);free(slots);return p->last_result=result;
}
WfDiskResult wf_persistence_poll(WfPersistence *p,WfSaveStore *s,uint64_t now,bool force){
    if(!p||!valid_store(s)||now<p->last_poll)return WF_DISK_INVALID;
    p->last_poll=now;
    if(!p->ready)return WF_DISK_DISABLED;
    if(!valid_context(p))return WF_DISK_INVALID;
    if(!s->dirty)return WF_DISK_CLEAN;
    if(p->active>=0&&same(p->committed,p->count,s->entries,s->count))return wf_persistence_flush(p,s);
    if(!p->pending){p->pending=true;p->pending_since=now;}
    if(!force&&(now<p->retry_at||now-p->pending_since<200))return WF_DISK_WAITING;
    WfDiskResult r=wf_persistence_flush(p,s);
    if(r!=WF_DISK_SAVED&&r!=WF_DISK_UNCHANGED&&r!=WF_DISK_CLEAN)p->retry_at=now>UINT64_MAX-5000?UINT64_MAX:now+5000;
    return r;
}
const char *wf_disk_result_name(WfDiskResult r){static const char *names[]={"clean","new","loaded","backup recovered","saved","unchanged","waiting","invalid","corrupt - protected","I/O error","conflict - protected","disabled","generation limit","loaded read-only"};return(unsigned)r<sizeof(names)/sizeof(names[0])?names[r]:"unknown";}
