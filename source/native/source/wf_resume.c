#include "wf_resume.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <limits.h>
#include <zlib.h>
#define RAW_LIMIT (24u*1024u*1024u)
#define MASK_LIMIT (16u*1024u*1024u)
#define NODE_LIMIT 16384u
_Static_assert(sizeof(double)==8&&sizeof(int)==4,"resume scalar representation");
typedef struct {uint8_t *data;size_t size,at,masks,nodes;bool read,ok;WfPathNode *pool;} Codec;
static void bytes(Codec *c,void *p,size_t n){
    if(!c->ok||n>RAW_LIMIT-c->at){c->ok=false;return;}
    if(c->data){if(n>c->size-c->at){c->ok=false;return;}if(n){if(c->read)memcpy(p,c->data+c->at,n);else memcpy(c->data+c->at,p,n);}}
    c->at+=n;
}
static void u32(Codec*c,uint32_t*p){uint8_t b[4];if(!c->read)for(unsigned i=0;i<4;i++)b[i]=(uint8_t)(*p>>(8*i));bytes(c,b,4);if(c->read&&c->ok)*p=(uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;}
static void i32(Codec*c,int*p){uint32_t n=(uint32_t)*p;u32(c,&n);if(c->read&&c->ok)*p=n<=INT_MAX?(int)n:(int)((int64_t)n-INT64_C(4294967296));}
static void u64(Codec*c,uint64_t*p){uint32_t lo=(uint32_t)*p,hi=(uint32_t)(*p>>32);u32(c,&lo);u32(c,&hi);if(c->read)*p=(uint64_t)lo|(uint64_t)hi<<32;}
static void real(Codec*c,double*p){uint64_t n=0;if(!c->read)memcpy(&n,p,8);u64(c,&n);if(c->read)memcpy(p,&n,8);if(!isfinite(*p))c->ok=false;}
static void boolean(Codec*c,bool*p){uint8_t n=*p?1:0;bytes(c,&n,1);if(n>1)c->ok=false;if(c->read)*p=n!=0;}
static void count(Codec*c,size_t*p,size_t max){uint32_t n=(uint32_t)*p;if(!c->read&&*p>max)c->ok=false;u32(c,&n);if(n>max)c->ok=false;if(c->read)*p=n;}
static void mask(Codec*c,WfMask*m){
    i32(c,&m->x);i32(c,&m->y);i32(c,&m->width);i32(c,&m->height);
    if(m->x < -100000||m->x>100000||m->y < -100000||m->y>100000||m->width<0||m->width>32768||m->height<0||m->height>32768){c->ok=false;return;}
    size_t stride=((size_t)m->width+7)/8,n=stride*(size_t)m->height;
    if(n>MASK_LIMIT-c->masks||(!c->read&&(m->stride!=stride||(n&&!m->pixels)))){c->ok=false;return;}c->masks+=n;
    if(c->read){m->stride=stride;m->pixels=malloc(n?n:1);if(!m->pixels){c->ok=false;return;}}
    bytes(c,(void*)m->pixels,n);
}
static void animation(Codec*c,WfAnimationState*a){
    i32(c,&a->animation);i32(c,&a->direction);i32(c,&a->last_exact_direction);i32(c,&a->key_animation);i32(c,&a->key_direction);i32(c,&a->frame);i32(c,&a->clock);i32(c,&a->loops);boolean(c,&a->playing);boolean(c,&a->finished);
    if(a->direction<0||a->direction>31||a->frame<0||a->clock<0)c->ok=false;
}
static void motion(Codec*c,WfMotion*m){
    i32(c,&m->x);i32(c,&m->y);i32(c,&m->direction);i32(c,&m->speed);i32(c,&m->max_speed);i32(c,&m->stopped_speed);i32(c,&m->type);i32(c,&m->node);i32(c,&m->travel_x);i32(c,&m->travel_y);i32(c,&m->path_direction);
    real(c,&m->fraction_x);real(c,&m->fraction_y);real(c,&m->remaining);boolean(c,&m->moving);boolean(c,&m->loop);boolean(c,&m->reverse);boolean(c,&m->reposition);boolean(c,&m->projectile);boolean(c,&m->finished_pulse);count(c,&m->node_count,256);
    if(m->node_count>NODE_LIMIT-c->nodes||(!c->read&&m->node_count&&!m->nodes)){c->ok=false;return;}
    if(c->read&&m->node_count){if(!c->pool)c->pool=calloc(NODE_LIMIT,sizeof(*c->pool));if(!c->pool){c->ok=false;return;}m->nodes=c->pool+c->nodes;}
    c->nodes+=m->node_count;
    for(size_t i=0;i<m->node_count&&c->ok;i++){WfPathNode *n=(WfPathNode*)m->nodes+i;i32(c,&n->speed);i32(c,&n->direction);i32(c,&n->dx);i32(c,&n->dy);i32(c,&n->cosine);i32(c,&n->sine);i32(c,&n->length);if(n->length<0||n->direction<0||n->direction>31)c->ok=false;}
    if(m->node_count&&(m->node < -2||(m->node>=0&&(size_t)m->node>=m->node_count)))c->ok=false;
}
static void entity(Codec*c,WfVmEntity*e){
    i32(c,&e->object);boolean(c,&e->alive);real(c,&e->x);real(c,&e->y);for(unsigned j=0;j<32;j++)real(c,&e->values[j]);
    uint32_t n=e->qualifier_count;u32(c,&n);if(n>8){c->ok=false;return;}if(c->read)e->qualifier_count=n;for(unsigned j=0;j<n;j++){uint32_t q=e->qualifiers[j];u32(c,&q);if(c->read)e->qualifiers[j]=q;if(q>=32768)c->ok=false;}
    mask(c,&e->mask);i32(c,&e->mask_offset_x);i32(c,&e->mask_offset_y);i32(c,&e->animation);i32(c,&e->frame);boolean(c,&e->animation_finished);
    real(c,&e->counter);real(c,&e->counter_min);real(c,&e->counter_max);boolean(c,&e->counter_bounded);i32(c,&e->paragraph);
    if(e->object<0||e->object>=32768||e->x < -100000||e->x>100000||e->y < -100000||e->y>100000||e->frame<0||e->paragraph<0||(e->counter_bounded&&(e->counter_min>e->counter_max||e->counter<e->counter_min||e->counter>e->counter_max)))c->ok=false;
}
static void globals(Codec*c,WfSceneGlobals*g){
    count(c,&g->count,64);for(size_t i=0;i<g->count&&c->ok;i++){WfGlobalEntry*e=g->entries+i;i32(c,&e->identity);for(unsigned j=0;j<32;j++)real(c,&e->values[j]);real(c,&e->counter);}for(unsigned j=0;j<64;j++)real(c,&g->system[j]);if(!wf_scene_globals_valid(g))c->ok=false;
}
static void area(Codec*c,WfTutorial*t){
    WfLargeScene*s=&t->scene;WfVm*v=&s->vm;i32(c,&s->scene);i32(c,&s->width);i32(c,&s->height);count(c,&v->capacity,512);count(c,&v->count,512);count(c,&v->background_count,4096);
    if(!c->ok||s->scene<4||s->scene>28||s->width<320||s->width>32768||s->height<200||s->height>32768||v->capacity!=(s->scene==4||s->scene==28?256u:512u)||!v->count||v->count>v->capacity){c->ok=false;return;}
    if(c->read){s->loaded=true;v->entities=calloc(v->capacity,sizeof(*v->entities));s->owned_masks=calloc(v->capacity,sizeof(*s->owned_masks));s->kinds=calloc(v->capacity,1);s->visible=calloc(v->capacity,1);v->background=calloc(v->background_count?v->background_count:1,sizeof(*v->background));if(!v->entities||!s->owned_masks||!s->kinds||!s->visible||!v->background){c->ok=false;return;}}
    u64(c,&v->time_ms);for(unsigned j=0;j<8;j++){u32(c,&v->keys[j]);u32(c,&v->pressed_keys[j]);}
    u32(c,&v->input.held);u32(c,&v->input.pressed);u32(c,&v->input.released);uint32_t direction=v->input.direction;u32(c,&direction);if(c->read)v->input.direction=direction;boolean(c,&v->input.attached);if(direction>8)c->ok=false;
    for(unsigned j=0;j<WF_VM_SCENE_MAX_RULES;j++)boolean(c,&v->previous[j]);
    boolean(c,&t->combat);boolean(c,&t->full);if(!t->combat||!t->full||t->selection_index||t->pending_destruction)c->ok=false;
    for(unsigned j=0;j<624;j++)u32(c,&t->rng[j]);
    uint32_t rng=t->rng_index;u32(c,&rng);if(c->read)t->rng_index=rng;if(rng>624)c->ok=false;
    boolean(c,&t->stop_samples);i32(c,&t->music_repeat);u64(c,&t->music_end_ms);
    for(unsigned j=0;j<32;j++){i32(c,&t->voices[j].handle);u64(c,&t->voices[j].end_ms);boolean(c,&t->voices[j].active);if(t->voices[j].active&&(t->voices[j].handle<0||t->voices[j].handle>=37||!t->voices[j].end_ms))c->ok=false;}
    real(c,&t->camera_x);real(c,&t->camera_y);if(fabs(t->camera_x)>100000||fabs(t->camera_y)>100000)c->ok=false;
    for(unsigned j=0;j<64;j++)boolean(c,&t->groups[j]);
    for(unsigned j=0;j<WF_VM_SCENE_MAX_RULES;j++){boolean(c,&t->seen[j]);boolean(c,&t->once[j]);u64(c,&t->every[j]);}
    for(unsigned j=0;j<10;j++)for(unsigned k=0;k<8;k++)u64(c,&t->contact_overlap[j][k]);
    count(c,&t->surface_overlap_count,WF_TUTORIAL_MAX_SURFACE_CONTACTS);
    for(size_t j=0;j<t->surface_overlap_count&&c->ok;j++){WfTutorialSurfaceContact*p=t->surface_overlap+j;uint32_t r=p->rule,a=p->first,b=p->second;u32(c,&r);u32(c,&a);u32(c,&b);if(r>=WF_VM_SCENE_MAX_RULES||a>=v->count||(b!=v->capacity&&b>=v->count)||a==b)c->ok=false;if(c->read)*p=(WfTutorialSurfaceContact){(uint16_t)r,(uint16_t)a,(uint16_t)b};}
    i32(c,&t->pending_frame_handle);i32(c,&t->pending_frame_index);i32(c,&t->music_handle);i32(c,&t->music_command);i32(c,&t->error_rule);boolean(c,&t->ended);
    if(t->pending_frame_index < -1||t->pending_frame_index>=36||t->music_handle < -1||t->music_handle>=20||t->music_repeat<0||t->music_repeat>1)c->ok=false;
    for(size_t i=0;i<v->count&&c->ok;i++){
        entity(c,v->entities+i);if(c->read)s->owned_masks[i]=v->entities[i].mask.pixels;
        bytes(c,s->kinds+i,1);bytes(c,s->visible+i,1);if((s->kinds[i]!=2&&s->kinds[i]!=3&&s->kinds[i]!=7&&s->kinds[i]!=32)||s->visible[i]>1)c->ok=false;
        animation(c,t->animation+i);motion(c,t->motion+i);boolean(c,t->animating+i);bytes(c,t->ink_opacity+i,1);boolean(c,t->ink_override+i);i32(c,t->images+i);i32(c,t->order+i);u32(c,t->flash_interval+i);u32(c,t->flash_clock+i);
    }
    for(size_t i=0;i<v->background_count&&c->ok;i++)mask(c,(WfMask*)v->background+i);
    if(c->read)s->resume_paths=c->pool;
}
void wf_resume_free(WfResumeState*s){if(s){wf_tutorial_free(&s->area);memset(s,0,sizeof(*s));}}
static void payload(Codec*c,WfResumeState*s){
    i32(c,&s->kind);if(s->kind<0||s->kind>2){c->ok=false;return;}globals(c,&s->globals);
    count(c,&s->count,64);for(size_t i=0;i<s->count&&c->ok;i++){bytes(c,s->entries[i].filename,64);bytes(c,s->entries[i].group,64);bytes(c,s->entries[i].item,64);int value=(int)s->entries[i].value;i32(c,&value);if(c->read)s->entries[i].value=(int32_t)value;}
    if(s->kind==WF_RESUME_AREA)area(c,&s->area);
}
static uint32_t get32(const uint8_t*p){return(uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put32(uint8_t*p,uint32_t n){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(n>>(8*i));}
static bool bind_scene(WfTutorial*t){switch(t->scene.scene){
#define WF_BIND_CASE(n) case n:return wf_resume_bind_##n(t);
    WF_RESUME_SCENES(WF_BIND_CASE)
#undef WF_BIND_CASE
    default:return false;}}
bool wf_resume_eligible(const WfTutorial*t){
    if(!t||!t->scene.loaded||!t->full||!t->combat||t->selection_index||t->pending_destruction||!t->scene.vm.entities)return false;
    bool hero=false,life=false;for(size_t i=0;i<t->scene.vm.count;i++){const WfVmEntity*e=t->scene.vm.entities+i;if(e->object==80&&e->alive)hero=true;if(e->object==12&&e->counter>0)life=true;}return hero&&life;
}
bool wf_resume_encode(int kind,const WfTutorial*t,const WfSceneGlobals*g,const WfSaveStore*save,uint64_t sequence,uint8_t**out,size_t*bytes_out){
    if(!g||!save||!sequence||!out||!bytes_out||save->count>64||save->capacity>64||save->count>save->capacity||(save->count&&!save->entries)||(kind==1&&!wf_resume_eligible(t)))return false;
    uint8_t *check=malloc(WF_CHECKPOINT_MAX_BYTES);size_t check_bytes;bool valid=check&&wf_checkpoint_encode(save,1,check,WF_CHECKPOINT_MAX_BYTES,&check_bytes);free(check);if(!valid)return false;
    WfResumeState*s=calloc(1,sizeof(*s));if(!s)return false;s->kind=kind;s->globals=*g;s->count=save->count;if(save->count)memcpy(s->entries,save->entries,save->count*sizeof(*save->entries));if(t&&kind==1)s->area=*t;
    Codec measure={.ok=true};payload(&measure,s);uint8_t*raw=measure.ok?malloc(measure.at):NULL;
    Codec write={.data=raw,.size=measure.at,.ok=raw!=NULL};if(raw)payload(&write,s);free(s);if(!write.ok){free(raw);return false;}
    uLongf capacity=compressBound((uLong)write.at);uint8_t*data=malloc(48+capacity);if(!data){free(raw);return false;}
    int result=compress2(data+48,&capacity,raw,(uLong)write.at,1);if(result!=Z_OK||capacity+48>WF_RESUME_MAX_BYTES){free(raw);free(data);return false;}
    memset(data,0,48);memcpy(data,"WFRUN01",7);put32(data+8,1);put32(data+12,(uint32_t)write.at);put32(data+16,(uint32_t)capacity);put32(data+20,(uint32_t)crc32(0,raw,(uInt)write.at));put32(data+24,(uint32_t)sequence);put32(data+28,(uint32_t)(sequence>>32));put32(data+32,(uint32_t)crc32(0,data+48,(uInt)capacity));put32(data+44,(uint32_t)crc32(0,data,44));free(raw);*out=data;*bytes_out=48+capacity;return true;
}
bool wf_resume_decode(const uint8_t*data,size_t n,WfResumeState*out,uint64_t*sequence){
    if(!data||!out||!sequence||n<48||n>WF_RESUME_MAX_BYTES||memcmp(data,"WFRUN01\0",8)||get32(data+8)!=1||get32(data+16)!=n-48||get32(data+36)||get32(data+40)||get32(data+44)!=(uint32_t)crc32(0,data,44)||get32(data+32)!=(uint32_t)crc32(0,data+48,(uInt)n-48))return false;
    uint32_t length=get32(data+12);uint64_t seq=(uint64_t)get32(data+24)|(uint64_t)get32(data+28)<<32;if(length<4||length>RAW_LIMIT||!seq)return false;
    uint8_t*raw=malloc(length);WfResumeState*fresh=calloc(1,sizeof(*fresh));if(!raw||!fresh){free(raw);free(fresh);return false;}
    z_stream z={0};bool ok=inflateInit(&z)==Z_OK;if(ok){z.next_in=(Bytef*)data+48;z.avail_in=(uInt)n-48;z.next_out=raw;z.avail_out=length;int status=inflate(&z,Z_FINISH);ok=status==Z_STREAM_END&&z.total_in==n-48&&z.total_out==length;if(inflateEnd(&z)!=Z_OK)ok=false;}
    Codec c={.data=raw,.size=length,.read=true,.ok=ok};if(ok&&get32(data+20)==(uint32_t)crc32(0,raw,length))payload(&c,fresh);else c.ok=false;
    if(c.pool&&!fresh->area.scene.resume_paths)fresh->area.scene.resume_paths=c.pool;
    WfSaveStore store={.entries=fresh->entries,.count=fresh->count,.capacity=64};uint8_t*check=malloc(WF_CHECKPOINT_MAX_BYTES);size_t check_n;
    ok=c.ok&&c.at==length&&check&&wf_checkpoint_encode(&store,1,check,WF_CHECKPOINT_MAX_BYTES,&check_n)&&(fresh->kind!=1||(wf_resume_eligible(&fresh->area)&&bind_scene(&fresh->area)));free(check);free(raw);
    if(ok){wf_resume_free(out);*out=*fresh;*sequence=seq;}else wf_resume_free(fresh);free(fresh);return ok;
}
