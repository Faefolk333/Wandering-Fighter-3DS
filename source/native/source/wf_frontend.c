#include "wf_frontend.h"
#include "wf_continue_menu.h"
#include <limits.h>
#include <inttypes.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
typedef struct {int type,code,object,index,comparison;WfExpression expression;} FrontCondition;
enum {FRONT_E_GLOBAL=100,FRONT_E_INI=101};
typedef struct {int type,code,object,index;WfExpression expression;const char *string;int position_y,created;} FrontAction;
typedef struct {int scene,id,group;const FrontCondition *conditions;size_t condition_count;const FrontAction *actions;size_t action_count;} FrontRule;
typedef struct {int scene;WfVmEntity entity;bool visible;int direction;bool creatable,local;} FrontTemplate;
typedef struct {int scene,width,height;size_t initial;bool groups[WF_FRONT_GROUP_CAPACITY];} FrontScene;
typedef struct {int scene,object,image;const WfAnimation *bank;size_t count;int paragraph;} FrontVisual;
typedef struct {int scene,object;const int *images;size_t count;int display;} FrontCounter;
typedef struct {int scene,object;const WfPathNode *nodes;size_t count;bool loop,reposition,moving,reverse;} FrontPath;
#include "frontend_data.h"
static const FrontScene *profile(int scene){for(size_t i=0;i<sizeof(front_scenes)/sizeof(front_scenes[0]);i++)if(front_scenes[i].scene==scene)return front_scenes+i;return NULL;}
static const FrontTemplate *definition(int scene,int object){for(size_t i=0;i<sizeof(front_definitions)/sizeof(front_definitions[0]);i++)if(front_definitions[i].scene==scene&&front_definitions[i].entity.object==object)return front_definitions+i;return NULL;}
bool wf_frontend_camera(const WfFrontEnd *f,int *x,int *y){
    const FrontScene *p=f?profile(f->scene):NULL;
    if(!p||!f->loaded||f->vm.entities!=f->entities||f->vm.count>WF_VM_MAX_ENTITIES||!x||!y||f->camera_x<0||f->camera_y<0||f->camera_x>p->width-320||f->camera_y>p->height-200)return false;
    *x=f->camera_x;*y=f->camera_y;return true;
}
bool wf_frontend_draw_order(const WfFrontEnd *f,size_t *slots,size_t capacity,size_t *count){
    int x,y;if(!slots||!count||!wf_frontend_camera(f,&x,&y)||capacity<f->vm.count)return false;
    size_t ordered[WF_VM_MAX_ENTITIES],n=0;
    for(size_t i=0;i<f->vm.count;i++)if(f->entities[i].alive){size_t j=n;while(j&&f->order[ordered[j-1]]>f->order[i]){ordered[j]=ordered[j-1];j--;}ordered[j]=i;n++;}
    memcpy(slots,ordered,n*sizeof(*slots));*count=n;return true;
}
static const FrontVisual *visual(int scene,int object){for(size_t i=0;i<sizeof(front_visuals)/sizeof(front_visuals[0]);i++)if(front_visuals[i].scene==scene&&front_visuals[i].object==object)return front_visuals+i;return NULL;}
static bool animate(WfFrontEnd *f,size_t slot,bool advance){
    const FrontVisual *v=visual(f->scene,f->entities[slot].object);if(!v||!v->bank)return true;
    WfGrassPart *p=f->parts+slot;p->animation.animation=f->entities[slot].animation;p->animation.playing=advance;p->image=wf_animation_step(v->bank,v->count,&p->animation);p->animation.playing=true;
    if(!wf_frontend_sprite(p->image))return false;
    f->entities[slot].frame=p->animation.frame;f->entities[slot].animation_finished=p->animation.finished;return true;
}
size_t wf_frontend_bytes(void){return FRONT_BYTES;}
const WfGrassSprite *wf_frontend_sprite(int image){for(size_t i=0;i<sizeof(front_sprites)/sizeof(front_sprites[0]);i++)if(front_sprites[i].id==image)return front_sprites+i;return NULL;}
size_t wf_frontend_backdrop_count(void){return sizeof(front_backdrops)/sizeof(front_backdrops[0]);}
const WfFrontBackdrop *wf_frontend_backdrop(size_t i){return i<wf_frontend_backdrop_count()?front_backdrops+i:NULL;}
static int unique(const WfVm *vm,int id){int slot=-1;for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive&&vm->entities[i].object==id){if(slot>=0)return -2;slot=(int)i;}return slot;}
bool wf_frontend_render_slot(const WfFrontEnd *f,size_t slot,int *image){
    if(!f||!f->loaded||f->vm.entities!=f->entities||f->vm.count>WF_VM_MAX_ENTITIES||slot>=f->vm.count||!image||!f->entities[slot].alive||!f->visible[slot])return false;
    const FrontVisual *v=visual(f->scene,f->entities[slot].object);
    if(v&&v->bank){*image=f->parts[slot].image;return wf_frontend_sprite(*image)!=NULL;}
    for(size_t i=0;i<sizeof(front_visuals)/sizeof(front_visuals[0]);i++)if(front_visuals[i].scene==f->scene&&front_visuals[i].object==f->entities[slot].object&&front_visuals[i].paragraph==f->entities[slot].paragraph){*image=front_visuals[i].image;return wf_frontend_sprite(*image)!=NULL;}
    return false;
}
bool wf_frontend_counter_glyphs(const WfFrontEnd *f,size_t slot,WfFrontGlyph *glyphs,size_t capacity,size_t *count){
    if(!f||!f->loaded||f->vm.entities!=f->entities||f->vm.count>WF_VM_MAX_ENTITIES||slot>=f->vm.count||!glyphs||!count||!f->entities[slot].alive||!f->visible[slot])return false;
    const FrontCounter *counter=NULL;for(size_t i=0;i<sizeof(front_counters)/sizeof(front_counters[0]);i++)if(front_counters[i].scene==f->scene&&front_counters[i].object==f->entities[slot].object)counter=front_counters+i;
    if(!counter)return false;
    const WfVmEntity *e=f->entities+slot;
    if(counter->display==4){
        if(!capacity||!counter->count||!isfinite(e->counter)||!e->counter_bounded||!isfinite(e->counter_min)||!isfinite(e->counter_max)||e->counter_min>e->counter_max||e->counter<e->counter_min||e->counter>e->counter_max||!isfinite(e->x)||!isfinite(e->y)||e->x < -100000||e->x>100000||e->y < -100000||e->y>100000)return false;
        double range=e->counter_max-e->counter_min,scaled=range<=0?0:(e->counter-e->counter_min)*(counter->count-1)/range;
        if(!isfinite(range)||!isfinite(scaled)||scaled<0||scaled>=counter->count)return false;
        const WfGrassSprite *s=wf_frontend_sprite(counter->images[(size_t)scaled]);if(!s)return false;
        glyphs[0]=(WfFrontGlyph){s->id,(int)e->x-s->hx,(int)e->y-s->hy};*count=1;return true;
    }
    if(counter->display!=1||counter->count!=11)return false;
    if(!isfinite(e->counter)||e->counter<INT32_MIN||e->counter>INT32_MAX||floor(e->counter)!=e->counter||!isfinite(e->x)||!isfinite(e->y)||e->x < -100000||e->x>100000||e->y < -100000||e->y>100000)return false;
    char text[16];int length=snprintf(text,sizeof(text),"%" PRId32,(int32_t)e->counter);if(length<1||length>11||(size_t)length>capacity)return false;
    WfFrontGlyph next[11];int right=(int)e->x;
    for(int i=length-1;i>=0;i--){int digit=text[i]=='-'?10:text[i]-'0';const WfGrassSprite *s=wf_frontend_sprite(counter->images[digit]);if(!s)return false;right-=s->w;next[length-i-1]=(WfFrontGlyph){s->id,right,(int)e->y-s->h};}
    memcpy(glyphs,next,(size_t)length*sizeof(*glyphs));*count=(size_t)length;return true;
}
bool wf_frontend_enter(WfFrontEnd *f,int handle,const WfSceneGlobals *globals,const WfInput *held,int music){
    int scene;if(!f||!held||held->direction>8||music<-1||!wf_scene_resolve_handle(handle,&scene)||!profile(scene))return false;
    WfFrontEnd *next=calloc(1,sizeof(*next));if(!next)return false;
    next->loaded=true;next->scene=scene;next->pending_frame_handle=next->pending_frame_index=-1;next->music_handle=music;next->music_command=-1;
    next->vm.entities=next->entities;next->vm.capacity=WF_VM_MAX_ENTITIES;next->vm.input=*held;next->previous_direction=held->direction;wf_input_clear_edges(&next->vm.input);
    for(size_t i=0;i<sizeof(front_entities)/sizeof(front_entities[0]);i++)if(front_entities[i].scene==scene){size_t slot=next->vm.count++;next->entities[slot]=front_entities[i].entity;next->visible[slot]=front_entities[i].visible;next->order[slot]=(int)slot;wf_animation_init(&next->parts[slot].animation);next->parts[slot].animation.direction=front_entities[i].direction;}
    memcpy(next->groups,profile(scene)->groups,sizeof(next->groups));
    bool ok=wf_scene_globals_restore(globals,&next->vm);
    for(size_t i=0;i<next->vm.count&&ok;i++){
        for(size_t j=0;j<sizeof(front_paths)/sizeof(front_paths[0]);j++){
            const FrontPath *p=front_paths+j;if(p->scene!=scene||p->object!=next->entities[i].object)continue;
            next->motion[i]=(WfMotion){.x=(int)next->entities[i].x,.y=(int)next->entities[i].y,.type=5,.moving=p->moving,.path_direction=1,.nodes=p->nodes,.node_count=p->count,.loop=p->loop,.reposition=p->reposition,.reverse=p->reverse};
            if(!wf_path_enter(next->motion+i,0))ok=false;
            next->parts[i].animation.direction=next->motion[i].direction;
        }
        if(ok)ok=animate(next,i,false);
    }
    if(ok){*f=*next;f->vm.entities=f->entities;}free(next);return ok;
}
static bool expression(const WfFrontEnd *f,const WfSceneGlobals *globals,const WfSaveStore *save,WfExpression expr,double *out){
    if(!expr.count||!expr.tokens)return false;
    double stack[WF_VM_MAX_STACK];size_t count=0;
    for(size_t i=0;i<expr.count;i++){
        WfExprToken t=expr.tokens[i];double value;
        if(t.op==WF_E_NUMBER)value=t.value;
        else if(t.op==WF_E_ALT){int slot=unique(&f->vm,t.object);if(slot<0||t.index<0||t.index>=32)return false;value=f->entities[slot].values[t.index];}
        else if(t.op==WF_E_COUNTER){int slot=unique(&f->vm,t.object);if(slot<0||!f->entities[slot].counter_bounded)return false;value=f->entities[slot].counter;}
        else if(t.op==FRONT_E_GLOBAL){if(t.index<0||t.index>=64)return false;value=globals->system[t.index];}
        else if(t.op==FRONT_E_INI)value=wf_save_get(save,&f->cursor);
        else{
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
static bool compare(double left,double right,int op,bool *pass){
    if(!isfinite(left)||!isfinite(right))return false;
    switch(op){case 0:*pass=left==right;break;case 1:*pass=left!=right;break;case 2:*pass=left<=right;break;case 3:*pass=left<right;break;case 4:*pass=left>=right;break;case 5:*pass=left>right;break;default:return false;}return true;
}
static bool condition(WfFrontEnd *f,const WfSceneGlobals *globals,const WfSaveStore *save,const FrontCondition *c,int id,bool *pass){
    double v;if(!expression(f,globals,save,c->expression,&v))return false;*pass=false;
    if(c->type==-1&&c->code==-1){*pass=true;return true;}
    if(c->type==-3&&c->code==-1){*pass=f->vm.time_ms==0;return true;}
    if(c->type==-1&&c->code==-7){*pass=true;return true;} /* edge after all filters */
    if(c->type==-2&&c->code==-2){*pass=f->music_handle!=v;return true;}
    if(c->type==-4&&c->code==-1){*pass=f->vm.time_ms>=v;return v>=0&&v<=UINT32_MAX&&floor(v)==v;}
    if(c->type==-4&&c->code==-4){*pass=f->vm.time_ms-f->every[id]>=v;return v>0&&v<=UINT32_MAX&&floor(v)==v&&f->every[id]<=f->vm.time_ms;}
    if(c->type==-4&&c->code==-3){if(v<0||v>UINT32_MAX||floor(v)!=v)return false;bool crossed=f->vm.time_ms>=(uint64_t)v;*pass=crossed&&!f->timer_seen[id];if(crossed)f->timer_seen[id]=true;return true;}
    if(c->type==-6&&c->code==-1){if(v<0||v>=256||floor(v)!=v)return false;*pass=(f->vm.pressed_keys[(int)v/32]&(UINT32_C(1)<<((int)v%32)))!=0;return true;}
    if(c->type==-1&&c->code==-8){if(c->index<0||c->index>=64)return false;return compare(globals->system[c->index],v,c->comparison,pass);}
    if(c->type==32&&c->code==-85){if(v<1||v>32||floor(v)!=v)return false;*pass=wf_input_pressed(&f->vm.input,1,(unsigned)v);return true;}
    if(c->type==32&&c->code==-98){if(v<0||v>8||floor(v)!=v)return false;*pass=f->vm.input.attached&&f->vm.input.direction==v;return true;}
    if(c->type==2&&c->code==-15){int slot=unique(&f->vm,c->object);if(slot==-2)return false;if(slot<0)return true;return compare(f->motion[slot].speed,v,c->comparison,pass);}
    int slot=unique(&f->vm,c->object);if(slot==-2)return false;if(slot<0)return true;
    if(c->type==2&&c->code==-21){*pass=f->motion[slot].type==5&&f->motion[slot].finished_pulse;return true;}
    if(c->type==2&&c->code==-27){if(c->index<0||c->index>=32)return false;return compare(f->entities[slot].values[c->index],v,c->comparison,pass);}
    if(c->type==7&&c->code==-81)return compare(f->entities[slot].counter,v,c->comparison,pass);
    return false;
}
static bool object_action(WfFrontEnd *f,const FrontAction *a,size_t slot,double v);
static bool front_order(const WfFrontEnd *f,int *out){int maximum=0;bool found=false;for(size_t i=0;i<f->vm.count;i++)if(f->entities[i].alive&&(!found||f->order[i]>maximum)){maximum=f->order[i];found=true;}if(maximum==INT_MAX)return false;*out=maximum+1;return true;}
static bool camera(WfFrontEnd *f,double x,double y){
    const FrontScene *p=profile(f->scene);int old_x,old_y;
    if(!p||!wf_frontend_camera(f,&old_x,&old_y)||!isfinite(x)||!isfinite(y)||x < -100000||x>100000||y < -100000||y>100000)return false;
    int left=(int)(x-160),top=(int)(y-100);left=left<0?0:left>p->width-320?p->width-320:left;top=top<0?0:top>p->height-200?p->height-200:top;
    for(size_t i=0;i<f->vm.count;i++)if(f->entities[i].alive){const FrontTemplate *d=definition(f->scene,f->entities[i].object);if(!d)return false;if(d->local){double nx=f->entities[i].x+left-old_x,ny=f->entities[i].y+top-old_y;if(!isfinite(nx)||!isfinite(ny)||nx < -100000||nx>100000||ny < -100000||ny>100000)return false;f->entities[i].x=nx;f->entities[i].y=ny;}}
    f->camera_x=left;f->camera_y=top;return true;
}
static bool action(WfFrontEnd *f,WfSceneGlobals *globals,WfSaveStore *save,const FrontAction *a){
    if(a->type==33){
        if(a->code==86)return wf_save_select(&f->cursor,a->string);
        if(a->code==80)return wf_save_group(&f->cursor,a->string);
        if(a->code==81)return wf_save_item(&f->cursor,a->string);
    }
    double v;if(!expression(f,globals,save,a->expression,&v))return false;
    if(a->type==33&&a->code==87){if(v<INT32_MIN||v>INT32_MAX||floor(v)!=v)return false;return wf_save_put(save,&f->cursor,a->string,(int32_t)v);}
    if(a->type==-6&&a->code==0)return true; /* Windows pointer has no 3DS counterpart */
    if(a->type==-1&&a->code==3){if(a->index<0||a->index>=64)return false;globals->system[a->index]=v;return true;}
    if(a->type==-1&&(a->code==6||a->code==7)){if(v<0||v>=WF_FRONT_GROUP_CAPACITY||floor(v)!=v)return false;f->groups[(int)v]=a->code==6;return true;}
    if(a->type==-2&&a->code==3){if(!wf_audio_command(&f->vm.audio,WF_AUDIO_STOP_MUSIC,0,0,0))return false;f->music_handle=-1;f->music_command=0;return true;}
    if(a->type==-2&&a->code==5){if(v<0||v>INT_MAX||floor(v)!=v||!wf_audio_command(&f->vm.audio,WF_AUDIO_MUSIC,(int)v,0,0))return false;f->music_handle=f->music_command=(int)v;return true;}
    if(a->type==-2&&a->code==0){if(v<0||v>INT_MAX||floor(v)!=v||f->vm.sample_count>=32||!wf_audio_command(&f->vm.audio,WF_AUDIO_SAMPLE,(int)v,(unsigned)a->index,1))return false;size_t n=f->vm.sample_count++;f->vm.samples[n]=(int)v;f->vm.sample_flags[n]=(unsigned)a->index;return true;}
    if(a->type==-3&&a->code==2){if(floor(v)!=v||v<0||v>INT_MAX||!wf_scene_resolve_handle((int)v,&f->pending_frame_index))return false;f->pending_frame_handle=(int)v;return true;}
    if(a->type==-3&&a->code==4){f->ended=true;return true;}
    if(a->type==-3&&a->code==7){double x=v,y=a->position_y;if(a->index!=65535){int parent=unique(&f->vm,a->index);if(parent<0)return false;x+=f->entities[parent].x;y+=f->entities[parent].y;}return camera(f,x,y);}
    if(a->type==-5&&a->code==0){
        const FrontTemplate *d=definition(f->scene,a->created);int order;
        if(!d||!d->creatable||f->vm.count>=f->vm.capacity||a->index!=65535||v < -100000||v>100000||a->position_y < -100000||a->position_y>100000||!front_order(f,&order))return false;
        size_t slot=f->vm.count++;f->entities[slot]=d->entity;f->entities[slot].x=v;f->entities[slot].y=a->position_y;f->visible[slot]=d->visible;f->order[slot]=order;wf_animation_init(&f->parts[slot].animation);f->parts[slot].animation.direction=d->direction;
        WfVm created={.entities=f->entities+slot,.count=1,.capacity=1};if(!wf_scene_globals_restore(globals,&created))return false;
        /* Strict generator currently admits only stationary ending creations. */
        f->motion[slot]=(WfMotion){0};return animate(f,slot,false);
    }
    if(f->scene==31){for(size_t i=0;i<f->vm.count;i++)if(f->entities[i].alive&&f->entities[i].object==a->object&&!object_action(f,a,i,v))return false;return true;}
    int slot=unique(&f->vm,a->object);if(slot==-2)return false;if(slot<0)return true;
    return object_action(f,a,(size_t)slot,v);
}
static bool object_action(WfFrontEnd *f,const FrontAction *a,size_t slot,double v){
    if((a->type==2||a->type==7||a->type==32)&&a->code==24){f->entities[slot].alive=false;return true;}
    if(a->type==2&&a->code==4){wf_motion_stop(f->motion+slot);return true;}
    if(a->type==2&&a->code==5){wf_motion_start(f->motion+slot);return true;}
    if((a->type==2||a->type==3||a->type==7)&&(a->code==26||a->code==27)){f->visible[slot]=a->code==27;return true;}
    if(a->type==2&&a->code==1){
        double x=v,y=a->position_y;if(a->index!=65535){int parent=unique(&f->vm,a->index);if(parent<0)return false;x+=f->entities[parent].x;y+=f->entities[parent].y;}
        if(!isfinite(x)||x < -100000||x>100000||y < -100000||y>100000)return false;
        f->entities[slot].x=x;f->entities[slot].y=y;return true;
    }
    if(a->type==3&&a->code==84){
        if(v<0||v>INT_MAX||floor(v)!=v)return false;
        for(size_t i=0;i<sizeof(front_visuals)/sizeof(front_visuals[0]);i++)if(front_visuals[i].scene==f->scene&&front_visuals[i].object==a->object&&front_visuals[i].paragraph==v){f->entities[slot].paragraph=(int)v;return true;}
        return false;
    }
    if(a->type==2&&a->code==17){
        if(v<0||v>INT_MAX||floor(v)!=v)return false;
        const FrontVisual *visuals=visual(f->scene,a->object);if(!visuals||!visuals->bank)return false;
        WfAnimationState probe=f->parts[slot].animation;probe.animation=(int)v;probe.playing=false;if(wf_animation_step(visuals->bank,visuals->count,&probe)<0)return false;
        if(f->entities[slot].animation!=probe.animation){f->entities[slot].animation=probe.animation;f->entities[slot].frame=0;f->entities[slot].animation_finished=false;WfAnimationState *state=&f->parts[slot].animation;state->frame=0;state->finished=false;state->key_animation=state->key_direction=-1;}
        return true;
    }
    if(a->type==2&&a->code==23){if(v<0||v>31||floor(v)!=v)return false;f->parts[slot].animation.direction=(int)v;return true;}
    if(a->type==2&&a->code==81)return front_order(f,f->order+slot);
    if(a->type==2&&(a->code==31||a->code==32||a->code==33)){if(a->index<0||a->index>=32)return false;double value=a->code==31?v:f->entities[slot].values[a->index]+(a->code==32?v:-v);if(!isfinite(value))return false;f->entities[slot].values[a->index]=value;return true;}
    if(a->type==7&&(a->code==80||a->code==81||a->code==82)){WfVmEntity *e=f->entities+slot;double value=a->code==80?v:e->counter+(a->code==81?v:-v);if(!isfinite(value)||!e->counter_bounded)return false;e->counter=fmin(e->counter_max,fmax(e->counter_min,value));return true;}
    return false;
}
static bool valid_save(const WfSaveStore *s){
    if(!s||s->count>s->capacity||s->capacity>64||(s->capacity&&!s->entries))return false;
    for(size_t i=0;i<s->count;i++){
        const WfSaveEntry *e=s->entries+i;if(!memchr(e->filename,0,64)||!memchr(e->group,0,64)||!memchr(e->item,0,64))return false;
        WfIniCursor c={0};if(!wf_save_select(&c,e->filename))return false;
        for(size_t j=0;j<i;j++)if(!strcmp(e->filename,s->entries[j].filename)&&!strcmp(e->group,s->entries[j].group)&&!strcmp(e->item,s->entries[j].item))return false;
    }
    return true;
}
typedef struct {WfFrontEnd front;WfSceneGlobals globals;WfSaveStore save;WfSaveEntry entries[64];} FrontTransaction;
static bool shape(const WfFrontEnd *f){
    const FrontScene *p=profile(f->scene);int x,y;if(!p||!wf_frontend_camera(f,&x,&y)||f->vm.count<p->initial)return false;
    size_t slot=0;
    for(size_t i=0;i<sizeof(front_entities)/sizeof(front_entities[0]);i++)if(front_entities[i].scene==f->scene){
        if(slot>=f->vm.count||f->entities[slot].object!=front_entities[i].entity.object)return false;
        slot++;
    }
    if(slot!=p->initial)return false;
    for(size_t i=0;i<f->vm.count;i++){
        const WfVmEntity *e=f->entities+i;const WfMotion *m=f->motion+i;const FrontTemplate *d=definition(f->scene,e->object);
        if(!d||(i>=p->initial&&!d->creatable))return false;
        if(!isfinite(e->x)||!isfinite(e->y)||e->x < -100000||e->x>100000||e->y < -100000||e->y>100000)return false;
        for(int j=0;j<32;j++)if(!isfinite(e->values[j]))return false;
        if(e->counter_bounded&&(!isfinite(e->counter)||!isfinite(e->counter_min)||!isfinite(e->counter_max)||e->counter_min>e->counter_max||e->counter<e->counter_min||e->counter>e->counter_max))return false;
        const FrontPath *path=NULL;for(size_t j=0;j<sizeof(front_paths)/sizeof(front_paths[0]);j++)if(front_paths[j].scene==f->scene&&front_paths[j].object==e->object)path=front_paths+j;
        if((path&&m->type!=5)||(!path&&m->type!=0))return false;
    }
    return true;
}
bool wf_frontend_step(WfFrontEnd *f,WfSceneGlobals *globals,const WfInput *input,WfSaveStore *checkpoint){
    if(!f||!f->loaded||!profile(f->scene)||f->vm.entities!=f->entities||f->vm.count>f->vm.capacity||f->vm.capacity>WF_VM_MAX_ENTITIES||f->vm.time_ms>UINT64_MAX-20||!input||input->direction>8||!valid_save(checkpoint)||!wf_scene_globals_valid(globals))return false;
    if(f->pending_frame_index>=0||f->ended)return true;
    if(!shape(f)||f->previous_direction>8)return false;
    FrontTransaction *t=calloc(1,sizeof(*t));if(!t)return false;t->front=*f;t->front.vm.entities=t->front.entities;t->globals=*globals;t->save=*checkpoint;t->save.entries=t->entries;
    if(checkpoint->count)memcpy(t->entries,checkpoint->entries,checkpoint->count*sizeof(*t->entries));
    WfFrontEnd *n=&t->front;n->vm.input=*input;n->vm.sample_count=0;n->vm.audio.count=0;n->music_command=-1;bool ok=true;
    /* Physical 3DS controls choose joystick in scene33. A carried keyboard
     * choice also needs confirm projection in between-stage scene2. */
    int location=unique(&n->vm,0);
    if((n->scene==29||n->scene==30||n->scene==2||n->scene==31)&&location>=0&&n->entities[location].values[1]==0){
        if(input->attached&&input->direction!=n->previous_direction){if(input->direction==2)n->vm.pressed_keys[38/32]|=UINT32_C(1)<<(38%32);if(input->direction==6)n->vm.pressed_keys[40/32]|=UINT32_C(1)<<(40%32);}
        if(n->scene==30&&input->attached&&input->direction!=n->previous_direction){if(input->direction==0)n->vm.pressed_keys[39/32]|=UINT32_C(1)<<(39%32);if(input->direction==4)n->vm.pressed_keys[37/32]|=UINT32_C(1)<<(37%32);}
        if(input->attached&&input->pressed)n->vm.pressed_keys[16/32]|=UINT32_C(1)<<(16%32);
    }
    n->previous_direction=input->direction;
    for(size_t i=0;i<sizeof(front_rules)/sizeof(front_rules[0])&&ok;i++){
        const FrontRule *r=front_rules+i;if(r->scene!=n->scene||(r->group>=0&&!n->groups[r->group]))continue;if(r->id<0||r->id>=WF_FRONT_RULE_CAPACITY){ok=false;break;}
        n->error_rule=r->id;bool pass=true,edge=false,every=false;
        for(size_t c=0;c<r->condition_count;c++){edge|=r->conditions[c].type==-1&&r->conditions[c].code==-7;every|=r->conditions[c].type==-4&&r->conditions[c].code==-4;}
        for(size_t c=0;c<r->condition_count;c++){bool filtered;if(!condition(n,&t->globals,&t->save,r->conditions+c,r->id,&filtered)){ok=false;break;}if(!filtered){pass=false;break;}}
        if(!ok)break;
        if(!pass){n->previous[r->id]=false;continue;}if(edge&&n->previous[r->id])continue;
        for(size_t a=0;a<r->action_count&&ok;a++)ok=action(n,&t->globals,&t->save,r->actions+a);
        if(ok){n->previous[r->id]=true;if(every)n->every[r->id]=n->vm.time_ms;}
    }
    for(size_t i=0;i<n->vm.count&&ok;i++)if(n->entities[i].alive){
        n->error_rule=-2;WfMotion *m=n->motion+i;
        if(m->type){
            const FrontPath *p=NULL;for(size_t j=0;j<sizeof(front_paths)/sizeof(front_paths[0]);j++)if(front_paths[j].scene==n->scene&&front_paths[j].object==n->entities[i].object)p=front_paths+j;
            if(!p||m->type!=5||m->nodes!=p->nodes||m->node_count!=p->count||m->loop!=p->loop||m->reposition!=p->reposition||m->reverse!=p->reverse||m->node<-2||(m->node>=0&&(size_t)m->node>=m->node_count)||(m->path_direction!=1&&!(p->reverse&&m->path_direction==-1))||m->direction<0||m->direction>31||m->max_speed<0||m->max_speed>10000||m->speed<0||m->speed>10000||!isfinite(m->remaining)||m->remaining<0||!isfinite(m->fraction_x)||!isfinite(m->fraction_y)||m->fraction_x<0||m->fraction_y<0||m->fraction_x>=1||m->fraction_y>=1||m->x < -100000||m->x>100000||m->y < -100000||m->y>100000){ok=false;break;}
            if(m->travel_x < -100000||m->travel_x>100000||m->travel_y < -100000||m->travel_y>100000||(m->node>=0&&m->remaining>p->nodes[m->node].length)){ok=false;break;}
            ok=wf_motion_tick(m);if(!ok)break;n->entities[i].x=m->x;n->entities[i].y=m->y;n->parts[i].animation.direction=m->direction;
        }
        ok=animate(n,i,true);
    }
    memcpy(n->vm.pressed_keys,f->vm.pressed_keys,sizeof(n->vm.pressed_keys));
    if(ok)ok=wf_scene_globals_capture(&t->globals,&n->vm);
    if(ok){n->vm.time_ms+=20;n->error_rule=0;*f=*n;f->vm.entities=f->entities;*globals=t->globals;
        if(t->save.count)memcpy(checkpoint->entries,t->entries,t->save.count*sizeof(*t->entries));
        checkpoint->count=t->save.count;checkpoint->dirty=t->save.dirty;
    }else f->error_rule=n->error_rule;
    free(t);return ok;
}
