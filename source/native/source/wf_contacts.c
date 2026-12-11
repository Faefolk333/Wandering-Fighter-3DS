#include "wf_contacts.h"
#include <stdlib.h>
#include <string.h>
bool wf_contacts_prepare(const WfMask *shapes,size_t count,uint64_t first,uint64_t second,
    const WfContactState *previous,WfContactState *next,WfContactPair *pairs,
    size_t capacity,size_t *pair_count){
    if(!previous||!next||!pair_count||count>64||(count&&!shapes)||capacity>4096||(capacity&&!pairs)||(first&second))return false;
    uint64_t valid=count==64?UINT64_MAX:(UINT64_C(1)<<count)-1;
    if((first|second)&~valid)return false;
    for(size_t i=0;i<count;i++)if((first|second)&(UINT64_C(1)<<i)){
        const WfMask *m=shapes+i;
        if(m->width<0||m->height<0||m->stride<((size_t)m->width+7)/8||
            (m->width&&m->height&&!m->pixels))return false;
    }
    WfContactPair *pending=capacity?malloc(capacity*sizeof(*pending)):NULL;
    if(capacity&&!pending)return false;
    WfContactState state={previous->first&first,previous->second&second};
    uint64_t touched_second=0;size_t used=0;
    for(size_t i=0;i<count;i++)if(first&(UINT64_C(1)<<i)){
        uint64_t bit1=UINT64_C(1)<<i;bool touching=false;
        for(size_t j=0;j<count;j++)if(second&(UINT64_C(1)<<j)){
            if(!wf_masks_overlap(shapes+i,shapes+j))continue;
            uint64_t bit2=UINT64_C(1)<<j;touching=true;touched_second|=bit2;
            if((state.first&bit1)&&(state.second&bit2))continue;
            if(used==capacity){free(pending);return false;}
            state.first|=bit1;state.second|=bit2;
            pending[used++]=(WfContactPair){(uint8_t)i,(uint8_t)j};
        }
        if(!touching)state.first&=~bit1;
    }
    state.second&=touched_second;
    if(used)memcpy(pairs,pending,used*sizeof(*pairs));
    free(pending);*next=state;*pair_count=used;return true;
}
