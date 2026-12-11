#include "wf_tutorial.h"
#include "wf_scene_flow.h"
#include "wf_tutorial_display.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <limits.h>
#ifdef WF_HOST_PROFILE
#include <stdio.h>
#include <time.h>
static double profile_validation,profile_prepare,profile_events,profile_conditions,profile_actions,profile_motion,profile_capture;
static unsigned profile_ticks;
#define PROFILE_START(name) clock_t name=clock()
#define PROFILE_ADD(total,name) total+=1000.0*(clock()-name)/CLOCKS_PER_SEC
#else
#define PROFILE_START(name) ((void)0)
#define PROFILE_ADD(total,name) ((void)0)
#endif
#include "wf_script_types.h"
typedef struct {int id,group;const ScriptCondition *conditions;size_t condition_count;const ScriptAction *actions;size_t action_count;} ScriptRule;
typedef struct {int object,kind;bool visible;int direction,paragraphs;bool box;const WfAnimation *bank;size_t count;WfVmEntity prototype;WfMotion motion;bool local;} ScriptObject;
typedef struct {int handle;uint64_t duration_ms;} ScriptSound;
typedef struct {int image,w,h,hx,hy,ax,ay;const uint8_t *pixels,*box;size_t stride;} ScriptSprite;
#ifndef WF_SCENE_SCRIPT_DATA
#define WF_SCENE_SCRIPT_DATA "tutorial_script_data.h"
#define WF_SCENE_INDEX 28
#define WF_SCENE_WIDTH 640
#define WF_SCENE_HEIGHT 800
#define WF_SCENE_INITIAL_COUNT 189
#define WF_SCENE_GROUP_COUNT 18
#define WF_SCENE_LEGACY_CONTACTS 1
#endif
#ifndef WF_SCENE_CAPACITY
#define WF_SCENE_CAPACITY WF_VM_LARGE_MAX_ENTITIES
#endif
_Static_assert(WF_SCENE_CAPACITY<=WF_VM_SCENE_MAX_ENTITIES&&WF_SCENE_CAPACITY%64==0,"scene capacity");
#include WF_SCENE_SCRIPT_DATA
_Static_assert(sizeof(script_initial_groups)/sizeof(script_initial_groups[0])==WF_SCENE_GROUP_COUNT,"scene group count");
_Static_assert(sizeof(script_initial_objects)/sizeof(script_initial_objects[0])==WF_SCENE_INITIAL_COUNT,"scene initial count");
/* Python reference getrandbits/randrange: including singleton rejection draws.
 * State belongs to the whole-tick transaction; failed ticks consume nothing. */
static uint32_t random_word(WfTutorial *t){
    if(t->rng_index==624){for(unsigned i=0;i<624;i++){uint32_t y=(t->rng[i]&UINT32_C(0x80000000))|(t->rng[(i+1)%624]&UINT32_C(0x7fffffff));t->rng[i]=t->rng[(i+397)%624]^(y>>1)^((y&1)?UINT32_C(0x9908b0df):0);}t->rng_index=0;}
    uint32_t y=t->rng[t->rng_index++];y^=y>>11;y^=(y<<7)&UINT32_C(0x9d2c5680);y^=(y<<15)&UINT32_C(0xefc60000);return y^(y>>18);
}
static bool random_below(WfTutorial *t,uint32_t limit,uint32_t *out){
    if(!limit||t->rng_index>624)return false;
    unsigned bits=0;for(uint32_t n=limit;n;n>>=1)bits++;
    for(unsigned attempts=0;attempts<4096;attempts++){uint32_t n=random_word(t)>>(32-bits);if(n<limit){*out=n;return true;}}return false;
}
static bool random_direction(WfTutorial *t,uint32_t mask,int *out){
    unsigned count=0;for(unsigned i=0;i<32;i++)count+=(mask>>i)&1;
    uint32_t index;if(!random_below(t,count,&index))return false;
    for(int i=0;i<32;i++)if(mask&(UINT32_C(1)<<i)){if(!index){*out=i;return true;}index--;}
    return false;
}
/* Generator emits definitions in sorted object-ID order. */
static const ScriptObject *definition(int object){size_t lo=0,hi=sizeof(script_objects)/sizeof(script_objects[0]);while(lo<hi){size_t mid=lo+(hi-lo)/2;int id=script_objects[mid].object;if(id<object)lo=mid+1;else if(id>object)hi=mid;else return script_objects+mid;}return NULL;}
/* Constant image handles only; no animation/selection/RNG state is cached.
 * Direct slots cover the owner's image IDs; unknown/larger IDs retain lookup. */
static const ScriptSprite *sprite_cache[4096];
static const ScriptSprite *sprite(int image){if(image>=0&&image<4096&&sprite_cache[image])return sprite_cache[image];for(size_t i=0;i<sizeof(script_sprites)/sizeof(script_sprites[0]);i++)if(script_sprites[i].image==image){if(image>=0&&image<4096)sprite_cache[image]=script_sprites+i;return script_sprites+i;}return NULL;}
static const ScriptSound *sound(int handle){for(size_t i=0;i<sizeof(tutorial_sounds)/sizeof(tutorial_sounds[0]);i++)if(tutorial_sounds[i].handle==handle)return tutorial_sounds+i;return NULL;}
static const ScriptSound *music(int handle){for(size_t i=0;i<sizeof(script_music)/sizeof(script_music[0]);i++)if(script_music[i].handle==handle)return script_music+i;return NULL;}
bool wf_tutorial_full_camera(WfTutorial *t,double x,double y){
    if(!t||!t->scene.loaded||!t->scene.vm.entities||t->scene.vm.count>WF_SCENE_CAPACITY||t->scene.vm.capacity!=WF_SCENE_CAPACITY||!isfinite(x)||!isfinite(y)||x < -100000||x>100000||y < -100000||y>100000)return false;
    if(!t->full&&t->scene.vm.time_ms)return false;
    int old_x,old_y;if(!wf_tutorial_camera(t,&old_x,&old_y))return false;
    int left=(int)(x-160),top=(int)(y-100);left=left<0?0:left>WF_SCENE_WIDTH-320?WF_SCENE_WIDTH-320:left;top=top<0?0:top>WF_SCENE_HEIGHT-200?WF_SCENE_HEIGHT-200:top;
    int dx=left-old_x,dy=top-old_y;
    /* Validate every shift before mutating any object or the camera. */
    for(size_t i=0;i<t->scene.vm.count;i++){
        WfVmEntity *e=t->scene.vm.entities+i;const ScriptObject *d=definition(e->object);if(!d)return false;
        if(e->alive&&d->local&&(!isfinite(e->x)||!isfinite(e->y)||e->x+dx < -100000||e->x+dx>100000||e->y+dy < -100000||e->y+dy>100000))return false;
    }
    for(size_t i=0;i<t->scene.vm.count;i++){WfVmEntity *e=t->scene.vm.entities+i;if(e->alive&&definition(e->object)->local){e->x+=dx;e->y+=dy;}}
    t->camera_x=x;t->camera_y=y;t->full=true;return true;
}
static bool sample_play(WfTutorial *t,int handle,unsigned flags){
    if(flags>1)return false; /* Only original0/Uninterruptible1 is admitted. */
    const ScriptSound *s=sound(handle);
    if(!s||!s->duration_ms||t->scene.vm.time_ms>UINT64_MAX-s->duration_ms)return false;
    size_t channel=0;while(channel<32&&t->voices[channel].active)channel++;if(channel==32)channel=0;
    t->voices[channel].handle=handle;t->voices[channel].end_ms=t->scene.vm.time_ms+s->duration_ms;t->voices[channel].active=true;return true;
}
static bool matches(const WfVmEntity *e,int object){if(object<32768)return e->object==object;for(unsigned i=0;i<e->qualifier_count;i++)if(e->qualifiers[i]==((unsigned)object&32767))return true;return false;}
/* Index membership, not event selection: dead explicit parents remain members.
 * Slot bits enumerate in original creation order. Each transaction rebuilds
 * from the actual entities (including caller-modified qualifiers), then appends
 * creations and updates the live snapshot on destruction. Overflow falls back
 * to the original scan, without rejecting or changing a source event. */
