#include "wf_grass_death.h"
#include <limits.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
typedef struct {WfVmEntity entity;WfMotion motion;int direction;} WfDeathTemplate;
#include "grass_death_data.h"
const WfGrassSprite *wf_grass_death_sprite(int image){
    for(size_t i=0;i<sizeof(death_sprites)/sizeof(death_sprites[0]);i++)if(death_sprites[i].id==image)return death_sprites+i;
    return NULL;
}
size_t wf_grass_death_bytes(void){return DEATH_BYTES;}
bool wf_grass_spawn_advance(WfVm *vm,WfGrassDeaths *deaths){
    if(!vm||!deaths||!vm->entities||vm->count>WF_VM_MAX_ENTITIES)return false;
    WfGrassDeaths *next=malloc(sizeof(*next));
    WfVmEntity *entities=malloc((vm->count?vm->count:1)*sizeof(*entities));
    if(!next||!entities){free(next);free(entities);return false;}
    *next=*deaths;memcpy(entities,vm->entities,vm->count*sizeof(*entities));
    bool ok=true;
    for(size_t i=0;i<vm->count;i++)if(next->active[i]&&entities[i].alive){
        WfVmEntity *e=entities+i;WfMotion *m=next->motion+i;WfGrassPart *p=next->parts+i;
        if((e->object!=120&&e->object!=129)||!isfinite(e->x)||!isfinite(e->y)||
           e->x<INT_MIN+32768.0||e->x>INT_MAX-32768.0||
           e->y<INT_MIN+32768.0||e->y>INT_MAX-32768.0||
           (e->object==120&&(m->x!=(int)e->x||m->y!=(int)e->y))||m->speed<0||m->speed>100||
           m->direction<0||m->direction>=32||m->max_speed<0||m->max_speed>100||
           !isfinite(m->fraction_x)||!isfinite(m->fraction_y)||!isfinite(m->remaining)||
           m->fraction_x<0||m->fraction_x>=1||m->fraction_y<0||m->fraction_y>=1||
           m->remaining<0||m->remaining>32768||m->travel_x<-32768||m->travel_x>32768||
           m->travel_y<-32768||m->travel_y>32768||(m->path_direction!=1&&m->path_direction!=-1)||
           (e->object==120&&(m->nodes!=death_template_120.motion.nodes||m->node_count!=death_template_120.motion.node_count))||
           (e->object==120&&m->type!=5)||(e->object==129&&m->type!=0)){
            ok=false;break;
        }
        /* Stationary gold is moved by item events. Its VM coordinates are
         * authoritative; animation must neither reject nor undo that motion. */
        if(e->object==129){m->x=(int)e->x;m->y=(int)e->y;}
        if(!wf_motion_tick(m)){ok=false;break;}
        if(m->type!=0){e->x=m->x;e->y=m->y;}
        if(m->type==5)p->animation.direction=m->direction;
        const WfAnimation *bank=e->object==120?death_bank_120:death_bank_129;
        size_t size=e->object==120?sizeof(death_bank_120)/sizeof(death_bank_120[0]):sizeof(death_bank_129)/sizeof(death_bank_129[0]);
        p->image=wf_animation_step(bank,size,&p->animation);
        const WfGrassSprite *s=wf_grass_death_sprite(p->image);
        if(!s){ok=false;break;}
        e->animation=p->animation.animation;e->frame=p->animation.frame;
        e->animation_finished=p->animation.finished;
        e->mask=(WfMask){0,0,s->w,s->h,death_masks+s->mask_offset,(size_t)(s->w+7)/8};
        e->mask_offset_x=-s->hx;e->mask_offset_y=-s->hy;
    }
    if(ok){*deaths=*next;memcpy(vm->entities,entities,vm->count*sizeof(*entities));}
    free(next);free(entities);return ok;
}
int wf_grass_death_step(WfVm *vm,WfGrassDeaths *deaths){
    if(!vm||!deaths||!vm->entities||vm->count>WF_VM_MAX_ENTITIES||vm->capacity>WF_VM_MAX_ENTITIES||vm->capacity<vm->count)return -1;
    size_t selected[WF_VM_MAX_ENTITIES],count=0;
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive&&vm->entities[i].object==246){
        const WfVmEntity *e=vm->entities+i;
        if(!isfinite(e->values[0])||!isfinite(e->values[3]))return -1;
        if(e->values[0]<=0&&e->values[3]==0)selected[count++]=i;
    }
    if(!count)return 0;
    if(count>(vm->capacity-vm->count)/2||vm->sample_count>=32)return -1;
    /* Validate all dynamic inputs before destruction, spawning or commands. */
    double reward[WF_VM_MAX_ENTITIES]={0};bool has_counter=false;
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive&&vm->entities[i].object==4){
        const WfVmEntity *e=vm->entities+i;has_counter=true;
        reward[i]=e->counter+DEATH_REWARD;
        if(!isfinite(reward[i]))return -1;
        if(e->counter_bounded){
            if(!isfinite(e->counter_min)||!isfinite(e->counter_max)||e->counter_min>e->counter_max)return -1;
            reward[i]=fmax(e->counter_min,fmin(e->counter_max,reward[i]));
        }
    }
    if(!has_counter)return -1;
    for(size_t i=0;i<count;i++){
        const WfVmEntity *e=vm->entities+selected[i];
        if(!isfinite(e->x)||!isfinite(e->y)||e->x<INT_MIN+2.0||e->x>INT_MAX||e->y<INT_MIN+33.0||e->y>INT_MAX)return -1;
    }
    WfMotion initial=death_template_120.motion;
    if(initial.type==5&&!wf_path_enter(&initial,0))return -1;
    WfGrassPart parts[2];
    for(int kind=0;kind<2;kind++){
        wf_animation_init(&parts[kind].animation);
        parts[kind].animation.direction=kind?death_template_129.direction:death_template_120.direction;
        parts[kind].animation.playing=false;
        const WfAnimation *bank=kind?death_bank_129:death_bank_120;
        size_t size=kind?sizeof(death_bank_129)/sizeof(death_bank_129[0]):sizeof(death_bank_120)/sizeof(death_bank_120[0]);
        parts[kind].image=wf_animation_step(bank,size,&parts[kind].animation);
        if(parts[kind].image<0)return -1;
        parts[kind].animation.playing=true;
    }
    size_t before=vm->count;
    for(size_t i=0;i<count;i++)vm->entities[selected[i]].alive=false;
    /* Instruction order: create all 120, hide/set their value, then all 129.
     * Parent coordinates survive deferred destruction within this event. */
    for(int kind=0;kind<2;kind++)for(size_t i=0;i<count;i++){
        size_t slot=before+(size_t)kind*count+i;
        const WfVmEntity *parent=vm->entities+selected[i];
        vm->entities[slot]=kind?death_template_129.entity:death_template_120.entity;
        WfVmEntity *e=vm->entities+slot;
        e->x=parent->x+death_offsets[kind][0];e->y=parent->y+death_offsets[kind][1];
        deaths->active[slot]=true;deaths->visible[slot]=kind!=0;deaths->parts[slot]=parts[kind];
        deaths->motion[slot]=kind?death_template_129.motion:initial;
        deaths->motion[slot].x=(int)e->x;deaths->motion[slot].y=(int)e->y;
    }
    vm->count+=count*2;
    vm->samples[vm->sample_count]=DEATH_SAMPLE;vm->sample_flags[vm->sample_count++]=DEATH_SAMPLE_FLAGS;
    for(size_t i=0;i<before;i++)if(vm->entities[i].alive&&vm->entities[i].object==4)vm->entities[i].counter=reward[i];
    return (int)count;
}
