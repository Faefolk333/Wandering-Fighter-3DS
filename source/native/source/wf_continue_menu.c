#include "wf_continue_menu.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
typedef struct {int type,code,object,index,comparison;WfExpression expression;} MenuCondition;
typedef struct {int type,code,object,index;WfExpression expression;const char *string;} MenuAction;
typedef struct {int id,group;const MenuCondition *conditions;size_t condition_count;const MenuAction *actions;size_t action_count;} MenuRule;
#include "continue_menu_data.h"
bool wf_scene_resolve_handle(int handle,int *index){
    if(!index||handle<0||(size_t)handle>=sizeof(menu_handles)/sizeof(menu_handles[0]))return false;
    *index=menu_handles[handle];return true;
}
bool wf_scene_raw_handle(int index,int *handle){
    if(!handle||index<0)return false;
    for(size_t i=0;i<sizeof(menu_handles)/sizeof(menu_handles[0]);i++)if(menu_handles[i]==index){*handle=(int)i;return true;}
    return false;
}
const WfGrassSprite *wf_continue_menu_sprite(int image){
    for(size_t i=0;i<sizeof(menu_sprites)/sizeof(menu_sprites[0]);i++)if(menu_sprites[i].id==image)return menu_sprites+i;
    return NULL;
}
size_t wf_continue_menu_bytes(void){return MENU_BYTES;}
size_t wf_continue_menu_backdrop_count(void){return sizeof(menu_backdrops)/sizeof(menu_backdrops[0]);}
const WfMenuBackdrop *wf_continue_menu_backdrop(size_t index){return index<wf_continue_menu_backdrop_count()?menu_backdrops+index:NULL;}
static int unique(const WfVm *vm,int oid){
    int found=-1;for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive&&vm->entities[i].object==oid){if(found>=0)return -2;found=(int)i;}return found;
}
static bool input_valid(const WfInput *input){return input&&input->direction<=8;}
bool wf_continue_menu_enter(WfContinueMenu *menu,int handle,const WfVm *prior,const WfInput *held){
    int index;if(!menu||!wf_scene_resolve_handle(handle,&index)||index!=1||!prior||!prior->entities||prior->count>prior->capacity||prior->capacity>WF_VM_MAX_ENTITIES||!input_valid(held))return false;
    WfContinueMenu *next=calloc(1,sizeof(*next));if(!next)return false;
    next->loaded=true;next->pending_frame_handle=next->pending_frame_index=-1;next->previous_direction=held->direction;
    next->vm.entities=next->entities;next->vm.capacity=WF_VM_MAX_ENTITIES;next->vm.count=sizeof(menu_entities)/sizeof(menu_entities[0]);
    memcpy(next->entities,menu_entities,sizeof(menu_entities));memcpy(next->groups,menu_groups,sizeof(menu_groups));
    next->vm.input=*held;wf_input_clear_edges(&next->vm.input);
    bool ok=true;
    for(size_t n=0;n<sizeof(menu_global_ids)/sizeof(menu_global_ids[0])&&ok;n++){
        int from=unique(prior,menu_global_ids[n]),to=unique(&next->vm,menu_global_ids[n]);
        if(from==-2||to<0){ok=false;break;}
        if(from<0)continue; /* omitted source objects keep original defaults */
        WfVmEntity *e=next->entities+to;const WfVmEntity *source=prior->entities+from;
        for(int i=0;i<32;i++)if(!isfinite(source->values[i]))ok=false;
        if(!ok)break;
        memcpy(e->values,source->values,sizeof(e->values));
        if(e->counter_bounded){
            if(!isfinite(source->counter)||source->counter<e->counter_min||source->counter>e->counter_max){ok=false;break;}
            e->counter=source->counter;
        }
    }
    if(ok){*menu=*next;menu->vm.entities=menu->entities;}
    free(next);return ok;
}
static bool expression(const WfContinueMenu *menu,WfExpression expression,double *out){
    double stack[WF_VM_MAX_STACK];size_t count=0;
    for(size_t i=0;i<expression.count;i++){
        WfExprToken t=expression.tokens[i];double value;
        if(t.op==WF_E_NUMBER)value=t.value;
        else if(t.op==WF_E_ALT||t.op==WF_E_COUNTER){
            int slot=unique(&menu->vm,t.object);if(slot<0||t.index<0||t.index>=32)return false;
            value=t.op==WF_E_ALT?menu->entities[slot].values[t.index]:menu->entities[slot].counter;
        }else{
            if(count<2)return false;
            double right=stack[--count],left=stack[--count];
            switch(t.op){case WF_E_ADD:value=left+right;break;case WF_E_SUB:value=left-right;break;case WF_E_MUL:value=left*right;break;case WF_E_DIV:if(right==0)return false;value=left/right;break;default:return false;}
        }
        if(!isfinite(value)||count==WF_VM_MAX_STACK)return false;
        stack[count++]=value;
    }
    if(count!=1)return false;
    *out=stack[0];return true;
}
static bool compare(double a,double b,int op,bool *pass){
    if(!isfinite(a)||!isfinite(b))return false;
    switch(op){case 0:*pass=a==b;break;case 1:*pass=a!=b;break;case 2:*pass=a<=b;break;case 3:*pass=a<b;break;case 4:*pass=a>=b;break;case 5:*pass=a>b;break;default:return false;}return true;
}
static bool condition(WfContinueMenu *m,const MenuCondition *c,int eid,bool *pass){
    double v;if(!expression(m,c->expression,&v))return false;
    *pass=false;
    if(c->type==2||c->type==7){
        int slot=unique(&m->vm,c->object);if(slot==-2)return false;if(slot<0)return true;
        if(c->type==2&&c->code==-27&&c->index>=0&&c->index<32)return compare(m->entities[slot].values[c->index],v,c->comparison,pass);
        if(c->type==7&&c->code==-81)return compare(m->entities[slot].counter,v,c->comparison,pass);
        return false;
    }
    if(c->type==-4){
        if(v<0||v>UINT32_MAX||v!=floor(v))return false;
        if(c->code==-1)*pass=m->vm.time_ms>=(uint64_t)v;
        else if(c->code==-3){
            bool crossed=m->vm.time_ms>=(uint64_t)v;
            *pass=crossed&&!m->timer_seen[eid];if(crossed)m->timer_seen[eid]=true;
        }else if(c->code==-4){if(m->vm.time_ms<m->every[eid])return false;*pass=m->vm.time_ms-m->every[eid]>=(uint64_t)v;}
        else return false;
        return true;
    }
    if(c->type==-6&&c->code==-1){if(v<0||v>=256||v!=floor(v))return false;*pass=(m->vm.pressed_keys[(int)v/32]&(UINT32_C(1)<<((int)v%32)))!=0;return true;}
    if(c->type==32){
        /* Joystick2 predicates query the global device, even after rule0
         * destroys its nonvisual scene object (inspected Chowdren writer). */
        if(!m->vm.input.attached)return true;
        if(v<0||v>32||v!=floor(v))return false;
        if(c->code==-85)*pass=wf_input_pressed(&m->vm.input,1,(unsigned)v);
        else if(c->code==-98)*pass=wf_input_direction(&m->vm.input,1,(unsigned)v);
        else return false;
        return true;
    }
    if(c->type==-3&&c->code==-1){*pass=m->vm.time_ms==0;return true;}
    if(c->type==-1&&c->code==-6){*pass=!m->once[eid];return true;}
    if(c->type==-1&&c->code==-7){*pass=true;return true;}
    return false;
}
static bool action(WfContinueMenu *m,const MenuAction *a,const WfSaveStore *save){
    if(a->type==33){
        if(a->code==86)return wf_save_select(&m->cursor,a->string);
        if(a->code==80)return wf_save_group(&m->cursor,a->string);
        if(a->code==81)return wf_save_item(&m->cursor,a->string);
        return false;
    }
    double v;if(!expression(m,a->expression,&v))return false;
    if(a->type==2||a->type==7||a->type==32){
        int slot=unique(&m->vm,a->object);if(slot==-2)return false;if(slot<0)return true;
        WfVmEntity *e=m->entities+slot;
        if(a->code==24){e->alive=false;return true;}
        if(a->code==17){if(e->object!=37||v!=floor(v)||(v!=0&&v!=12))return false;e->animation=(int)v;return true;}
        if(a->code==131||a->code==180)v=wf_save_get(save,&m->cursor);
        if(a->type==2&&(a->code==31||a->code==32||a->code==33||a->code==131)){
            if(a->index<0||a->index>=32)return false;
            if(a->code==32)v+=e->values[a->index];
            if(a->code==33)v=e->values[a->index]-v;
            if(!isfinite(v))return false;
            e->values[a->index]=v;return true;
        }
        if(a->type==7&&(a->code==80||a->code==81||a->code==82||a->code==180)){
            if(a->code==81)v+=e->counter;
            if(a->code==82)v=e->counter-v;
            if(!isfinite(v)||!e->counter_bounded||!isfinite(e->counter_min)||!isfinite(e->counter_max)||e->counter_min>e->counter_max)return false;
            e->counter=fmax(e->counter_min,fmin(e->counter_max,v));return true;
        }
        return false;
    }
    if(a->type==-2&&a->code==0){
        if(m->vm.sample_count==32||v<0||v>INT_MAX||v!=floor(v)||!wf_audio_command(&m->vm.audio,WF_AUDIO_SAMPLE,(int)v,(unsigned)a->index,1))return false;
        m->vm.samples[m->vm.sample_count]=(int)v;m->vm.sample_flags[m->vm.sample_count++]=(unsigned)a->index;return true;
    }
    if(a->type==-1&&(a->code==6||a->code==7)){if(v<0||v>=8||v!=floor(v))return false;m->groups[(int)v]=a->code==6;return true;}
    if(a->type==-3&&a->code==2){if(v<0||v>INT_MAX||v!=floor(v)||!wf_scene_resolve_handle((int)v,&m->pending_frame_index))return false;m->pending_frame_handle=(int)v;return true;}
    if(a->type==-3&&a->code==4){m->ended=true;return true;}
    return false;
}
static bool step(WfContinueMenu *m,const WfInput *input,const WfSaveStore *checkpoint){
    m->vm.input=*input;m->vm.sample_count=0;m->vm.audio.count=0;memset(m->vm.pressed_keys,0,sizeof(m->vm.pressed_keys));
    /* Native physical buttons project to original keyboard Shift as well as
     * the original Joystick2 buttons. Scene-start rule0 chooses the input mode. */
    if(input->pressed&15)m->vm.pressed_keys[0]|=UINT32_C(1)<<16;
    if(input->direction!=m->previous_direction){
        if(input->direction==2)m->vm.pressed_keys[38/32]|=UINT32_C(1)<<(38%32);
        if(input->direction==6)m->vm.pressed_keys[40/32]|=UINT32_C(1)<<(40%32);
    }
    m->previous_direction=input->direction;
    for(size_t n=0;n<sizeof(menu_rules)/sizeof(menu_rules[0]);n++){
        const MenuRule *r=menu_rules+n;m->error_rule=r->id;
        if(r->group>=0&&!m->groups[r->group])continue;
        bool pass=true,edge=false,once=false,every=false;
        for(size_t i=0;i<r->condition_count;i++){
            bool filtered;if(!condition(m,r->conditions+i,r->id,&filtered))return false;
            if(!filtered){pass=false;break;}
            edge|=r->conditions[i].type==-1&&r->conditions[i].code==-7;
            once|=r->conditions[i].type==-1&&r->conditions[i].code==-6;
            every|=r->conditions[i].type==-4&&r->conditions[i].code==-4;
        }
        bool old=m->previous[r->id];m->previous[r->id]=pass;
        if(!pass||(edge&&old))continue;
        for(size_t i=0;i<r->action_count;i++)if(!action(m,r->actions+i,checkpoint))return false;
        if(once)m->once[r->id]=true;
        if(every)m->every[r->id]=m->vm.time_ms;
    }
    m->error_rule=0;m->vm.time_ms+=20;return true;
}
bool wf_continue_menu_step(WfContinueMenu *menu,const WfInput *input,const WfSaveStore *checkpoint){
    if(!menu||!menu->loaded||menu->vm.entities!=menu->entities||menu->vm.count>menu->vm.capacity||menu->vm.capacity>WF_VM_MAX_ENTITIES||menu->vm.sample_count>32||!input_valid(input)||!checkpoint||checkpoint->count>checkpoint->capacity||(checkpoint->count&&!checkpoint->entries)||menu->vm.time_ms>UINT64_MAX-20)return false;
    for(size_t i=0;i<checkpoint->count;i++){
        const WfSaveEntry *e=checkpoint->entries+i;
        if(!memchr(e->filename,0,sizeof(e->filename))||!memchr(e->group,0,sizeof(e->group))||!memchr(e->item,0,sizeof(e->item)))return false;
    }
    if(menu->ended||menu->pending_frame_index>=0)return true;
    WfContinueMenu *next=malloc(sizeof(*next));if(!next)return false;*next=*menu;next->vm.entities=next->entities;
    bool ok=step(next,input,checkpoint);
    if(ok){*menu=*next;menu->vm.entities=menu->entities;}else menu->error_rule=next->error_rule;
    free(next);return ok;
}
bool wf_continue_menu_credit_glyphs(const WfContinueMenu *menu,WfGoldGlyph *glyphs,size_t capacity,size_t *count){
    if(!menu||!menu->loaded||menu->vm.entities!=menu->entities||menu->vm.count>menu->vm.capacity||menu->vm.capacity>WF_VM_MAX_ENTITIES||!glyphs||!count)return false;
    int slot=unique(&menu->vm,36);if(slot<0)return false;const WfVmEntity *e=menu->entities+slot;
    if(!isfinite(e->counter)||e->counter<0||e->counter>99||e->counter!=floor(e->counter)||!isfinite(e->x)||!isfinite(e->y)||e->x<INT_MIN||e->x>INT_MAX||e->y<INT_MIN||e->y>INT_MAX)return false;
    WfGoldGlyph next[2];size_t used=0;unsigned number=(unsigned)e->counter;int64_t right=(int)e->x;
    do{
        const WfGrassSprite *s=wf_continue_menu_sprite(menu_digits[number%10]);if(!s||used==2||used==capacity)return false;
        right-=s->w;int64_t top=(int64_t)e->y-s->h;if(right<INT_MIN||top<INT_MIN||top>INT_MAX)return false;
        next[used++]=(WfGoldGlyph){s->id,(int)right,(int)top};number/=10;
    }while(number);
    memcpy(glyphs,next,used*sizeof(*glyphs));*count=used;return true;
}
