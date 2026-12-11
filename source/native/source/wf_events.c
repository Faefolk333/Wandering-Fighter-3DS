#include "wf_events.h"
#include <math.h>
#include <string.h>
#include <limits.h>
#include <stdlib.h>

/* Four independent words: never shift by a scene-global index >=64. */
typedef struct {uint64_t words[WF_VM_LARGE_MAX_ENTITIES/64];} Selection;
static bool contains(Selection s,size_t slot){return (s.words[slot/64]&(UINT64_C(1)<<(slot%64)))!=0;}
static void include(Selection *s,size_t slot){s->words[slot/64]|=UINT64_C(1)<<(slot%64);}
static void exclude(Selection *s,size_t slot){s->words[slot/64]&=~(UINT64_C(1)<<(slot%64));}
static bool any(Selection s){for(size_t i=0;i<4;i++)if(s.words[i])return true;return false;}
static Selection full(size_t count){Selection s={0};for(size_t i=0;i<count;i++)include(&s,i);return s;}
static Selection retain(Selection s,Selection candidates,Selection kept){for(size_t i=0;i<4;i++)s.words[i]=(s.words[i]&~candidates.words[i])|kept.words[i];return s;}

static bool object_matches(const WfVmEntity *entity,int object) {
    if(object<32768)return entity->object==object;
    for(unsigned i=0;i<entity->qualifier_count;i++)if(entity->qualifiers[i]==((unsigned)object&32767))return true;
    return false;
}