#define SELECTION_BUCKETS 512
typedef struct {int object;bool used;uint64_t slots[WF_SCENE_CAPACITY/64];} Membership;
typedef struct {Membership entries[SELECTION_BUCKETS];bool alive[WF_SCENE_CAPACITY];} SelectionIndex;
static Membership *membership(SelectionIndex *index,int object,bool insert){
    if(object>=32768)object=32768|(object&32767);
    unsigned start=(uint32_t)object*UINT32_C(2654435761)&(SELECTION_BUCKETS-1);
    for(unsigned n=0;n<SELECTION_BUCKETS;n++){
        Membership *entry=index->entries+((start+n)&(SELECTION_BUCKETS-1));
        if(entry->used){if(entry->object==object)return entry;}
        else {if(!insert)return NULL;entry->used=true;entry->object=object;return entry;}
    }return NULL;
}
static void index_append(WfTutorial *t,size_t slot){
    SelectionIndex *index=t->selection_index;if(!index)return;
    const WfVmEntity *e=t->scene.vm.entities+slot;index->alive[slot]=e->alive;
    for(unsigned n=0;n<=e->qualifier_count;n++){
        if(n?e->qualifiers[n-1]>=32768:e->object>=32768)continue;
        int object=n?(int)(32768u|e->qualifiers[n-1]):e->object;
        Membership *entry=membership(index,object,true);
        if(!entry){t->selection_index=NULL;return;}
        entry->slots[slot/64]|=UINT64_C(1)<<(slot%64);
    }
}
static size_t matching_slot(const WfTutorial *t,int object,size_t from){
    const SelectionIndex *index=t->selection_index;
    if(index){
        const Membership *entry=membership((SelectionIndex *)index,object,false);if(!entry)return t->scene.vm.count;
        for(size_t word=from/64;word<WF_SCENE_CAPACITY/64;word++){
            uint64_t bits=entry->slots[word];if(word==from/64)bits&=UINT64_MAX<<(from%64);
            if(bits)return word*64+(unsigned)__builtin_ctzll(bits);
        }return t->scene.vm.count;
    }
    for(size_t i=from;i<t->scene.vm.count;i++)if(matches(t->scene.vm.entities+i,object))return i;
    return t->scene.vm.count;
}
static void index_build(WfTutorial *t,SelectionIndex *index){
#ifdef WF_VM_LINEAR_SELECTION
    (void)index;t->selection_index=NULL;
#else
    t->selection_index=index;for(size_t i=0;i<t->scene.vm.count;i++)index_append(t,i);
#endif
}
static bool event_readable(const WfTutorial *t,size_t slot){return t->scene.vm.entities[slot].alive||(t->full&&t->pending_destruction&&t->pending_destruction[slot]);}
static void destroy_slot(WfTutorial *t,size_t slot){
    if(t->full&&t->pending_destruction&&t->scene.vm.entities[slot].alive)t->pending_destruction[slot]=t->pending_destruction[WF_SCENE_CAPACITY]=true;
    t->scene.vm.entities[slot].alive=false;if(t->selection_index)((SelectionIndex *)t->selection_index)->alive[slot]=false;
}
static bool refresh(WfTutorial *t,size_t slot,bool advance){
    WfVmEntity *e=t->scene.vm.entities+slot;const ScriptObject *d=definition(e->object);if(!d)return false;
    if(d->kind!=2)return true;
    WfAnimationState next=t->animation[slot];next.animation=e->animation;next.frame=e->frame;next.playing=advance&&t->animating[slot];
    int image=wf_animation_step(d->bank,d->count,&next);const ScriptSprite *s=sprite(image);if(!s)return false;
    if(advance){next.playing=t->animating[slot];t->animation[slot]=next;e->animation=next.animation;e->frame=next.frame;e->animation_finished=next.finished;}
    t->images[slot]=image;e->mask=(WfMask){.width=s->w,.height=s->h,.pixels=d->box?s->box:s->pixels,.stride=s->stride};e->mask_offset_x=-s->hx;e->mask_offset_y=-s->hy;return true;
}
static bool motion_init(WfTutorial *t,size_t slot,const ScriptObject *d){t->motion[slot]=d->motion;t->motion[slot].x=(int)t->scene.vm.entities[slot].x;t->motion[slot].y=(int)t->scene.vm.entities[slot].y;return d->motion.type!=5||!d->motion.moving||wf_path_enter(t->motion+slot,0);}
void wf_tutorial_free(WfTutorial *t){if(!t)return;wf_large_scene_free(&t->scene);memset(t,0,sizeof(*t));}
bool wf_tutorial_enter(WfTutorial *t,const char *path,const WfSceneGlobals *globals,const WfInput *held,int music){
    if(!t||music < -1)return false;
    WfTutorial *n=calloc(1,sizeof(*n));if(!n)return false;
    bool ok=wf_large_scene_load_capacity(&n->scene,path,globals,held,WF_SCENE_INDEX,WF_SCENE_WIDTH,WF_SCENE_HEIGHT,WF_SCENE_CAPACITY);
    if(ok)ok=n->scene.vm.count==sizeof(script_initial_objects)/sizeof(script_initial_objects[0]);
    for(size_t i=0;i<n->scene.vm.count&&ok;i++){
        n->ink_opacity[i]=255;
        WfVmEntity *e=n->scene.vm.entities+i;const ScriptObject *d=definition(e->object);
        ok=d&&e->object==script_initial_objects[i]&&n->scene.kinds[i]==d->kind;
        if(ok){n->animating[i]=true;wf_animation_init(n->animation+i);if(d->kind==2)n->animation[i].loops=-1;n->animation[i].direction=d->direction;n->order[i]=(int)i;ok=motion_init(n,i,d)&&refresh(n,i,false);}
    }
    if(ok){memcpy(n->rng,tutorial_rng_seed,sizeof(n->rng));n->rng_index=624;memcpy(n->groups,script_initial_groups,sizeof(script_initial_groups));n->camera_x=160;n->camera_y=100;n->pending_frame_handle=n->pending_frame_index=-1;n->music_handle=music;n->music_command=-1;wf_tutorial_free(t);*t=*n;}
    else wf_tutorial_free(n);
    free(n);return ok;
}
static bool compare(double left,double right,int mode,bool *pass){if(!isfinite(left)||!isfinite(right)||mode<0||mode>5)return false;*pass=mode==0?left==right:mode==1?left!=right:mode==2?left<=right:mode==3?left<right:mode==4?left>=right:left>right;return true;}
static bool expression(WfTutorial *t,const bool *selected,WfExpression expr,int current,double *out){
    if(!expr.tokens||!expr.count||expr.count>32)return false;
    double stack[32];size_t depth=0;
    for(size_t k=0;k<expr.count;k++){
        WfExprToken token=expr.tokens[k];double v;
        if(token.op==WF_E_NUMBER)v=token.value;
        else if(token.op==WF_E_ALT||token.op==WF_E_COUNTER||token.op==WF_E_X||token.op==WF_E_Y||token.op==100){
            if(token.op==WF_E_ALT&&(token.index<0||token.index>=32))return false;
            int slot=current;
            if(slot<0||!matches(t->scene.vm.entities+slot,token.object)){slot=-1;for(size_t i=matching_slot(t,token.object,0);i<t->scene.vm.count;i=matching_slot(t,token.object,i+1))if(selected[i]&&event_readable(t,i)){slot=(int)i;break;}}
            if(slot<0){if(!t->full||(token.op!=WF_E_X&&token.op!=WF_E_Y&&token.op!=100))return false;v=0;}
            else{const WfVmEntity *e=t->scene.vm.entities+slot;v=token.op==WF_E_ALT?e->values[token.index]:token.op==WF_E_COUNTER?e->counter:token.op==WF_E_X?e->x:token.op==WF_E_Y?e->y:trunc(e->y)+e->mask_offset_y;}
        }else if(token.op==101){
            if(!depth||stack[depth-1]<1||stack[depth-1]>UINT32_MAX)return false;
            uint32_t value;if(!random_below(t,(uint32_t)stack[--depth],&value))return false;v=value;
        }else if(token.op>=WF_E_ADD&&token.op<=WF_E_DIV){
            if(depth<2)return false;
            double right=stack[--depth],left=stack[--depth];if(token.op==WF_E_DIV&&right==0)return false;
            v=token.op==WF_E_ADD?left+right:token.op==WF_E_SUB?left-right:token.op==WF_E_MUL?left*right:left/right;
        }else return false;
        if(!isfinite(v)||depth>=32)return false;
        stack[depth++]=v;
    }
    if(depth!=1)return false;
    *out=stack[0];return true;
}
static bool shape(const WfVmEntity *e,WfMask *out){
    if(!isfinite(e->x)||!isfinite(e->y)||e->x < -100000||e->x>100000||e->y < -100000||e->y>100000||e->mask_offset_x < -100000||e->mask_offset_x>100000||e->mask_offset_y < -100000||e->mask_offset_y>100000||e->mask.width<0||e->mask.width>4096||e->mask.height<0||e->mask.height>4096||e->mask.stride<((size_t)e->mask.width+7)/8||e->mask.stride>4096||(e->mask.width&&e->mask.height&&!e->mask.pixels))return false;
    *out=e->mask;out->x=(int)e->x+e->mask_offset_x;out->y=(int)e->y+e->mask_offset_y;return true;
}
static bool object_inactive(const WfTutorial *t,size_t slot,bool *inactive){
    *inactive=false;if(!t->full||!wf_object_manual_sleep(t->scene.vm.entities[slot].object))return true;
    WfMask bounds;int x,y;if(!shape(t->scene.vm.entities+slot,&bounds)||!wf_tutorial_camera(t,&x,&y))return false;
    /* Original320x200 viewport plus64 horizontal/16 vertical pixels.
     * Boundary contact stays awake; source events are never disabled. */
    *inactive=bounds.x>x+320+64||bounds.y>y+200+16||bounds.x+bounds.width<x-64||bounds.y+bounds.height<y-16;return true;
}
static bool far_projectile(const WfTutorial *t,size_t slot,bool *outside){
    *outside=false;if(!t->full||!t->motion[slot].projectile||!wf_object_auto_kill(t->scene.vm.entities[slot].object))return true;
    WfMask b;if(!shape(t->scene.vm.entities+slot,&b))return false;
    /* Inspected dimension-extended world margins, not the camera or a TTL.
     * Only launched instances; static templates and NeverKill stay untouched. */
    *outside=b.x < -480-b.width||b.y < -300-b.height||b.x+b.width>WF_SCENE_WIDTH+480+b.width||b.y+b.height>WF_SCENE_HEIGHT+300+b.height;return true;
}
static bool collision_shape(const WfTutorial *t,size_t slot,WfMask *out){
    const WfVmEntity *e=t->scene.vm.entities+slot;
    if(t->combat&&(t->scene.kinds[slot]==3||t->scene.kinds[slot]==7)){
        WfRect b;if(!wf_tutorial_display_bounds(e,t->images[slot],&b)||b.width<0||b.width>512||b.height<0||b.height>512)return false;
        *out=(WfMask){b.x,b.y,b.width,b.height,tutorial_rectangle,64};return true;
    }return shape(e,out);
}
static bool surface_contact(WfTutorial *t,const ScriptCondition *c,int id,bool *selected,bool *pass){
    WfTutorialSurfaceContact now[WF_TUTORIAL_MAX_SURFACE_CONTACTS];size_t used=0;
    bool kept[WF_SCENE_CAPACITY]={0},partners[WF_SCENE_CAPACITY]={0};
    for(size_t i=matching_slot(t,c->object,0);i<t->scene.vm.count;i=matching_slot(t,c->object,i+1))if(selected[i]&&t->scene.vm.entities[i].alive){
        WfMask first;if(!collision_shape(t,i,&first))return false;
        for(size_t j=c->code==-13?WF_SCENE_CAPACITY:0;j<=(c->code==-13?WF_SCENE_CAPACITY:t->scene.vm.count-1);j++){
            bool hit=false;
            if(j==WF_SCENE_CAPACITY){for(size_t b=0;b<t->scene.vm.background_count;b++)hit|=wf_masks_overlap(&first,t->scene.vm.background+b);}
            else if(i!=j&&selected[j]&&t->scene.vm.entities[j].alive&&matches(t->scene.vm.entities+j,c->index)){WfMask second;if(!collision_shape(t,j,&second))return false;hit=wf_masks_overlap(&first,&second);}
            if(!hit)continue;
            if(used==WF_TUTORIAL_MAX_SURFACE_CONTACTS)return false;
            now[used++]=(WfTutorialSurfaceContact){(uint16_t)id,(uint16_t)i,(uint16_t)j};bool old=false;
            for(size_t k=0;k<t->surface_overlap_count;k++){const WfTutorialSurfaceContact *p=t->surface_overlap+k;if(p->rule==id&&p->first==i&&p->second==j){old=true;break;}}
            if(!old){kept[i]=true;if(j<WF_SCENE_CAPACITY)partners[j]=true;*pass=true;}
        }
    }
    size_t other=0;for(size_t k=0;k<t->surface_overlap_count;k++)if(t->surface_overlap[k].rule!=id)t->surface_overlap[other++]=t->surface_overlap[k];
    if(used>WF_TUTORIAL_MAX_SURFACE_CONTACTS-other)return false;
    memcpy(t->surface_overlap+other,now,used*sizeof(*now));t->surface_overlap_count=other+used;
    for(size_t i=0;i<t->scene.vm.count;i++){if(matches(t->scene.vm.entities+i,c->object))selected[i]=kept[i];if(c->code==-14&&matches(t->scene.vm.entities+i,c->index))selected[i]=partners[i];}
    return true;
}
static bool data_predicate(const ScriptCondition *c){return(c->type==2&&(c->code==-27||c->code==-1||c->code==-2||c->code==-3||c->code==-8||c->code==-21||c->code==-15))||(c->type==7&&c->code==-81)||((c->type==2||c->type==7)&&(c->code==-16||c->code==-17||c->code==-22));}
static bool condition(WfTutorial *t,const WfSceneGlobals *globals,const ScriptCondition *c,int id,bool *selected,const WfTutorialContact *contacts,size_t count,bool automatic,bool interaction,bool *pass){
    *pass=false;
    if(c->type==2&&c->code==-13)return interaction&&surface_contact(t,c,id,selected,pass);
    if(c->type==2&&(c->code==-4||c->code==-23)){
        bool kept[WF_SCENE_CAPACITY]={0},partners[WF_SCENE_CAPACITY]={0};
        for(size_t i=matching_slot(t,c->object,0);i<t->scene.vm.count;i=matching_slot(t,c->object,i+1))if(selected[i]&&t->scene.vm.entities[i].alive){
            WfMask first;if(!collision_shape(t,i,&first))return false;bool hit=false;
            if(c->code==-23){for(size_t j=0;j<t->scene.vm.background_count;j++)hit|=wf_masks_overlap(&first,t->scene.vm.background+j);}
            else for(size_t j=matching_slot(t,c->index,0);j<t->scene.vm.count;j=matching_slot(t,c->index,j+1))if(i!=j&&selected[j]&&t->scene.vm.entities[j].alive){
                WfMask second;if(!collision_shape(t,j,&second))return false;
                if(wf_masks_overlap(&first,&second)){hit=true;partners[j]=true;}
            }
            kept[i]=hit!=c->negated;*pass|=kept[i];
        }
        for(size_t i=0;i<t->scene.vm.count;i++){if(matches(t->scene.vm.entities+i,c->object))selected[i]=kept[i];if(c->code==-4&&!c->negated&&matches(t->scene.vm.entities+i,c->index))selected[i]=partners[i];}
        return true;
    }
    if(c->type==2&&c->code==-14){
        bool kept[WF_SCENE_CAPACITY]={0},partners[WF_SCENE_CAPACITY]={0};
        if(automatic){
            size_t index=0;while(WF_SCENE_LEGACY_CONTACTS&&index<10&&script_contact_rules[index]!=id)index++;if(!WF_SCENE_LEGACY_CONTACTS||index==10)return interaction&&surface_contact(t,c,id,selected,pass);if(c->object!=80)return false;
            int hero=-1;for(size_t i=matching_slot(t,80,0);i<t->scene.vm.count;i=matching_slot(t,80,i+1))if(t->scene.vm.entities[i].alive){if(hero>=0)return false;hero=(int)i;}
            uint64_t now[WF_VM_SCENE_MAX_ENTITIES/64]={0};
            if(hero>=0&&selected[hero]){
                WfMask first;if(!shape(t->scene.vm.entities+hero,&first))return false;
                for(size_t j=matching_slot(t,c->index,0);j<t->scene.vm.count;j=matching_slot(t,c->index,j+1))if(j!=(size_t)hero&&selected[j]&&t->scene.vm.entities[j].alive){
                    WfMask second;if(!shape(t->scene.vm.entities+j,&second))return false;
                    uint64_t bit=UINT64_C(1)<<(j%64);
                    if(wf_masks_overlap(&first,&second)){now[j/64]|=bit;if(!(t->contact_overlap[index][j/64]&bit)){kept[hero]=partners[j]=true;*pass=true;}}
                }
            }
            memcpy(t->contact_overlap[index],now,sizeof(now));
        }
        for(size_t i=0;i<count;i++)if(contacts[i].rule==id){
            size_t a=contacts[i].first,b=contacts[i].second;WfVmEntity *first=t->scene.vm.entities+a,*second=t->scene.vm.entities+b;
            if(!selected[a]||!selected[b]||!first->alive||!second->alive||!matches(first,c->object)||!matches(second,c->index))continue;
            WfMask x,y;if(!shape(first,&x)||!shape(second,&y))return false;
            if(wf_masks_overlap(&x,&y)){kept[a]=partners[b]=true;*pass=true;}
        }
        for(size_t i=0;i<t->scene.vm.count;i++){if(matches(t->scene.vm.entities+i,c->object))selected[i]=kept[i];if(matches(t->scene.vm.entities+i,c->index))selected[i]=partners[i];}return true;
    }
    if(c->type==2&&c->code==-34){
        size_t candidates[WF_SCENE_CAPACITY],n=0;for(size_t i=matching_slot(t,c->object,0);i<t->scene.vm.count;i=matching_slot(t,c->object,i+1))if(selected[i]&&t->scene.vm.entities[i].alive)candidates[n++]=i;
        if(!n)return true;
        uint32_t chosen;if(!random_below(t,(uint32_t)n,&chosen))return false;
        for(size_t i=0;i<n;i++)selected[candidates[i]]=i==chosen;
        *pass=true;return true;
    }
    bool per_object=data_predicate(c);
    double v=0;if(!per_object&&!expression(t,selected,c->expression,-1,&v))return false;
    if(c->type==2&&c->code==-32){size_t live=0;for(size_t i=matching_slot(t,c->object,0);i<t->scene.vm.count;i=matching_slot(t,c->object,i+1))if(t->scene.vm.entities[i].alive)live++;if(!compare((double)live,v,c->comparison,pass))return false;if(c->negated)*pass=!*pass;return true;}
    if(c->type==-3&&c->code==-1){*pass=t->scene.vm.time_ms==0;return true;}
    if(c->type==-2&&c->code==-1){if(!t->full||v<0||v>INT_MAX||floor(v)!=v)return false;*pass=true;for(size_t i=0;i<32;i++)if(t->voices[i].active&&t->voices[i].handle==(int)v&&t->scene.vm.time_ms<t->voices[i].end_ms)*pass=false;return true;}
    if(c->type==-2&&c->code==-2){if(!t->full||v<0||v>INT_MAX||floor(v)!=v)return false;*pass=t->music_handle!=(int)v||(t->music_repeat==1&&t->scene.vm.time_ms>=t->music_end_ms);return true;}
    if(c->type==-1&&c->code==-7){*pass=true;return true;}
    if(c->type==-1&&c->code==-1){*pass=true;return true;}
    if(c->type==-1&&c->code==-6){*pass=!t->once[id];return true;}
    if(c->type==-1&&c->code==-8){if(c->index<0||c->index>=64)return false;return compare(globals->system[c->index],v,c->comparison,pass);}
    if(c->type==-4){
        if(v<0||v>UINT32_MAX||floor(v)!=v)return false;
        uint64_t limit=(uint64_t)v;
        if(c->code==-1)*pass=t->scene.vm.time_ms>=limit;
        else if(c->code==-2)*pass=t->scene.vm.time_ms<=limit;
        else if(c->code==-3){bool crossed=t->scene.vm.time_ms>=limit;*pass=crossed&&!t->seen[id];if(crossed)t->seen[id]=true;}
        else if(c->code==-4){if(!limit||t->every[id]>t->scene.vm.time_ms)return false;*pass=t->scene.vm.time_ms-t->every[id]>=limit;}
        else return false;
        return true;
    }
    if(c->type==-6&&(c->code==-1||c->code==-2)){if(v<0||v>=256||floor(v)!=v)return false;*pass=((((c->code==-1?t->scene.vm.pressed_keys:t->scene.vm.keys)[(int)v/32]&(UINT32_C(1)<<((int)v%32)))!=0)!=c->negated);return true;}
    if(c->type==32&&c->code==-85){if(v<1||v>32||floor(v)!=v)return false;*pass=wf_input_pressed(&t->scene.vm.input,1,(unsigned)v);return true;}
    if(c->type==32&&c->code==-87){if(v<1||v>32||floor(v)!=v)return false;*pass=wf_input_released(&t->scene.vm.input,1,(unsigned)v);return true;}
    if(c->type==32&&c->code==-98){if(v<0||v>8||floor(v)!=v)return false;*pass=(t->scene.vm.input.attached&&t->scene.vm.input.direction==(unsigned)v)!=c->negated;return true;}
    if(c->type==2&&c->code==-30){
        size_t n=0;for(size_t i=matching_slot(t,c->object,0);i<t->scene.vm.count;i=matching_slot(t,c->object,i+1)){const WfVmEntity *e=t->scene.vm.entities+i;if(selected[i]&&e->alive&&c->extra[0]<=e->x&&e->x<c->extra[2]&&c->extra[1]<=e->y&&e->y<c->extra[3])n++;}
        return compare((double)n,v,c->comparison,pass);
    }
    if(per_object){
        for(size_t i=matching_slot(t,c->object,0);i<t->scene.vm.count;i=matching_slot(t,c->object,i+1))if(selected[i]&&event_readable(t,i)){
            const WfVmEntity *e=t->scene.vm.entities+i;bool match;
            if(!expression(t,selected,c->expression,(int)i,&v))return false;
            if(c->type==2&&c->code==-27&&(c->index<0||c->index>=32))return false;
            if(c->code==-22){WfRect bounds;int x,y;if(v<INT_MIN||v>INT_MAX||!wf_tutorial_camera(t,&x,&y)||!wf_tutorial_display_bounds(e,t->images[i],&bounds))return false;match=wf_near_border(bounds,(WfRect){x,y,320,200},(int)v);}
            else if(c->code==-21)match=t->motion[i].type==5&&t->motion[i].finished_pulse;
            else if(c->code==-15){if(!compare(t->motion[i].speed,v,c->comparison,&match))return false;}
            else if(c->code==-2)match=e->animation_finished&&e->animation==v;
            else if(c->code==-3)match=e->animation==v;
            else if(c->code==-8){if(v<INT32_MIN||v>UINT32_MAX||floor(v)!=v)return false;match=c->extra[0]?(((uint32_t)(int64_t)v)&(UINT32_C(1)<<t->animation[i].direction))!=0:t->animation[i].direction==v;}
            else if(c->code==-16||c->code==-17){if(!compare(c->code==-16?e->y:e->x,v,c->comparison,&match))return false;}
            else if(!compare(c->type==7?e->counter:c->code==-1?e->frame:e->values[c->index],v,c->comparison,&match))return false;
            if(c->negated)match=!match;
            selected[i]=match;*pass|=match;
        }return true;
    }
    return false;
}
static bool position(WfTutorial *t,const bool *selected,const ScriptAction *a,int current,double *x,double *y){
    *x=a->extra[1];*y=a->extra[2];
    if(a->extra[0]!=65535){
        int slot=current;
        if(slot<0||!matches(t->scene.vm.entities+slot,a->extra[0])){slot=-1;for(size_t i=matching_slot(t,a->extra[0],0);i<t->scene.vm.count;i=matching_slot(t,a->extra[0],i+1))if(selected[i]&&t->scene.vm.entities[i].alive){slot=(int)i;break;}}
        if(slot<0)return false;
        WfVmEntity *e=t->scene.vm.entities+slot;*x+=e->x;*y+=e->y;
        if(a->extra[3]&2){const ScriptSprite *s=sprite(t->images[slot]);if(!s)return false;*x+=s->ax-s->hx;*y+=s->ay-s->hy;}
    }
    return isfinite(*x)&&isfinite(*y)&&*x>=-100000&&*x<=100000&&*y>=-100000&&*y<=100000;
}
static bool front_order(const WfTutorial *t,int *order){int maximum=-1;for(size_t i=0;i<t->scene.vm.count;i++)if(t->scene.vm.entities[i].alive&&t->order[i]>maximum)maximum=t->order[i];if(maximum==INT_MAX)return false;*order=maximum+1;return true;}
static bool back_order(const WfTutorial *t,int *order){int minimum=0;bool found=false;for(size_t i=0;i<t->scene.vm.count;i++)if(t->scene.vm.entities[i].alive&&(!found||t->order[i]<minimum)){minimum=t->order[i];found=true;}if(minimum==INT_MIN)return false;*order=minimum-1;return true;}
static bool shared_object(int object){
#ifdef WF_VM_STRICT_GLOBAL_WRITES
    (void)object;return true;
#else
    return wf_scene_globals_is_shared(object);
#endif
}
/* The outer tick validates/captures the store before executing any event.
 * Local objects cannot read/write that store. Keep public restore/publish APIs
 * fully validating; omit only these redundant calls for known LOCAL objects. */
