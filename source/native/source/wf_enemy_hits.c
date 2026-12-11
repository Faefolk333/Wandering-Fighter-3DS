#include "wf_enemy_hits.h"
#include "wf_contact_dispatch.h"
#include "enemy_hit_rules.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
bool wf_enemy_hits_step(WfMovementGame *game,const WfBody *body,WfEnemyHits *hits){
    if(!game||!body||!hits||!game->vm.entities||!game->vm.count||
       game->vm.count>WF_VM_MAX_ENTITIES)return false;
    WfVm *vm=&game->vm;WfVm before=*vm;
    WfVmEntity *saved=malloc(vm->count*sizeof(*saved));
    if(!saved)return false;
    memcpy(saved,vm->entities,vm->count*sizeof(*saved));
    WfContactState next=hits->grass;
    WfMask shapes[WF_VM_MAX_ENTITIES]={0},helper;
    uint64_t first=0,second=0;bool ok=wf_body_mask(body,4,&helper);
    if(!ok)goto done;
    for(size_t i=0;i<vm->count;i++){
        WfVmEntity *e=vm->entities+i;
        if(!e->alive)continue;
        if(e->object==113){
            if(first){ok=false;goto done;}
            first=UINT64_C(1)<<i;
            const WfBodyPart *part=body->parts+4;
            e->x=part->x;e->y=part->y;e->mask=helper;
            e->mask_offset_x=helper.x-(int)part->x;
            e->mask_offset_y=helper.y-(int)part->y;
            e->animation=part->animation.animation;e->frame=part->animation.frame;
            e->animation_finished=part->animation.finished;
            shapes[i]=helper;
        }else if(e->object==246){
            if(!isfinite(e->x)||!isfinite(e->y)||e->x<INT_MIN||e->x>INT_MAX||
               e->y<INT_MIN||e->y>INT_MAX){ok=false;goto done;}
            int64_t x=(int)e->x+(int64_t)e->mask_offset_x;
            int64_t y=(int)e->y+(int64_t)e->mask_offset_y;
            if(x<INT_MIN||x>INT_MAX||y<INT_MIN||y>INT_MAX){ok=false;goto done;}
            shapes[i]=e->mask;shapes[i].x=(int)x;shapes[i].y=(int)y;
            second|=UINT64_C(1)<<i;
        }
    }
    if(!first){ok=false;goto done;}
    for(size_t i=0;i<sizeof(original_rules)/sizeof(original_rules[0]);i++){
        const WfRule *rule=original_rules+i;
        int result=rule->original_index==1295?
            wf_contact_dispatch(vm,rule,shapes,first,second,&next):wf_rule_execute(vm,rule);
        if(result<0){game->error_rule=rule->original_index;ok=false;goto done;}
    }
done:
    if(ok)hits->grass=next;
    else{memcpy(before.entities,saved,before.count*sizeof(*saved));*vm=before;}
    free(saved);return ok;
}
