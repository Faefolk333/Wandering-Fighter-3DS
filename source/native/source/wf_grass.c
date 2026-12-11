#include "wf_grass.h"
#include "grass_data.h"
#include <math.h>
#include <string.h>
const WfGrassSprite *wf_grass_sprite(int image){
    for(size_t i=0;i<sizeof(grass_sprites)/sizeof(grass_sprites[0]);i++)
        if(grass_sprites[i].id==image)return grass_sprites+i;
    return NULL;
}
size_t wf_grass_bytes(void){return GRASS_BYTES;}
static bool valid(const WfGrass *grass,const WfVm *vm){
    if(!grass||!vm||!vm->entities||vm->count>WF_VM_MAX_ENTITIES)return false;
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive&&vm->entities[i].object==246){
        const WfVmEntity *e=vm->entities+i;
        if(!isfinite(e->values[1])||!isfinite(e->values[2]))return false;
    }
    return true;
}
static void mirror(const WfGrass *grass,WfVm *vm){
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].object==246){
        const WfGrassPart *part=grass->parts+i;WfVmEntity *e=vm->entities+i;
        const WfGrassSprite *s=wf_grass_sprite(part->image);
        e->animation=part->animation.animation;e->frame=part->animation.frame;
        e->animation_finished=part->animation.finished;
        if(s){e->mask=(WfMask){0,0,s->w,s->h,grass_masks+s->mask_offset,(size_t)(s->w+7)/8};
            e->mask_offset_x=-s->hx;e->mask_offset_y=-s->hy;}
    }
}
bool wf_grass_init(WfGrass *grass,WfVm *vm){
    if(!valid(grass,vm))return false;
    WfGrass next={0};
    for(size_t i=0;i<WF_VM_MAX_ENTITIES;i++){wf_animation_init(&next.parts[i].animation);next.parts[i].image=-1;}
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].object==246){
        WfGrassPart *p=next.parts+i;p->animation.animation=GRASS_INITIAL_ANIMATION;p->animation.direction=GRASS_INITIAL_DIRECTION;
        p->animation.playing=false;
        p->image=wf_animation_step(grass_bank,sizeof(grass_bank)/sizeof(grass_bank[0]),&p->animation);
        if(p->image<0)return false;
        p->animation.playing=true;
    }
    *grass=next;mirror(grass,vm);return true;
}
bool wf_grass_rules(WfGrass *grass,WfVm *vm){
    if(!valid(grass,vm)||vm->time_ms<grass->timer)return false;
    WfGrass next=*grass;bool timer=false;
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive&&vm->entities[i].object==246){
        const WfVmEntity *e=vm->entities+i;WfAnimationState *a=&next.parts[i].animation;
        if(e->values[1]==1&&a->animation!=13){a->animation=13;a->frame=0;a->finished=false;a->key_animation=-1;}
        if(vm->time_ms-next.timer>=GRASS_REACTION_DELAY&&e->values[2]>0)timer=true;
    }
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive&&vm->entities[i].object==246){
        WfVmEntity *e=vm->entities+i;
        if(timer&&e->values[2]>0)e->values[2]-=1;
        if(e->values[2]<=0)e->values[1]=0;
    }
    if(timer)next.timer=vm->time_ms;
    *grass=next;return true;
}
bool wf_grass_advance(WfGrass *grass,WfVm *vm){
    if(!valid(grass,vm))return false;
    WfGrass next=*grass;
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive&&vm->entities[i].object==246){
        WfGrassPart *p=next.parts+i;
        p->image=wf_animation_step(grass_bank,sizeof(grass_bank)/sizeof(grass_bank[0]),&p->animation);
        if(p->image<0)return false;
    }
    *grass=next;mirror(grass,vm);return true;
}
