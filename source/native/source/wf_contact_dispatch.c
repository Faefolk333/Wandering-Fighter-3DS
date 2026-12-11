#include "wf_contact_dispatch.h"
#include <stdlib.h>
#include <string.h>
int wf_contact_dispatch(WfVm *vm,const WfRule *rule,const WfMask *shapes,
    uint64_t first,uint64_t second,WfContactState *state){
    if(!vm||!rule||!state||!vm->entities||vm->count>WF_VM_MAX_ENTITIES||
       !rule->conditions||!rule->condition_count||
       rule->conditions[0].op!=WF_C_CONTACT)return -1;
    size_t capacity=vm->count*vm->count,count=0;
    WfContactPair *pairs=malloc((capacity?capacity:1)*sizeof(*pairs));
    WfVmEntity *saved=malloc((vm->count?vm->count:1)*sizeof(*saved));
    if(!pairs||!saved){free(pairs);free(saved);return -1;}
    WfContactState next;
    if(!wf_contacts_prepare(shapes,vm->count,first,second,state,&next,pairs,capacity,&count)){
        free(pairs);free(saved);return -1;
    }
    WfVm before=*vm;
    memcpy(saved,vm->entities,vm->count*sizeof(*saved));
    int executed=0;
    for(size_t i=0;i<count;i++){
        int result=wf_rule_execute_pair(vm,rule,pairs[i].first,pairs[i].second);
        if(result<0){
            memcpy(before.entities,saved,before.count*sizeof(*saved));
            *vm=before;
            free(pairs);free(saved);return -1;
        }
        executed+=result;
    }
    *state=next;
    free(pairs);free(saved);return executed;
}