static Selection targets(const WfVm *vm,int object,Selection selected) {
    Selection result={0};
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive && object_matches(&vm->entities[i],object) && contains(selected,i))include(&result,i);
    return result;
}
static bool expression_valid(WfExpression expression) {
    if(!expression.tokens || !expression.count || expression.count>WF_VM_MAX_STACK)return false;
    int depth=0;
    for(size_t i=0;i<expression.count;i++) {
        WfExprToken t=expression.tokens[i];
        if(t.op<WF_E_NUMBER || t.op>WF_E_COUNTER)return false;
        if(t.op<=WF_E_ALT || t.op==WF_E_COUNTER) {
            if(t.op==WF_E_NUMBER && !isfinite(t.value))return false;
            if(t.op!=WF_E_NUMBER && (t.object<0 || t.object>65535))return false;
            if(t.op==WF_E_ALT && (t.index<0 || t.index>=32))return false;
            if(++depth>WF_VM_MAX_STACK)return false;
        } else {if(depth<2)return false;depth--;}
    }
    return depth==1;
}
static bool evaluate(const WfVm *vm,WfExpression expression,Selection selected,int current,double *result) {
    double stack[WF_VM_MAX_STACK];size_t depth=0;
    for(size_t i=0;i<expression.count;i++) {
        WfExprToken t=expression.tokens[i];double value;
        if(t.op<=WF_E_ALT || t.op==WF_E_COUNTER) {
            if(t.op==WF_E_NUMBER)value=t.value;
            else {
                int index=current;
                if(index<0 || !object_matches(&vm->entities[index],t.object)) {
                    Selection choices=targets(vm,t.object,selected);if(!any(choices))return false;
                    index=0;while(!contains(choices,(size_t)index))index++;
                }
                const WfVmEntity *e=&vm->entities[index];
                value=t.op==WF_E_X?e->x:t.op==WF_E_Y?e->y:t.op==WF_E_COUNTER?e->counter:e->values[t.index];
            }
            if(!isfinite(value))return false;
            stack[depth++]=value;
        } else {
            double b=stack[--depth],a=stack[--depth];
            if(t.op==WF_E_DIV && b==0)return false;
            value=t.op==WF_E_ADD?a+b:t.op==WF_E_SUB?a-b:t.op==WF_E_MUL?a*b:a/b;
            if(!isfinite(value))return false;
            stack[depth++]=value;
        }
    }
    *result=stack[0];return true;
}
static bool compare(double a,double b,int mode) {
    switch(mode) {case 0:return a==b;case 1:return a!=b;case 2:return a<=b;case 3:return a<b;case 4:return a>=b;case 5:return a>b;default:return false;}
}
static bool mask_valid(const WfMask *mask) {
    return mask->width>=0 && mask->height>=0 &&
        (!(mask->width && mask->height) || mask->pixels) && mask->stride>=((size_t)mask->width+7)/8;
}
static bool entity_mask(const WfVmEntity *entity,WfMask *mask) {
    if(!isfinite(entity->x) || !isfinite(entity->y) || entity->x<INT_MIN || entity->x>INT_MAX || entity->y<INT_MIN || entity->y>INT_MAX)return false;
    *mask=entity->mask;
    if(!mask_valid(mask))return false;
    int64_t x=(int)entity->x+(int64_t)entity->mask_offset_x,y=(int)entity->y+(int64_t)entity->mask_offset_y;
    if(x<INT_MIN || x>INT_MAX || y<INT_MIN || y>INT_MAX)return false;
    mask->x=(int)x;mask->y=(int)y;return true;
}
static int execute_selected(WfVm *vm,const WfRule *rule,Selection initial_selection,size_t limit) {
    if(!vm || !rule || vm->count>limit || (vm->count && !vm->entities) ||
       (rule->condition_count && !rule->conditions) || (rule->action_count && !rule->actions))return -1;
    if(vm->background_count && !vm->background)return -1;
    for(size_t i=0;i<vm->background_count;i++)if(!mask_valid(&vm->background[i]))return -1;
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].qualifier_count>8)return -1;
    for(size_t i=0;i<rule->condition_count;i++) {
        WfCondition c=rule->conditions[i];
        if(c.op<WF_C_ALWAYS || c.op>WF_C_COUNTER || c.op==WF_C_CONTACT)return -1;
        if(c.op==WF_C_ANIMATION_FINISHED && (c.object<0||c.object>65535))return -1;
        if(c.op==WF_C_EDGE && (c.negated || rule->original_index<0 || rule->original_index>=2048))return -1;
        if(c.op==WF_C_ALT && (c.object<0 || c.object>65535 || c.index<0 || c.index>=32 || c.comparison<0 || c.comparison>5))return -1;
        if(c.op==WF_C_COUNTER && (c.object<0||c.object>65535||c.comparison<0||c.comparison>5))return -1;
        if(c.op!=WF_C_ALWAYS && c.op!=WF_C_START && c.op!=WF_C_EDGE && c.op!=WF_C_OVERLAP && c.op!=WF_C_BACKDROP && !expression_valid(c.expression))return -1;
        if(c.op>=WF_C_JOY_PRESSED && c.op<=WF_C_JOY_DIRECTION && c.index!=1)return -1;
        if((c.op==WF_C_OVERLAP || c.op==WF_C_BACKDROP) && (c.object<0 || c.object>65535 || (c.op==WF_C_OVERLAP && (c.index<0 || c.index>65535))))return -1;
    }
    for(size_t i=0;i<rule->action_count;i++) {
        WfAction a=rule->actions[i];
        if(a.op<WF_A_SET_ALT || a.op>WF_A_SUB_COUNTER || a.object<0 || a.object>65535 ||
           (a.op<=WF_A_SUB_ALT && (a.index<0 || a.index>=32)) || !expression_valid(a.expression))return -1;
        if(a.op==WF_A_SAMPLE && (a.index<0 || a.index>1))return -1;
    }
    Selection selected=initial_selection;
    bool edge=false;
    for(size_t i=0;i<rule->condition_count;i++)if(rule->conditions[i].op==WF_C_EDGE)edge=true;
    for(size_t i=0;i<rule->condition_count;i++) {
        WfCondition c=rule->conditions[i];double value=0;bool matches=false;
        if(c.op==WF_C_OVERLAP || c.op==WF_C_BACKDROP) {
            Selection candidates=targets(vm,c.object,selected),others={0},kept={0},matched_other={0};
            if(c.op==WF_C_OVERLAP)others=targets(vm,c.index,selected);
            for(size_t j=0;j<vm->count;j++)if(contains(candidates,j)) {
                WfMask a;if(!entity_mask(&vm->entities[j],&a))return -1;
                bool overlaps=false;Selection partners={0};
                if(c.op==WF_C_BACKDROP) {
                    for(size_t k=0;k<vm->background_count;k++)if(wf_masks_overlap(&a,&vm->background[k]))overlaps=true;
                } else for(size_t k=0;k<vm->count;k++)if(k!=j && contains(others,k)) {
                    WfMask b;if(!entity_mask(&vm->entities[k],&b))return -1;
                    if(wf_masks_overlap(&a,&b)){overlaps=true;include(&partners,k);}
                }
                if(overlaps!=c.negated){include(&kept,j);if(!c.negated)for(size_t k=0;k<4;k++)matched_other.words[k]|=partners.words[k];}
            }
            selected=retain(selected,candidates,kept);if(!any(kept))goto predicate_false;
            if(any(matched_other))selected=retain(selected,others,matched_other);
            continue;
        }
        if(c.op==WF_C_ALT || c.op==WF_C_ANIMATION_FINISHED || c.op==WF_C_COUNTER) {
            Selection candidates=targets(vm,c.object,selected),kept={0};
            for(size_t j=0;j<vm->count;j++)if(contains(candidates,j)) {
                if(!evaluate(vm,c.expression,selected,(int)j,&value))return -1;
                bool match;
                if(c.op==WF_C_ALT){
                    if(!isfinite(vm->entities[j].values[c.index]))return -1;
                    match=compare(vm->entities[j].values[c.index],value,c.comparison);
                }else if(c.op==WF_C_COUNTER){if(!isfinite(vm->entities[j].counter))return -1;match=compare(vm->entities[j].counter,value,c.comparison);}
                else match=vm->entities[j].animation_finished&&vm->entities[j].animation==value;
                if(match!=c.negated)include(&kept,j);
            }
            selected=retain(selected,candidates,kept);if(!any(kept))goto predicate_false;
            continue;
        }
        if(c.op==WF_C_ALWAYS || c.op==WF_C_EDGE)matches=true;
        else if(c.op==WF_C_START)matches=vm->time_ms==0;
        else {
            if(!evaluate(vm,c.expression,selected,-1,&value) || value<0 || value>255 || value!=floor(value))return -1;
            unsigned n=(unsigned)value;
            if(c.op==WF_C_KEY_HELD || c.op==WF_C_KEY_PRESSED)matches=((c.op==WF_C_KEY_HELD?vm->keys[n/32]:vm->pressed_keys[n/32])&(UINT32_C(1)<<(n%32)))!=0;
            else if(c.op==WF_C_JOY_PRESSED)matches=wf_input_pressed(&vm->input,1,n);
            else if(c.op==WF_C_JOY_RELEASED)matches=wf_input_released(&vm->input,1,n);
            else matches=wf_input_direction(&vm->input,1,n);
        }
        if(matches==c.negated)goto predicate_false;
    }
    if(edge && vm->previous[rule->original_index])return 0;
    size_t saved_samples=vm->sample_count;
    if(saved_samples>32)return -1;
    WfVmEntity *saved=malloc((vm->count?vm->count:1)*sizeof(*saved));if(!saved)return -1;
    int saved_commands[32];unsigned saved_flags[32];
    memcpy(saved_commands,vm->samples,sizeof(saved_commands));memcpy(saved_flags,vm->sample_flags,sizeof(saved_flags));
    if(vm->count)memcpy(saved,vm->entities,vm->count*sizeof(*saved));
    for(size_t i=0;i<rule->action_count;i++) {
        WfAction a=rule->actions[i];Selection candidates=targets(vm,a.object,selected);
        if(a.op==WF_A_SAMPLE){
            double value;
            if(!evaluate(vm,a.expression,selected,-1,&value)||value<0||value>65535||value!=floor(value)||vm->sample_count==32)goto rollback;
            vm->sample_flags[vm->sample_count]=(unsigned)a.index;
            vm->samples[vm->sample_count++]=(int)value;continue;
        }
        for(size_t j=0;j<vm->count;j++)if(contains(candidates,j)) {
            double value;
            if(!evaluate(vm,a.expression,selected,(int)j,&value))goto rollback;
            WfVmEntity *e=&vm->entities[j];
            if(a.op==WF_A_COUNTER || a.op==WF_A_ADD_COUNTER || a.op==WF_A_SUB_COUNTER){
                if(a.op!=WF_A_COUNTER){
                    if(!isfinite(e->counter))goto rollback;
                    value=e->counter+(a.op==WF_A_ADD_COUNTER?value:-value);
                    if(!isfinite(value))goto rollback;
                }
                if(e->counter_bounded){
                    if(!isfinite(e->counter_min)||!isfinite(e->counter_max)||e->counter_min>e->counter_max)goto rollback;
                    value=fmax(e->counter_min,fmin(e->counter_max,value));
                }
                e->counter=value;continue;
            }
            if(a.op==WF_A_PARAGRAPH){
                if(value<0||value>INT_MAX||value!=floor(value))goto rollback;
                e->paragraph=(int)value;continue;
            }
            if(a.op==WF_A_SET_ALT)e->values[a.index]=value;
            else if(a.op==WF_A_ADD_ALT)e->values[a.index]+=value;
            else if(a.op==WF_A_SUB_ALT)e->values[a.index]-=value;
            else if(a.op==WF_A_SET_X)e->x=value;
            else e->y=value;
            if(!isfinite(e->x) || !isfinite(e->y) || (a.op<=WF_A_SUB_ALT && !isfinite(e->values[a.index])))goto rollback;
        }
    }
    if(edge)vm->previous[rule->original_index]=true;
    free(saved);
    return 1;
