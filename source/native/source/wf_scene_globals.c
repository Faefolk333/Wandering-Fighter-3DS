#include "wf_scene_globals.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
typedef struct {int object,identity;bool counter;double min,max;} GlobalDefinition;
#include "scene_global_data.h"
static const GlobalDefinition *definition(int id){size_t low=0,high=sizeof(global_definitions)/sizeof(*global_definitions);while(low<high){size_t middle=low+(high-low)/2;int object=global_definitions[middle].object;if(object<id)low=middle+1;else if(object>id)high=middle;else return global_definitions+middle;}return NULL;}
bool wf_scene_globals_is_shared(int object){return definition(object)!=NULL;}
static bool valid_vm(const WfVm *vm,size_t limit){return vm&&vm->entities&&vm->count<=vm->capacity&&vm->capacity<=limit;}
static int find(const WfSceneGlobals *s,int identity){for(size_t i=0;i<s->count;i++)if(s->entries[i].identity==identity)return (int)i;return -1;}
bool wf_scene_globals_valid(const WfSceneGlobals *s){
    if(!s||s->count>WF_VM_MAX_ENTITIES)return false;
    for(int i=0;i<64;i++)if(!isfinite(s->system[i]))return false;
    for(size_t i=0;i<s->count;i++){
        const GlobalDefinition *d=definition(s->entries[i].identity);
        if(!d||d->identity!=d->object)return false;
        for(size_t j=0;j<i;j++)if(s->entries[j].identity==s->entries[i].identity)return false;
        for(int j=0;j<32;j++)if(!isfinite(s->entries[i].values[j]))return false;
        if(!isfinite(s->entries[i].counter)||(d->counter&&(s->entries[i].counter<d->min||s->entries[i].counter>d->max)))return false;
    }
    return true;
}
static bool capture(WfSceneGlobals *s,const WfVm *vm,size_t limit,bool coherent){
    if(!wf_scene_globals_valid(s)||!valid_vm(vm,limit))return false;
    WfSceneGlobals *next=malloc(sizeof(*next));if(!next)return false;*next=*s;
    bool ok=true;int present[WF_VM_MAX_ENTITIES];size_t count=0;
    for(size_t i=0;i<vm->count&&ok;i++)if(vm->entities[i].alive){
        const WfVmEntity *e=vm->entities+i;const GlobalDefinition *d=definition(e->object);if(!d)continue;
        bool duplicate=false;for(size_t j=0;j<count;j++)if(present[j]==d->identity)duplicate=true;
        if(duplicate&&!coherent)ok=false;
        if(!ok)break;
        if(!duplicate)present[count++]=d->identity;
        for(int j=0;j<32;j++)if(!isfinite(e->values[j]))ok=false;
        if(!isfinite(e->counter)||(d->counter&&(!e->counter_bounded||e->counter_min!=d->min||e->counter_max!=d->max||e->counter<d->min||e->counter>d->max)))ok=false;
        if(!ok)break;
        int slot=find(next,d->identity);if(slot<0){if(next->count==WF_VM_MAX_ENTITIES){ok=false;break;}slot=(int)next->count++;}
        if(duplicate){for(int j=0;j<32;j++)if(next->entries[slot].values[j]!=e->values[j])ok=false;if(next->entries[slot].counter!=e->counter)ok=false;continue;}
        next->entries[slot].identity=d->identity;next->entries[slot].counter=e->counter;
        memcpy(next->entries[slot].values,e->values,sizeof(e->values));
    }
    if(ok)*s=*next;
    free(next);return ok;
}
static bool restore(const WfSceneGlobals *s,WfVm *vm,size_t limit){
    if(!wf_scene_globals_valid(s)||!valid_vm(vm,limit))return false;
    WfVmEntity *next=malloc((vm->count?vm->count:1)*sizeof(*next));if(!next)return false;memcpy(next,vm->entities,vm->count*sizeof(*next));bool ok=true;
    for(size_t i=0;i<vm->count&&ok;i++)if(next[i].alive){
        WfVmEntity *e=next+i;const GlobalDefinition *d=definition(e->object);if(!d)continue;
        int slot=find(s,d->identity);if(slot<0)continue;
        memcpy(e->values,s->entries[slot].values,sizeof(e->values));
        if(d->counter){if(!e->counter_bounded||e->counter_min!=d->min||e->counter_max!=d->max){ok=false;break;}e->counter=s->entries[slot].counter;}
    }
    if(ok)memcpy(vm->entities,next,vm->count*sizeof(*next));
    free(next);return ok;
}
bool wf_scene_globals_capture(WfSceneGlobals *s,const WfVm *vm){return capture(s,vm,WF_VM_MAX_ENTITIES,false);}
bool wf_scene_globals_restore(const WfSceneGlobals *s,WfVm *vm){return restore(s,vm,WF_VM_MAX_ENTITIES);}
bool wf_scene_globals_capture_large(WfSceneGlobals *s,const WfVm *vm){return capture(s,vm,WF_VM_LARGE_MAX_ENTITIES,false);}
bool wf_scene_globals_restore_large(const WfSceneGlobals *s,WfVm *vm){return restore(s,vm,WF_VM_LARGE_MAX_ENTITIES);}
bool wf_scene_globals_capture_coherent_large(WfSceneGlobals *s,const WfVm *vm){return capture(s,vm,WF_VM_LARGE_MAX_ENTITIES,true);}
static bool publish_shared(WfSceneGlobals *s,WfVm *vm,size_t slot,size_t limit){
    if(!wf_scene_globals_valid(s)||!valid_vm(vm,limit)||slot>=vm->count)return false;
    WfVmEntity *e=vm->entities+slot;const GlobalDefinition *d=definition(e->object);if(!d)return true;
    for(int i=0;i<32;i++)if(!isfinite(e->values[i]))return false;
    int saved=find(s,d->identity);
    if(saved<0){if(s->count==WF_VM_MAX_ENTITIES||!isfinite(e->counter)||(d->counter&&(!e->counter_bounded||e->counter_min!=d->min||e->counter_max!=d->max||e->counter<d->min||e->counter>d->max)))return false;for(size_t i=0;i<vm->count;i++){const GlobalDefinition *other=definition(vm->entities[i].object);if(other&&other->identity==d->identity)for(int j=0;j<32;j++)if(vm->entities[i].values[j]!=e->values[j])return false;}saved=(int)s->count++;s->entries[saved].identity=d->identity;s->entries[saved].counter=e->counter;}
    memcpy(s->entries[saved].values,e->values,sizeof(e->values));
    for(size_t i=0;i<vm->count;i++){const GlobalDefinition *other=definition(vm->entities[i].object);if(i!=slot&&other&&other->identity==d->identity)memcpy(vm->entities[i].values,e->values,sizeof(e->values));}
    return true;
}
bool wf_scene_globals_publish_shared_large(WfSceneGlobals *s,WfVm *vm,size_t slot){return publish_shared(s,vm,slot,WF_VM_LARGE_MAX_ENTITIES);}
bool wf_scene_globals_capture_coherent_extended(WfSceneGlobals *s,const WfVm *vm){return capture(s,vm,WF_VM_SCENE_MAX_ENTITIES,true);}
bool wf_scene_globals_restore_extended(const WfSceneGlobals *s,WfVm *vm){return restore(s,vm,WF_VM_SCENE_MAX_ENTITIES);}
bool wf_scene_globals_publish_shared_extended(WfSceneGlobals *s,WfVm *vm,size_t slot){return publish_shared(s,vm,slot,WF_VM_SCENE_MAX_ENTITIES);}