static bool restore_created(WfTutorial *t,WfSceneGlobals *globals,WfVmEntity *e){WfVm vm={.entities=e,.count=1,.capacity=1};return !t->full||!shared_object(e->object)||wf_scene_globals_restore(globals,&vm);}
static bool create(WfTutorial *t,WfSceneGlobals *globals,const ScriptAction *a,bool *selected){
    const ScriptObject *d=definition(a->index);if(!d)return false;size_t parents[WF_SCENE_CAPACITY],n=0,old_count=t->scene.vm.count;
    if(a->extra[0]==65535)parents[n++]=WF_SCENE_CAPACITY;
    else for(size_t i=matching_slot(t,a->extra[0],0);i<old_count;i=matching_slot(t,a->extra[0],i+1))if(selected[i])parents[n++]=i;
    if(n>t->scene.vm.capacity-old_count)return false;
    for(size_t i=0;i<n;i++){
        size_t slot=t->scene.vm.count;int order;if(!front_order(t,&order))return false;
        WfVmEntity *e=t->scene.vm.entities+slot;*e=d->prototype;
        if(!restore_created(t,globals,e))return false;
        if(!position(t,selected,a,parents[i]==WF_SCENE_CAPACITY?-1:(int)parents[i],&e->x,&e->y))return false;
        t->scene.vm.count++;index_append(t,slot);t->order[slot]=order;t->flash_clock[slot]=t->flash_interval[slot]=0;t->ink_opacity[slot]=255;t->ink_override[slot]=false;
        t->scene.kinds[slot]=(uint8_t)d->kind;t->scene.visible[slot]=d->visible;t->animating[slot]=true;wf_animation_init(t->animation+slot);if(d->kind==2)t->animation[slot].loops=-1;t->animation[slot].direction=d->direction;
        if(!motion_init(t,slot,d)||!refresh(t,slot,false))return false;
    }
    for(size_t i=matching_slot(t,a->index,0);i<t->scene.vm.count;i=matching_slot(t,a->index,i+1))selected[i]=i>=old_count;
    return true;
}
static bool shoot(WfTutorial *t,WfSceneGlobals *globals,const ScriptAction *a,bool *selected){
    bool aimed=a->code==30;int speed=aimed?a->extra[0]:a->extra[1];
    const ScriptObject *d=definition(a->index);if(!d||d->kind!=2||speed<0||speed>10000)return false;
    if(aimed&&t->full&&a->extra[1]!=65535){bool found=false;for(size_t i=matching_slot(t,a->extra[1],0);i<t->scene.vm.count;i=matching_slot(t,a->extra[1],i+1))if(selected[i]&&t->scene.vm.entities[i].alive)found=true;if(!found)return true;}
    size_t parents[WF_SCENE_CAPACITY],n=0,old_count=t->scene.vm.count;
    /* Deferred destroyed parents remain available, as in original source model. */
    for(size_t i=matching_slot(t,a->object,0);i<old_count;i=matching_slot(t,a->object,i+1))if(selected[i])parents[n++]=i;
    if(n>t->scene.vm.capacity-old_count)return false;
    for(size_t p=0;p<n;p++){
        size_t parent=parents[p],slot=t->scene.vm.count;const ScriptSprite *s=sprite(t->images[parent]);int order,direction;
        if(!s||!front_order(t,&order))return false;
        WfVmEntity *e=t->scene.vm.entities+slot;*e=d->prototype;e->x=t->scene.vm.entities[parent].x+s->ax-s->hx;e->y=t->scene.vm.entities[parent].y+s->ay-s->hy;
        if(aimed){
            ScriptAction target={.extra={a->extra[1],a->extra[2],a->extra[3],8}};double x,y;
            if(!position(t,selected,&target,(int)parent,&x,&y))return false;
            /* Aim from the launch action point; no random direction draw. */
            double angle=atan2(e->y-y,x-e->x);if(angle<0)angle+=6.2831853071795864769;
            direction=(int)(angle*32/6.2831853071795864769)&31;
        }else if(!random_direction(t,(uint32_t)a->extra[0],&direction))return false;
        if(!restore_created(t,globals,e))return false;
        t->scene.vm.count++;index_append(t,slot);t->scene.kinds[slot]=2;t->scene.visible[slot]=d->visible;t->order[slot]=order;t->animating[slot]=true;t->ink_opacity[slot]=255;t->ink_override[slot]=false;
        wf_animation_init(t->animation+slot);t->animation[slot].loops=-1;t->animation[slot].direction=direction;
        t->motion[slot]=(WfMotion){.x=(int)e->x,.y=(int)e->y,.type=4,.direction=direction,.speed=speed,.max_speed=speed,.moving=true,.projectile=true};
        if(!refresh(t,slot,false))return false;
    }
    for(size_t i=matching_slot(t,a->index,0);i<t->scene.vm.count;i=matching_slot(t,a->index,i+1))selected[i]=i>=old_count;
    return true;
}
static bool action(WfTutorial *t,WfSceneGlobals *globals,const ScriptAction *a,bool *selected){
    if(a->type==-5&&a->code==0)return create(t,globals,a,selected);
    if(a->type==2&&(a->code==29||a->code==30))return shoot(t,globals,a,selected);
    if(a->type==-6&&a->code==0)return true; /* HideCursor: no mouse cursor on 3DS. */
    /* No selected live target means no object action and no expression read.
     * In particular rule944 destroys all119s before945's Y(119)-1 action. */
    double v=0;if(a->type<0&&!expression(t,selected,a->expression,-1,&v))return false;
    if(a->type==-3&&a->code==7){double x,y;if(!position(t,selected,a,-1,&x,&y))return false;if(t->full)return wf_tutorial_full_camera(t,x,y);t->camera_x=x;t->camera_y=y;return true;}
    if(a->type==-3&&(a->code==8||a->code==9)){if(v < -100000||v>100000)return false;if(t->full)return wf_tutorial_full_camera(t,a->code==8?v:t->camera_x,a->code==9?v:t->camera_y);if(a->code==8)t->camera_x=v;else t->camera_y=v;return true;}
    if(a->type==-1&&(a->code==6||a->code==7)){if(v<0||v>=WF_SCENE_GROUP_COUNT||floor(v)!=v)return false;t->groups[(int)v]=a->code==6;return true;}
    if(a->type==-3&&a->code==2){if(v<0||v>INT_MAX||floor(v)!=v||!wf_scene_resolve_handle((int)v,&t->pending_frame_index))return false;t->pending_frame_handle=(int)v;return true;}
    if(a->type==-3&&a->code==4){t->ended=true;return true;}
    if(a->type==-3&&a->code==6){if(!wf_scene_raw_handle(t->scene.scene,&t->pending_frame_handle))return false;t->pending_frame_index=t->scene.scene;return true;}
    if(a->type==-2&&(a->code==5||a->code==2)){if(v<0||v>INT_MAX||floor(v)!=v)return false;const ScriptSound *m=music((int)v);if(!m||t->scene.vm.time_ms>UINT64_MAX-m->duration_ms||!wf_audio_command(&t->scene.vm.audio,WF_AUDIO_MUSIC,(int)v,0,a->code==2?1:0))return false;t->music_repeat=a->code==2?1:0;t->music_end_ms=t->music_repeat?t->scene.vm.time_ms+m->duration_ms:0;t->music_handle=t->music_command=(int)v;return true;}
    if(a->type==-2&&a->code==3){if(!wf_audio_command(&t->scene.vm.audio,WF_AUDIO_STOP_MUSIC,0,0,0))return false;t->music_handle=-1;t->music_command=-2;t->music_repeat=0;t->music_end_ms=0;return true;}
    if(a->type==-2&&a->code==1){if(!wf_audio_command(&t->scene.vm.audio,WF_AUDIO_STOP_SAMPLES,0,0,0))return false;t->stop_samples=true;if(t->full)memset(t->voices,0,sizeof(t->voices));return true;}
    if(a->type==-2&&a->code==0){if(v<0||v>INT_MAX||floor(v)!=v||t->scene.vm.sample_count>=32||(t->full&&!sample_play(t,(int)v,(unsigned)a->index))||!wf_audio_command(&t->scene.vm.audio,WF_AUDIO_SAMPLE,(int)v,(unsigned)a->index,1))return false;size_t slot=t->scene.vm.sample_count++;t->scene.vm.samples[slot]=(int)v;t->scene.vm.sample_flags[slot]=(unsigned)a->index;return true;}
    for(size_t i=matching_slot(t,a->object,0);i<t->scene.vm.count;i=matching_slot(t,a->object,i+1))if(selected[i]&&t->scene.vm.entities[i].alive){
        WfVmEntity *e=t->scene.vm.entities+i;const ScriptObject *d=definition(e->object);if(!d||!expression(t,selected,a->expression,(int)i,&v))return false;
        if((a->type==2||a->type==7||a->type==32)&&a->code==24)destroy_slot(t,i);
        else if((a->type==2||a->type==3||a->type==7)&&(a->code==26||a->code==27))t->scene.visible[i]=a->code==27;
        else if(a->type==2&&a->code==1){
            /* Anaconda SetPosition returns without changing its targets when
             * get_positions has no selected parent. Distinct from X/Y()==0. */
            bool parent=a->extra[0]==65535;for(size_t p=matching_slot(t,a->extra[0],0);p<t->scene.vm.count;p=matching_slot(t,a->extra[0],p+1))if(selected[p])parent=true;
            if(!parent&&t->full)continue;
            if(!position(t,selected,a,(int)i,&e->x,&e->y))return false;
        }
        else if(a->type==2&&(a->code==2||a->code==3)){if(v < -100000||v>100000)return false;if(a->code==2)e->x=v;else e->y=v;}
        else if(a->type==2&&a->code==23){if(v<0||v>=32||floor(v)!=v)return false;int direction=(int)v;if(t->combat&&a->extra[0]&&!random_direction(t,(uint32_t)a->extra[0],&direction))return false;t->animation[i].direction=direction;if(!refresh(t,i,false))return false;}
        else if(a->type==2&&(a->code==4||a->code==5)){if(a->code==4)wf_motion_stop(t->motion+i);else wf_motion_start(t->motion+i);}
        else if(a->type==2&&a->code==6){if((t->motion[i].type!=4&&t->motion[i].type!=5)||v<0||v>10000||floor(v)!=v)return false;t->motion[i].speed=(int)v;if(v>t->motion[i].max_speed)t->motion[i].max_speed=(int)v;}
        else if(a->type==2&&(a->code==15||a->code==16)){t->animating[i]=a->code==16;t->animation[i].playing=t->animating[i];}
        else if(a->type==2&&a->code==14){bool parent=a->extra[0]==65535;for(size_t p=matching_slot(t,a->extra[0],0);p<t->scene.vm.count;p=matching_slot(t,a->extra[0],p+1))if(selected[p]&&t->scene.vm.entities[p].alive)parent=true;if(!parent&&t->full)continue;double x,y;if(!position(t,selected,a,(int)i,&x,&y))return false;double angle=fmod(atan2(e->y-y,x-e->x),6.2831853071795864769);if(angle<0)angle+=6.2831853071795864769;t->animation[i].direction=(int)(angle*32/6.2831853071795864769)&31;if(!refresh(t,i,false))return false;}
        else if(a->type==2&&a->code==28){if(v<0||v>UINT32_MAX-20||floor(v)!=v)return false;t->flash_interval[i]=(uint32_t)v;t->flash_clock[i]=0;}
        else if(a->type==2&&a->code==81){if(!front_order(t,t->order+i))return false;}
        else if(a->type==2&&a->code==82){if(!back_order(t,t->order+i))return false;}
        else if(a->type==2&&a->code==38){uint8_t alpha;if(!wf_ink_alpha(a->extra[0],a->extra[1],&alpha))return false;t->ink_opacity[i]=alpha;t->ink_override[i]=true;}
        else if(a->type==2&&(a->code==31||a->code==32||a->code==33)){if(a->index<0||a->index>=32)return false;double value=a->code==31?v:a->code==32?e->values[a->index]+v:e->values[a->index]-v;if(!isfinite(value))return false;e->values[a->index]=value;if(t->full&&shared_object(e->object)&&!wf_scene_globals_publish_shared_extended(globals,&t->scene.vm,i))return false;}
        else if(a->type==7&&(a->code==80||a->code==81||a->code==82)){
            double value=a->code==80?v:a->code==81?e->counter+v:e->counter-v;if(!e->counter_bounded||!isfinite(value))return false;e->counter=fmin(e->counter_max,fmax(e->counter_min,value));
        }else if(a->type==3&&a->code==84){if(v<0||v>=d->paragraphs||floor(v)!=v)return false;e->paragraph=(int)v;}
        else if(a->type==2&&a->code==17){
            if(v<0||v>INT_MAX||floor(v)!=v)return false;
            WfAnimationState probe=t->animation[i];probe.animation=(int)v;probe.frame=0;probe.playing=false;if(wf_animation_step(d->bank,d->count,&probe)<0)return false;
            if(e->animation!=probe.animation){e->animation=probe.animation;e->frame=0;e->animation_finished=false;t->animation[i].frame=0;t->animation[i].finished=false;t->animation[i].key_animation=t->animation[i].key_direction=-1;}
            if(!refresh(t,i,false))return false;
        }else return false;
    }return true;
}
typedef struct {WfTutorial tutorial;WfSceneGlobals globals;WfVmEntity entities[WF_SCENE_CAPACITY];uint8_t kinds[WF_SCENE_CAPACITY],visible[WF_SCENE_CAPACITY];SelectionIndex selection;bool pending_destruction[WF_SCENE_CAPACITY+1];} TutorialTransaction;
/* Keep the original scene's189 slots (and owned loader masks) fixed. Compact
 * only destroyed dynamic objects between ticks, preserving survivor/creation
 * order. No event selection or deferred destroyed parent can still reference
 * those objects at this boundary. All changes belong to the tick transaction. */
