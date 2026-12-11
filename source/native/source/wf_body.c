#include "wf_body.h"
#include <math.h>
#include <limits.h>
typedef struct {int object,index,comparison,negated;double value;} BodyCondition;
typedef struct {int part,code,value,x,y;} BodyAction;
typedef struct {const BodyCondition *conditions;size_t condition_count;const BodyAction *actions;size_t action_count;bool edge;int index;} BodyRule;
#include "body_data.h"
_Static_assert(sizeof(body_rules)/sizeof(body_rules[0])<=WF_BODY_RULE_CAPACITY,"body rule capacity");
static const WfVmEntity *entity(const WfVm *vm,int object){
    const WfVmEntity *result=NULL;
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive&&vm->entities[i].object==object){if(result)return NULL;result=vm->entities+i;}
    return result;
}
static bool compare(double a,double b,int op){
    switch(op){case 0:return a==b;case 1:return a!=b;case 2:return a<=b;case 3:return a<b;case 4:return a>=b;case 5:return a>b;default:return false;}
}
void wf_body_init(WfBody *body){
    *body=(WfBody){0};
    for(int i=0;i<WF_BODY_PARTS;i++){
        wf_animation_init(&body->parts[i].animation);body->parts[i].image=-1;
        body->parts[i].x=body_initial_positions[i][0];body->parts[i].y=body_initial_positions[i][1];
    }
}
static bool body_rules_range(WfBody *body,const WfVm *vm,int first,int last){
    if(!body||!vm||!vm->entities||vm->count>WF_VM_MAX_ENTITIES)return false;
    const WfVmEntity *parent=entity(vm,80);
    if(!parent||!entity(vm,1)||!entity(vm,82))return false;
    WfBody next=*body;
    for(size_t r=0;r<sizeof(body_rules)/sizeof(body_rules[0]);r++){
        const BodyRule *rule=body_rules+r;bool pass=true;
        if(rule->index<first||rule->index>last)continue;
        for(size_t c=0;c<rule->condition_count;c++){
            BodyCondition condition=rule->conditions[c];double value;
            if(condition.index==-1&&condition.object==77)value=next.parts[1].animation.frame;
            else {
                const WfVmEntity *e=entity(vm,condition.object);
                if(!e||condition.index<0||condition.index>=32)return false;
                value=e->values[condition.index];
            }
            if(compare(value,condition.value,condition.comparison)==(bool)condition.negated){pass=false;break;}
        }
        bool was=next.previous[r];next.previous[r]=pass;
        if(!pass||(rule->edge&&was))continue;
        for(size_t a=0;a<rule->action_count;a++){
            BodyAction action=rule->actions[a];WfBodyPart *part=next.parts+action.part;
            if(action.code==1){
                double x=parent->x,y=parent->y;
                if(action.value==65535){x=0;y=0;}
                if(action.value==78){x=next.parts[2].x;y=next.parts[2].y;}
                if(action.value==77){
                    WfAnimationState state=next.parts[1].animation;state.playing=false;
                    int image=wf_animation_step(body_bank_77,sizeof(body_bank_77)/sizeof(body_bank_77[0]),&state);
                    const BodySprite *sprite=wf_body_sprite(image);if(!sprite)return false;
                    x=next.parts[1].x-sprite->hx+sprite->ax;y=next.parts[1].y-sprite->hy+sprite->ay;
                }
                part->x=x+action.x;part->y=y+action.y;
            }
            else if(action.code==23)part->animation.direction=action.value;
            else if(part->animation.animation!=action.value){
                part->animation.animation=action.value;part->animation.frame=0;
                part->animation.finished=false;part->animation.key_animation=-1;
            }
        }
    }
    *body=next;return true;
}
bool wf_body_rules(WfBody *body,const WfVm *vm){return body_rules_range(body,vm,219,815);}
bool wf_body_hitbox(WfBody *body,const WfVm *vm){return body_rules_range(body,vm,946,952);}
bool wf_body_advance(WfBody *body){
    if(!body)return false;
    WfBody next=*body;
    next.parts[0].image=wf_animation_step(body_bank_76,sizeof(body_bank_76)/sizeof(body_bank_76[0]),&next.parts[0].animation);
    next.parts[1].image=wf_animation_step(body_bank_77,sizeof(body_bank_77)/sizeof(body_bank_77[0]),&next.parts[1].animation);
    next.parts[2].image=wf_animation_step(body_bank_78,sizeof(body_bank_78)/sizeof(body_bank_78[0]),&next.parts[2].animation);
    next.parts[3].image=wf_animation_step(body_bank_79,sizeof(body_bank_79)/sizeof(body_bank_79[0]),&next.parts[3].animation);
    next.parts[4].image=wf_animation_step(body_bank_113,sizeof(body_bank_113)/sizeof(body_bank_113[0]),&next.parts[4].animation);
    for(int i=0;i<WF_BODY_PARTS;i++)if(next.parts[i].image<0)return false;
    *body=next;return true;
}
bool wf_body_prime(WfBody *body){
    if(!body)return false;
    WfBody next=*body;
    for(int i=0;i<WF_BODY_PARTS;i++)next.parts[i].animation.playing=false;
    if(!wf_body_advance(&next))return false;
    for(int i=0;i<WF_BODY_PARTS;i++)next.parts[i].animation.playing=body->parts[i].animation.playing;
    *body=next;return true;
}
bool wf_body_step(WfBody *body,const WfVm *vm){
    if(!body)return false;
    WfBody next=*body;
    if(!wf_body_rules(&next,vm)||!wf_body_hitbox(&next,vm)||!wf_body_advance(&next))return false;
    *body=next;return true;
}
const BodySprite *wf_body_sprite(int image){
    for(size_t i=0;i<sizeof(body_sprites)/sizeof(body_sprites[0]);i++)if(body_sprites[i].id==image)return body_sprites+i;
    return NULL;
}
size_t wf_body_bytes(void){return BODY_BYTES;}
bool wf_body_mask(const WfBody *body,int part,WfMask *mask){
    if(!body||!mask||part<0||part>=WF_BODY_PARTS)return false;
    const WfBodyPart *p=body->parts+part;const BodySprite *s=wf_body_sprite(p->image);
    if(!s||!isfinite(p->x)||!isfinite(p->y)||p->x<INT_MIN||p->x>INT_MAX||p->y<INT_MIN||p->y>INT_MAX)return false;
    double x=trunc(p->x)-s->hx,y=trunc(p->y)-s->hy;
    if(x<INT_MIN||x>INT_MAX-s->w||y<INT_MIN||y>INT_MAX-s->h)return false;
    *mask=(WfMask){(int)x,(int)y,s->w,s->h,body_masks+s->mask_offset,(size_t)(s->w+7)/8};return true;
}