predicate_false:
    if(edge)vm->previous[rule->original_index]=false;
    return 0;
rollback:
    vm->sample_count=saved_samples;
    memcpy(vm->samples,saved_commands,sizeof(saved_commands));memcpy(vm->sample_flags,saved_flags,sizeof(saved_flags));
    if(vm->count)memcpy(vm->entities,saved,vm->count*sizeof(*saved));
    free(saved);
    return -1;
}
int wf_rule_execute(WfVm *vm,const WfRule *rule){
    if(!vm||vm->count>64)return -1;
    return execute_selected(vm,rule,full(vm->count),64);
}
static int execute_pair(WfVm *vm,const WfRule *rule,size_t first,size_t second,size_t limit){
    if(!vm||!rule||!rule->conditions||!rule->condition_count||!vm->entities||vm->count>limit||first>=vm->count||second>=vm->count||first==second)return -1;
    WfCondition trigger=rule->conditions[0];
    if(trigger.op!=WF_C_CONTACT||trigger.negated||trigger.object<0||trigger.object>65535||trigger.index<0||trigger.index>65535)return -1;
    WfVmEntity *a=vm->entities+first,*b=vm->entities+second;
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].qualifier_count>8)return -1;
    if(a->qualifier_count>8||b->qualifier_count>8||!a->alive||!b->alive||!object_matches(a,trigger.object)||!object_matches(b,trigger.index))return -1;
    WfMask shape_a,shape_b;
    if(!entity_mask(a,&shape_a)||!entity_mask(b,&shape_b))return -1;
    if(!wf_masks_overlap(&shape_a,&shape_b))return 0;
    Selection selected=full(vm->count);
    for(size_t i=0;i<vm->count;i++)if(object_matches(vm->entities+i,trigger.object)||object_matches(vm->entities+i,trigger.index))exclude(&selected,i);
    include(&selected,first);include(&selected,second);
    WfRule remaining=*rule;remaining.conditions++;remaining.condition_count--;
    return execute_selected(vm,&remaining,selected,limit);
}
int wf_rule_execute_pair(WfVm *vm,const WfRule *rule,size_t first,size_t second){return execute_pair(vm,rule,first,second,64);}
static bool large_shape(const WfVm *vm){return vm&&vm->count<=vm->capacity&&vm->capacity<=WF_VM_LARGE_MAX_ENTITIES;}
int wf_rule_execute_large(WfVm *vm,const WfRule *rule){if(!large_shape(vm))return -1;return execute_selected(vm,rule,full(vm->count),WF_VM_LARGE_MAX_ENTITIES);}
int wf_rule_execute_large_pair(WfVm *vm,const WfRule *rule,size_t first,size_t second){if(!large_shape(vm))return -1;return execute_pair(vm,rule,first,second,WF_VM_LARGE_MAX_ENTITIES);}