static bool collect_dynamic(WfTutorial *t){
    const size_t initial=sizeof(script_initial_objects)/sizeof(script_initial_objects[0]);
    size_t old_count=t->scene.vm.count,next=initial;uint16_t remap[WF_SCENE_CAPACITY+1];
    if(!t->scene.owned_masks||old_count<initial)return false;
    for(size_t i=0;i<initial;i++)remap[i]=(uint16_t)i;
    for(size_t i=initial;i<old_count;i++){
        if(t->scene.owned_masks[i])return false; /* dynamic art is immutable */
        if(!t->scene.vm.entities[i].alive){remap[i]=WF_SCENE_CAPACITY;continue;}
        remap[i]=(uint16_t)next;
        if(next!=i){
            t->scene.vm.entities[next]=t->scene.vm.entities[i];t->scene.kinds[next]=t->scene.kinds[i];t->scene.visible[next]=t->scene.visible[i];
            t->animation[next]=t->animation[i];t->motion[next]=t->motion[i];t->animating[next]=t->animating[i];
            t->images[next]=t->images[i];t->order[next]=t->order[i];t->flash_interval[next]=t->flash_interval[i];t->flash_clock[next]=t->flash_clock[i];
            t->ink_opacity[next]=t->ink_opacity[i];t->ink_override[next]=t->ink_override[i];
        }
        next++;
    }
    remap[WF_SCENE_CAPACITY]=WF_SCENE_CAPACITY;
    if(next==old_count)return true;
    uint64_t overlap[10][WF_VM_SCENE_MAX_ENTITIES/64]={{0}};
    for(int rule=0;rule<10;rule++)for(size_t i=0;i<old_count;i++)if(remap[i]<WF_SCENE_CAPACITY&&(t->contact_overlap[rule][i/64]&(UINT64_C(1)<<(i%64))))overlap[rule][remap[i]/64]|=UINT64_C(1)<<(remap[i]%64);
    memcpy(t->contact_overlap,overlap,sizeof(overlap));
    size_t used=0;for(size_t i=0;i<t->surface_overlap_count;i++){
        WfTutorialSurfaceContact p=t->surface_overlap[i];
        if(remap[p.first]==WF_SCENE_CAPACITY||(p.second!=WF_SCENE_CAPACITY&&remap[p.second]==WF_SCENE_CAPACITY))continue;
        p.first=remap[p.first];p.second=remap[p.second];t->surface_overlap[used++]=p;
    }
    memset(t->surface_overlap+used,0,(t->surface_overlap_count-used)*sizeof(*t->surface_overlap));t->surface_overlap_count=used;
    memset(t->scene.vm.entities+next,0,(old_count-next)*sizeof(*t->scene.vm.entities));
    memset(t->scene.kinds+next,0,old_count-next);memset(t->scene.visible+next,0,old_count-next);
    memset(t->animation+next,0,(old_count-next)*sizeof(*t->animation));memset(t->motion+next,0,(old_count-next)*sizeof(*t->motion));
    memset(t->animating+next,0,(old_count-next)*sizeof(*t->animating));memset(t->images+next,0,(old_count-next)*sizeof(*t->images));
    memset(t->ink_opacity+next,0,old_count-next);memset(t->ink_override+next,0,(old_count-next)*sizeof(*t->ink_override));
    memset(t->order+next,0,(old_count-next)*sizeof(*t->order));memset(t->flash_interval+next,0,(old_count-next)*sizeof(*t->flash_interval));memset(t->flash_clock+next,0,(old_count-next)*sizeof(*t->flash_clock));
    t->scene.vm.count=next;return true;
}
static bool step(WfTutorial *t,WfSceneGlobals *globals,const WfInput *input,const WfTutorialContact *contacts,size_t count,bool gameplay,bool automatic,bool interaction,bool view,bool combat,bool full,bool recycle){
    PROFILE_START(validation_begin);
    if(!t||t->selection_index||t->pending_destruction||!t->scene.loaded||t->scene.scene!=WF_SCENE_INDEX||!t->scene.vm.entities||!t->scene.kinds||!t->scene.visible||t->scene.vm.count<WF_SCENE_INITIAL_COUNT||t->scene.vm.count>WF_SCENE_CAPACITY||t->scene.vm.capacity!=WF_SCENE_CAPACITY||!input||input->direction>8||t->scene.vm.time_ms>UINT64_MAX-20||count>64||(count&&!contacts)||!wf_scene_globals_valid(globals))return false;
    for(size_t i=0;i<count;i++){
        if(contacts[i].first>=t->scene.vm.count||contacts[i].second>=t->scene.vm.count||contacts[i].first==contacts[i].second)return false;
        bool known=false;for(size_t r=0;r<sizeof(script_rules)/sizeof(script_rules[0]);r++)if(script_rules[r].id==contacts[i].rule)for(size_t c=0;c<script_rules[r].condition_count;c++)if(script_rules[r].conditions[c].type==2&&script_rules[r].conditions[c].code==-14)known=true;
        if(!known)return false;
        for(size_t j=0;j<i;j++)if(contacts[j].rule==contacts[i].rule&&contacts[j].first==contacts[i].first&&contacts[j].second==contacts[i].second)return false;
    }
    if(t->pending_frame_index>=0||t->ended)return true;
    if(t->full&&!full)return false; /* No coordinate-policy mixing after entry. */
    if(full&&!t->full&&t->scene.vm.time_ms)return false;
    if(full)for(size_t i=0;i<32;i++)if(t->voices[i].active&&(!sound(t->voices[i].handle)||!t->voices[i].end_ms))return false;
    if(combat&&t->rng_index>624)return false;
    if(!isfinite(t->camera_x)||!isfinite(t->camera_y)||t->camera_x < -100000||t->camera_x>100000||t->camera_y < -100000||t->camera_y>100000)return false;
    if(t->surface_overlap_count>WF_TUTORIAL_MAX_SURFACE_CONTACTS)return false;
    for(size_t i=0;i<t->surface_overlap_count;i++){const WfTutorialSurfaceContact *p=t->surface_overlap+i;if(p->rule>=WF_VM_SCENE_MAX_RULES||p->first>=t->scene.vm.count||(p->second!=WF_SCENE_CAPACITY&&p->second>=t->scene.vm.count)||p->first==p->second)return false;}
    for(size_t i=0;i<t->scene.vm.count;i++){
        const WfVmEntity *e=t->scene.vm.entities+i;const ScriptObject *d=definition(e->object);WfMask mask;
        if(combat&&(t->animation[i].direction<0||t->animation[i].direction>31))return false;
        if(!d||e->qualifier_count>8||t->scene.kinds[i]!=d->kind||t->scene.visible[i]>1||!isfinite(e->counter)||!shape(e,&mask)||(gameplay&&t->motion[i].type!=d->motion.type&&!(combat&&t->motion[i].projectile&&t->motion[i].type==4)))return false;
        for(int j=0;j<32;j++)if(!isfinite(e->values[j]))return false;
        if(e->counter_bounded&&(!isfinite(e->counter)||!isfinite(e->counter_min)||!isfinite(e->counter_max)||e->counter_min>e->counter_max||e->counter<e->counter_min||e->counter>e->counter_max))return false;
    }
    PROFILE_ADD(profile_validation,validation_begin);PROFILE_START(prepare_begin);
    TutorialTransaction *transaction=calloc(1,sizeof(*transaction));if(!transaction)return false;transaction->tutorial=*t;transaction->globals=*globals;
    memcpy(transaction->entities,t->scene.vm.entities,t->scene.vm.count*sizeof(*transaction->entities));memcpy(transaction->kinds,t->scene.kinds,WF_SCENE_CAPACITY);memcpy(transaction->visible,t->scene.visible,WF_SCENE_CAPACITY);
    WfTutorial *n=&transaction->tutorial;n->combat=combat;n->full=full;n->pending_destruction=full?transaction->pending_destruction:NULL;n->stop_samples=false;n->scene.vm.entities=transaction->entities;n->scene.kinds=transaction->kinds;n->scene.visible=transaction->visible;n->scene.vm.input=*input;n->scene.vm.sample_count=0;n->scene.vm.audio.count=0;n->music_command=-1;bool ok=true;
    if(full)for(size_t i=0;i<32;i++)if(n->voices[i].active&&n->scene.vm.time_ms>=n->voices[i].end_ms)n->voices[i].active=false;
    if(full)ok=wf_scene_globals_capture_coherent_extended(&transaction->globals,&n->scene.vm);
    if(ok&&recycle)ok=collect_dynamic(n);
    if(ok)index_build(n,&transaction->selection);
    const ScriptRule *rules=full?full_rules:combat?combat_rules:view?view_rules:interaction?interaction_rules:gameplay?gameplay_rules:script_rules;size_t rule_count=full?sizeof(full_rules)/sizeof(full_rules[0]):combat?sizeof(combat_rules)/sizeof(combat_rules[0]):view?sizeof(view_rules)/sizeof(view_rules[0]):interaction?sizeof(interaction_rules)/sizeof(interaction_rules[0]):gameplay?sizeof(gameplay_rules)/sizeof(gameplay_rules[0]):sizeof(script_rules)/sizeof(script_rules[0]);
    PROFILE_ADD(profile_prepare,prepare_begin);PROFILE_START(events_begin);
    for(size_t i=0;i<rule_count&&ok;i++){
        const ScriptRule *r=rules+i;if(r->id<0||r->id>=WF_VM_SCENE_MAX_RULES){ok=false;break;}if(r->group>=0&&!n->groups[r->group])continue;n->error_rule=r->id;bool selected[WF_SCENE_CAPACITY]={0},explicit_selection[WF_SCENE_CAPACITY]={0};if(n->selection_index)memcpy(selected,((SelectionIndex *)n->selection_index)->alive,sizeof(selected));else for(size_t s=0;s<n->scene.vm.count;s++)selected[s]=n->scene.vm.entities[s].alive;
        bool pass=true,edge=false,every=false,once=false;
        for(size_t c=0;c<r->condition_count;c++){edge|=r->conditions[c].type==-1&&r->conditions[c].code==-7;once|=r->conditions[c].type==-1&&r->conditions[c].code==-6;every|=r->conditions[c].type==-4&&r->conditions[c].code==-4;}
        for(size_t c=0;c<r->condition_count;c++){
            const ScriptCondition *test=r->conditions+c;bool filtered;
            /* Explicit read predicates may inspect same-tick destruction.
             * Do not resurrect a prior failed filter or make dead objects the
             * implicit fallback for actions/creation/collision/count queries. */
            if(full&&transaction->pending_destruction[WF_SCENE_CAPACITY]&&data_predicate(test))for(size_t s=matching_slot(n,test->object,0);s<n->scene.vm.count;s=matching_slot(n,test->object,s+1))if(transaction->pending_destruction[s]&&!explicit_selection[s])selected[s]=true;
            PROFILE_START(condition_begin);bool evaluated=condition(n,&transaction->globals,test,r->id,selected,contacts,count,automatic,interaction,&filtered);PROFILE_ADD(profile_conditions,condition_begin);
            if(!evaluated){ok=false;break;}
            if(!filtered){pass=false;break;}
            bool filters=(test->type==7&&(test->code==-81||test->code==-16||test->code==-17||test->code==-22||test->code==-15))
                ||(test->type==2&&(test->code==-27||test->code==-1||test->code==-2||test->code==-3||test->code==-8||test->code==-21||test->code==-15||test->code==-16||test->code==-17||test->code==-22||test->code==-4||test->code==-14||test->code==-13||test->code==-23||test->code==-34));
            if(filters){for(size_t s=matching_slot(n,test->object,0);s<n->scene.vm.count;s=matching_slot(n,test->object,s+1))explicit_selection[s]=true;if(test->code==-4||test->code==-14)for(size_t s=matching_slot(n,test->index,0);s<n->scene.vm.count;s=matching_slot(n,test->index,s+1))explicit_selection[s]=true;}
        }
        if(!ok)break;
        if(!pass){n->scene.vm.previous[r->id]=false;continue;}if(edge&&n->scene.vm.previous[r->id])continue;
        for(size_t a=0;a<r->action_count&&ok;a++){
            const ScriptAction *act=r->actions+a;PROFILE_START(action_begin);ok=action(n,&transaction->globals,act,selected);PROFILE_ADD(profile_actions,action_begin);
            if(!ok)break;
            bool created=(act->type==-5&&act->code==0)||(act->type==2&&(act->code==29||act->code==30));
            for(size_t s=0;s<n->scene.vm.count;s++){
                if(created&&matches(n->scene.vm.entities+s,act->index))explicit_selection[s]=true;
                /* Preserve a deferred parent only when its selection was
                 * established by this event, not the implicit live fallback.
                 * AREA11-C1305 destroys an unselected940 before creating939. */
                if(!n->scene.vm.entities[s].alive&&!explicit_selection[s])selected[s]=false;
            }
        }
        if(ok){n->scene.vm.previous[r->id]=true;if(every)n->every[r->id]=n->scene.vm.time_ms;if(once)n->once[r->id]=true;}
    }
    PROFILE_ADD(profile_events,events_begin);PROFILE_START(motion_begin);
    for(size_t i=0;i<n->scene.vm.count&&ok;i++)if(n->scene.vm.entities[i].alive){
        n->error_rule=-2;
        bool inactive=false,far=false;if(!object_inactive(n,i,&inactive)||!far_projectile(n,i,&far)){ok=false;break;}
        if(gameplay&&n->motion[i].type){
            if(combat)n->error_rule=-2000-(int)i;
            WfVmEntity *e=n->scene.vm.entities+i;WfMotion *m=n->motion+i;const ScriptObject *d=definition(e->object);
            bool prototype=m->type==d->motion.type&&m->nodes==d->motion.nodes&&m->node_count==d->motion.node_count&&m->loop==d->motion.loop&&m->reverse==d->motion.reverse&&m->reposition==d->motion.reposition;
            bool shot=combat&&m->projectile&&m->type==4&&!m->nodes&&!m->node_count&&!m->loop&&!m->reverse&&!m->reposition;
            if((m->projectile?!shot:!prototype)||m->speed<0||m->speed>10000||m->max_speed<0||m->max_speed>10000||m->stopped_speed<0||m->stopped_speed>10000||m->direction<0||m->direction>31||m->node < -2||(m->type==5&&m->node>=0&&(size_t)m->node>=m->node_count)||(m->type==5&&m->path_direction!=1&&m->path_direction!=-1)||m->travel_x < -100000||m->travel_x>100000||m->travel_y < -100000||m->travel_y>100000||!isfinite(m->fraction_x)||!isfinite(m->fraction_y)||!isfinite(m->remaining)||m->remaining<0||m->remaining>100000||m->fraction_x < -1e-12||m->fraction_x>=1||m->fraction_y < -1e-12||m->fraction_y>=1){ok=false;break;}
            if(far){destroy_slot(n,i);continue;}
            int old_x=(int)e->x,old_y=(int)e->y;m->x=old_x;m->y=old_y;m->direction=n->animation[i].direction;
            if(inactive)m->finished_pulse=false;
            else if(!wf_motion_tick(m)){ok=false;break;}
            e->x+=m->x-old_x;e->y+=m->y-old_y;n->animation[i].direction=m->direction;
            if(e->x < -100000||e->x>100000||e->y < -100000||e->y>100000){ok=false;break;}
        }
        if(far){destroy_slot(n,i);continue;}
        n->error_rule=-2;ok=refresh(n,i,!inactive);if(!ok&&combat)n->error_rule=-3000-(int)i;
        if(ok&&(!far_projectile(n,i,&far))){ok=false;break;}
        if(ok&&far){destroy_slot(n,i);continue;}
        if(gameplay&&!inactive&&n->flash_interval[i]){if(n->flash_clock[i]>UINT32_MAX-20){ok=false;break;}n->flash_clock[i]+=20;if(n->flash_clock[i]>=n->flash_interval[i]){n->flash_clock[i]=0;n->scene.visible[i]=!n->scene.visible[i];}}
    }
    /* Legacy combat keeps independent instance alterables and strict transfer.
     * Full mode implements Chowdren's default shared-alterable identity during
     * every write/create. Coherent capture validates it, never chooses a winner. */
    PROFILE_ADD(profile_motion,motion_begin);PROFILE_START(capture_begin);
    if(ok&&full)ok=wf_scene_globals_capture_coherent_extended(&transaction->globals,&n->scene.vm);
    else if(ok&&!combat)ok=wf_scene_globals_capture_large(&transaction->globals,&n->scene.vm);
    if(ok){n->scene.vm.time_ms+=20;n->error_rule=0;n->selection_index=NULL;n->pending_destruction=NULL;WfVmEntity *entities=t->scene.vm.entities;uint8_t *kinds=t->scene.kinds,*visible=t->scene.visible;memcpy(entities,transaction->entities,n->scene.vm.count*sizeof(*entities));memcpy(kinds,transaction->kinds,WF_SCENE_CAPACITY);memcpy(visible,transaction->visible,WF_SCENE_CAPACITY);*t=*n;t->scene.vm.entities=entities;t->scene.kinds=kinds;t->scene.visible=visible;*globals=transaction->globals;}
    else t->error_rule=n->error_rule;
    free(transaction);PROFILE_ADD(profile_capture,capture_begin);
#ifdef WF_HOST_PROFILE
    if(++profile_ticks==200)printf("PROFILE scene=%d validation=%.3f prepare=%.3f events=%.3f condition=%.3f action=%.3f motion=%.3f capture=%.3f ms/tick\n",WF_SCENE_INDEX,profile_validation/200,profile_prepare/200,profile_events/200,profile_conditions/200,profile_actions/200,profile_motion/200,profile_capture/200);
#endif
    return ok;
}
bool wf_tutorial_step(WfTutorial *t,WfSceneGlobals *globals,const WfInput *input,const WfTutorialContact *contacts,size_t count){return step(t,globals,input,contacts,count,false,false,false,false,false,false,false);}
bool wf_tutorial_gameplay_step(WfTutorial *t,WfSceneGlobals *globals,const WfInput *input,const WfTutorialContact *contacts,size_t count){return step(t,globals,input,contacts,count,true,false,false,false,false,false,false);}
bool wf_tutorial_tick(WfTutorial *t,WfSceneGlobals *globals,const WfInput *input){return step(t,globals,input,NULL,0,true,true,false,false,false,false,false);}
bool wf_tutorial_interaction_tick(WfTutorial *t,WfSceneGlobals *globals,const WfInput *input){return step(t,globals,input,NULL,0,true,true,true,false,false,false,false);}
bool wf_tutorial_view_tick(WfTutorial *t,WfSceneGlobals *globals,const WfInput *input){return step(t,globals,input,NULL,0,true,true,true,true,false,false,false);}
bool wf_tutorial_combat_tick(WfTutorial *t,WfSceneGlobals *globals,const WfInput *input){return step(t,globals,input,NULL,0,true,true,true,true,true,false,false);}
bool wf_tutorial_full_tick(WfTutorial *t,WfSceneGlobals *globals,const WfInput *input){return step(t,globals,input,NULL,0,true,true,true,true,true,true,false);}
bool wf_tutorial_play_tick(WfTutorial *t,WfSceneGlobals *globals,const WfInput *input){return step(t,globals,input,NULL,0,true,true,true,true,true,true,true);}
/* A snapshot carries path VALUES, never executable addresses. Match every
 * value to this exact scene program before reattaching its immutable bank.
 * Ordinary motion's strict prototype-address check remains unchanged. */
