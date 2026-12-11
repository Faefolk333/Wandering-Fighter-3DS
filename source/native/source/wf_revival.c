#include "wf_revival.h"
#include "revival_data.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
const WfGrassSprite *wf_revival_sprite(void){return &revival_sprite_data;}
size_t wf_revival_bytes(void){return REVIVAL_BYTES;}
static int unique(const WfVm *vm,int oid){
    int found=-1;
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive&&vm->entities[i].object==oid){if(found>=0)return -1;found=(int)i;}
    return found;
}
static bool valid(const WfVm *vm){return vm&&vm->entities&&vm->capacity<=WF_VM_MAX_ENTITIES&&vm->count<=vm->capacity&&vm->sample_count<=32;}
bool wf_revival_init(WfRevival *revival,const WfVm *vm){
    if(!revival||!valid(vm))return false;
    const int ids[]={7,11,12,77,80};
    for(size_t i=0;i<sizeof(ids)/sizeof(ids[0]);i++)if(unique(vm,ids[i])<0)return false;
    *revival=(WfRevival){.enabled=true};return true;
}
bool wf_revival_window(WfRevival *revival,int x,int y,int width,int height){
    if(!revival||width<=0||height<=0||(int64_t)x+width>INT_MAX||(int64_t)y+height>INT_MAX)return false;
    revival->window_enabled=true;revival->window_x=x;revival->window_y=y;revival->window_width=width;revival->window_height=height;return true;
}
static bool inside_coordinates(double x,double y){
    return isfinite(x)&&isfinite(y)&&x>=INT_MIN+32768.0&&x<=INT_MAX-32768.0&&y>=INT_MIN+32768.0&&y<=INT_MAX-32768.0;
}
static bool step(WfMovementGame *game,WfRevival *revival){
    WfVm *vm=&game->vm;game->error_rule=1092;
    if(vm->time_ms<revival->name_timer)return false;
    /* Original 1092 has only Every(1000), so its timer commits even without
     * any names. This adapter projects only its own revival notifications. */
    if(vm->time_ms-revival->name_timer>=REVIVAL_NAME_DELAY){
        for(size_t i=0;i<vm->count;i++)if(revival->active[i]&&vm->entities[i].alive){
            WfVmEntity *e=vm->entities+i;if(e->object!=126||!isfinite(e->values[0]))return false;
            e->values[0]+=1;if(!isfinite(e->values[0]))return false;
        }
        revival->name_timer=vm->time_ms;
    }
    game->error_rule=1187;
    int life_id=unique(vm,12),potion_id=unique(vm,7),hero_id=unique(vm,80);
    if(life_id<0||potion_id<0||hero_id<0)return false;
    WfVmEntity *life=vm->entities+life_id,*potion=vm->entities+potion_id,*hero=vm->entities+hero_id;
    if(!isfinite(life->counter)||!isfinite(potion->values[0])||!isfinite(hero->values[1]))return false;
    if(life->counter==0&&potion->values[0]==1&&hero->values[1]!=7){
        int maximum_id=unique(vm,11),torso_id=unique(vm,77);
        if(maximum_id<0||torso_id<0||vm->count==vm->capacity||vm->sample_count==32)return false;
        double health=vm->entities[maximum_id].counter/2;
        const WfVmEntity *torso=vm->entities+torso_id;
        if(!isfinite(health)||!inside_coordinates(torso->x,torso->y-24))return false;
        if(life->counter_bounded){
            if(!isfinite(life->counter_min)||!isfinite(life->counter_max)||life->counter_min>life->counter_max)return false;
            health=fmax(life->counter_min,fmin(life->counter_max,health));
        }
        WfMotion motion=revival_motion;
        motion.x=(int)torso->x;motion.y=(int)(torso->y-24);
        if(!wf_path_enter(&motion,0))return false;
        WfAnimationState animation;wf_animation_init(&animation);
        animation.animation=37;animation.direction=REVIVAL_DIRECTION;animation.playing=false;
        if(wf_animation_step(revival_bank,1,&animation)!=revival_sprite_data.id)return false;
        animation.playing=true;
        size_t slot=vm->count;WfVmEntity *name=vm->entities+slot;*name=revival_template;
        name->x=torso->x;name->y=torso->y-24;
        revival->active[slot]=true;revival->motion[slot]=motion;revival->animation[slot]=animation;
        revival->fraction_x[slot]=name->x-motion.x;revival->fraction_y[slot]=name->y-motion.y;
        vm->count++;
        potion->values[0]=0;life->counter=health;
        vm->samples[vm->sample_count]=REVIVAL_SAMPLE;vm->sample_flags[vm->sample_count++]=REVIVAL_SAMPLE_FLAGS;
    }
    game->error_rule=1210;
    if(revival->window_enabled){
        if(revival->window_width<=0||revival->window_height<=0||(int64_t)revival->window_x+revival->window_width>INT_MAX||(int64_t)revival->window_y+revival->window_height>INT_MAX)return false;
        for(size_t i=0;i<vm->count;i++)if(revival->active[i]&&vm->entities[i].alive){
            WfVmEntity *e=vm->entities+i;
            if(e->object!=126||!inside_coordinates(e->x,e->y)||e->mask.width<=0||e->mask.height<=0)return false;
            int64_t x=(int)e->x+(int64_t)e->mask_offset_x,y=(int)e->y+(int64_t)e->mask_offset_y;
            if(x<=revival->window_x||y<=revival->window_y||x+e->mask.width>=(int64_t)revival->window_x+revival->window_width||y+e->mask.height>=(int64_t)revival->window_y+revival->window_height)e->alive=false;
        }
    }
    return true;
}
static bool advance(WfMovementGame *game,WfRevival *revival){
    WfVm *vm=&game->vm;game->error_rule=1187; /* created-object phase diagnostic */
    for(size_t i=0;i<vm->count;i++)if(revival->active[i]&&vm->entities[i].alive){
        WfVmEntity *e=vm->entities+i;WfMotion *m=revival->motion+i;
        if(e->object!=126||!inside_coordinates(e->x,e->y)||m->nodes!=revival_nodes||m->node_count!=1||m->type!=5||
           m->node!=0||m->path_direction!=1||m->speed<0||m->speed>100||m->max_speed<0||m->max_speed>100||m->direction<0||m->direction>=32||
           !isfinite(m->remaining)||m->remaining<0||m->remaining>32768||!isfinite(m->fraction_x)||!isfinite(m->fraction_y)||
           m->fraction_x<0||m->fraction_x>=1||m->fraction_y<0||m->fraction_y>=1||
           m->travel_x<-32768||m->travel_x>32768||m->travel_y<-32768||m->travel_y>32768||
           !isfinite(revival->fraction_x[i])||!isfinite(revival->fraction_y[i])||
           revival->fraction_x[i]<=-1||revival->fraction_x[i]>=1||revival->fraction_y[i]<=-1||revival->fraction_y[i]>=1||
           e->x!=m->x+revival->fraction_x[i]||e->y!=m->y+revival->fraction_y[i]||!wf_motion_tick(m))return false;
        e->x=m->x+revival->fraction_x[i];e->y=m->y+revival->fraction_y[i];
        revival->animation[i].direction=m->direction;
        if(wf_animation_step(revival_bank,1,revival->animation+i)!=revival_sprite_data.id)return false;
        e->animation=revival->animation[i].animation;e->frame=revival->animation[i].frame;e->animation_finished=revival->animation[i].finished;
    }
    return true;
}
static bool transaction(WfMovementGame *game,WfRevival *revival,bool ticking){
    if(!game||!revival||!revival->enabled||!valid(&game->vm))return false;
    WfVm before=game->vm;WfRevival *next=malloc(sizeof(*next));WfVmEntity *entities=malloc(before.capacity*sizeof(*entities));
    if(!next||!entities){free(next);free(entities);return false;}
    *next=*revival;memcpy(entities,before.entities,before.capacity*sizeof(*entities));int prior_error=game->error_rule;
    bool ok=ticking?advance(game,next):step(game,next);
    if(ok){*revival=*next;game->error_rule=prior_error;}
    else{memcpy(before.entities,entities,before.capacity*sizeof(*entities));game->vm=before;}
    free(next);free(entities);return ok;
}
bool wf_revival_step(WfMovementGame *game,WfRevival *revival){return transaction(game,revival,false);}
bool wf_revival_advance(WfMovementGame *game,WfRevival *revival){return transaction(game,revival,true);}
