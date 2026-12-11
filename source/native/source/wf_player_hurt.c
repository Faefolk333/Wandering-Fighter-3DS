#include "wf_player_hurt.h"
#include "player_hurt_rules.h"
#include "player_hurt_data.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
static int unique(const WfVm *vm,int object){
    int found=-1;
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive&&vm->entities[i].object==object){if(found>=0)return -1;found=(int)i;}
    return found;
}
static bool valid(const WfVm *vm){
    if(!vm||!vm->entities||vm->count>WF_VM_MAX_ENTITIES||vm->capacity<vm->count||vm->capacity>WF_VM_MAX_ENTITIES)return false;
    const int ids[]={80,82,12,121,95,96,76,77,78,79};
    for(size_t i=0;i<sizeof(ids)/sizeof(ids[0]);i++)if(unique(vm,ids[i])<0)return false;
    return true;
}
static bool helpers(WfVm *vm){
    const WfVmEntity *hero=vm->entities+unique(vm,80);
    if(!isfinite(hero->values[1]))return false;
    int animation=-1;
    for(size_t i=0;i<sizeof(hurt_selectors)/sizeof(hurt_selectors[0]);i++)
        if(hero->values[1]==hurt_selectors[i][0])animation=hurt_selectors[i][1];
    if(animation<0)return true;
    for(size_t i=0;i<sizeof(hurt_shapes)/sizeof(hurt_shapes[0]);i++){
        const int *s=hurt_shapes[i];if(s[1]!=animation)continue;
        WfVmEntity *e=vm->entities+unique(vm,s[0]);
        e->animation=animation;e->frame=0;e->animation_finished=false;
        e->mask=(WfMask){0,0,s[2],s[3],hurt_pixels+s[7],(size_t)s[6]};
        e->mask_offset_x=s[4];e->mask_offset_y=s[5];
    }
    return true;
}
bool wf_player_hurt_init(WfPlayerHurt *hurt,WfVm *vm){
    if(!hurt||!valid(vm))return false;
    WfVmEntity *life=vm->entities+unique(vm,12);
    if(!life->counter_bounded||!isfinite(life->counter_min)||!isfinite(life->counter_max)||life->counter_min>HURT_INITIAL_LIFE||life->counter_max<HURT_INITIAL_LIFE)return false;
    if(!helpers(vm))return false;
    life->counter=HURT_INITIAL_LIFE;
    *hurt=(WfPlayerHurt){.enabled=true,.visible={true,true,true,true}};return true;
}
static bool execute_range(WfMovementGame *game,int first,int last){
    for(size_t i=0;i<sizeof(original_rules)/sizeof(original_rules[0]);i++){
        const WfRule *r=original_rules+i;
        if(r->original_index<first||r->original_index>last)continue;
        if(wf_rule_execute(&game->vm,r)<0){game->error_rule=r->original_index;return false;}
    }
    return true;
}
static bool before(WfMovementGame *game,WfPlayerHurt *hurt){
    WfVm *vm=&game->vm;
    /* 35..50 run before flag assignments 897..906: do not blink a newly
     * injured hero one phase early or reset elapsed timers at each hit. */
    for(int part=0;part<4;part++){
        double flag=vm->entities[unique(vm,76+part)].values[0];
        if(!isfinite(flag)){game->error_rule=35+part*4;return false;}
        if(flag==0)hurt->visible[part]=true;
        for(int n=0;n<2;n++){
            uint64_t *timer=hurt->blink_timers+part*2+n;
            if(vm->time_ms<*timer){game->error_rule=36+part*4+n;return false;}
            if(flag==1&&vm->time_ms-*timer>=(uint64_t)(n?50:20)){
                *timer=vm->time_ms;hurt->visible[part]=n==0;
            }
        }
        if(flag==2)hurt->visible[part]=false;
    }
    if(!helpers(vm)){game->error_rule=51;return false;}
    if(!execute_range(game,897,906))return false;
    if(vm->time_ms<hurt->immunity_timer){game->error_rule=907;return false;}
    WfVmEntity *mode=vm->entities+unique(vm,82);
    if(!isfinite(mode->values[0])||!isfinite(mode->values[2])||!isfinite(mode->values[3])){game->error_rule=907;return false;}
    if(mode->values[0]==1&&mode->values[2]==1&&vm->time_ms-hurt->immunity_timer>=HURT_IMMUNITY_DELAY){
        mode->values[3]-=1;hurt->immunity_timer=vm->time_ms;
        if(!isfinite(mode->values[3])){game->error_rule=907;return false;}
    }
    return execute_range(game,908,920);
}
static bool transaction(WfMovementGame *game,WfPlayerHurt *hurt,bool early){
    if(!game||!hurt||!hurt->enabled||!valid(&game->vm))return false;
    WfVm saved=game->vm;WfPlayerHurt next=*hurt;
    WfVmEntity *entities=malloc(saved.capacity*sizeof(*entities));
    if(!entities)return false;
    memcpy(entities,saved.entities,saved.capacity*sizeof(*entities));
    bool ok=early?before(game,&next):execute_range(game,1288,1289);
    if(ok)*hurt=next;
    else{memcpy(saved.entities,entities,saved.capacity*sizeof(*entities));game->vm=saved;}
    free(entities);return ok;
}
bool wf_player_hurt_before(WfMovementGame *game,WfPlayerHurt *hurt){return transaction(game,hurt,true);}
bool wf_player_hurt_grass(WfMovementGame *game,WfPlayerHurt *hurt){return transaction(game,hurt,false);}