#define WF_RESUME_SYMBOL_(n) wf_resume_bind_##n
#define WF_RESUME_SYMBOL(n) WF_RESUME_SYMBOL_(n)
static bool resume_mask(const WfTutorial*t,size_t i,WfMask*out){
    const ScriptObject*d=definition(t->scene.vm.entities[i].object);if(!d)return false;
    if(d->kind==2){const ScriptSprite*s=sprite(t->images[i]);if(!s)return false;*out=(WfMask){.width=s->w,.height=s->h,.pixels=d->box?s->box:s->pixels,.stride=s->stride};}
    else *out=d->prototype.mask;
    return true;
}
bool WF_RESUME_SYMBOL(WF_SCENE_INDEX)(WfTutorial*t){
    if(!t||!t->scene.loaded||t->scene.scene!=WF_SCENE_INDEX||t->scene.width!=WF_SCENE_WIDTH||t->scene.height!=WF_SCENE_HEIGHT||t->scene.vm.capacity!=WF_SCENE_CAPACITY||t->scene.vm.count<WF_SCENE_INITIAL_COUNT||t->scene.vm.count>WF_SCENE_CAPACITY||!t->scene.vm.entities||!t->scene.kinds)return false;
    for(size_t i=0;i<t->scene.vm.count;i++){
        const WfVmEntity*e=t->scene.vm.entities+i;const ScriptObject*d=definition(e->object);const WfMotion*m=t->motion+i;WfMask shape_out;
        if(!d||t->scene.kinds[i]!=d->kind||!shape(e,&shape_out))return false;
        bool shot=m->projectile&&m->type==4&&!m->nodes&&!m->node_count&&!m->loop&&!m->reverse&&!m->reposition;
        if(m->projectile){if(!shot)return false;}
        else{
            if(m->type!=d->motion.type||m->node_count!=d->motion.node_count||m->loop!=d->motion.loop||m->reverse!=d->motion.reverse||m->reposition!=d->motion.reposition)return false;
            if(m->node_count&&(!m->nodes||!d->motion.nodes||memcmp(m->nodes,d->motion.nodes,m->node_count*sizeof(*m->nodes))))return false;
        }
        if(i>=WF_SCENE_INITIAL_COUNT){WfMask original;if(!resume_mask(t,i,&original)||e->mask.width!=original.width||e->mask.height!=original.height||e->mask.stride!=original.stride)return false;size_t bytes=original.stride*(size_t)original.height;if(bytes&&(!original.pixels||!e->mask.pixels||memcmp(original.pixels,e->mask.pixels,bytes)))return false;}
    }
    for(size_t i=0;i<t->scene.vm.count;i++){
        if(!t->motion[i].projectile)t->motion[i].nodes=definition(t->scene.vm.entities[i].object)->motion.nodes;
        if(i>=WF_SCENE_INITIAL_COUNT){WfMask original;resume_mask(t,i,&original);free((void*)t->scene.owned_masks[i]);t->scene.owned_masks[i]=NULL;t->scene.vm.entities[i].mask.pixels=original.pixels;}
    }
    free(t->scene.resume_paths);t->scene.resume_paths=NULL;return true;
}
#undef WF_RESUME_SYMBOL
#undef WF_RESUME_SYMBOL_
