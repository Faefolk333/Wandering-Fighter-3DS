#include "wf_gold.h"
#include "wf_contact_dispatch.h"
#include <limits.h>
#include <math.h>
#include "gold_solid_rules.h"
bool wf_gold_solid_step(WfVm *vm,WfGold *gold){
    if(!vm||!gold||!vm->entities||vm->count>WF_VM_MAX_ENTITIES)return false;
    WfMask shapes[WF_VM_MAX_ENTITIES]={0};uint64_t coins=0,solids=0;
    for(size_t i=0;i<vm->count;i++){
        const WfVmEntity *e=vm->entities+i;if(!e->alive)continue;
        if(e->qualifier_count>8)return false;
        bool solid=false;
        for(unsigned q=0;q<e->qualifier_count;q++)if(e->qualifiers[q]==24)solid=true;
        if(e->object!=129&&!solid)continue;
        if(!isfinite(e->x)||!isfinite(e->y)||e->x<INT_MIN||e->x>INT_MAX||e->y<INT_MIN||e->y>INT_MAX)return false;
        int64_t x=(int)e->x+(int64_t)e->mask_offset_x,y=(int)e->y+(int64_t)e->mask_offset_y;
        if(x<INT_MIN||x>INT_MAX||y<INT_MIN||y>INT_MAX)return false;
        shapes[i]=e->mask;shapes[i].x=(int)x;shapes[i].y=(int)y;
        if(e->object==129)coins|=UINT64_C(1)<<i;
        if(solid)solids|=UINT64_C(1)<<i;
    }
    return wf_contact_dispatch(vm,original_rules,shapes,coins,solids,&gold->solids)>=0;
}
