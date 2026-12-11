#include "wf_map.h"
#include "wf_continue_menu.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
typedef struct {int type,code,object,index,comparison;double value;} MapCondition;
typedef struct {int type,code,object,index;double value;int x,y,parent,target,flags,speed,direction;} MapAction;
typedef struct {int id,group;const MapCondition *conditions;size_t condition_count;const MapAction *actions;size_t action_count;} MapRule;
typedef struct {int object;const WfAnimation *bank;size_t count;bool local;unsigned char opacity;} MapMeta;
typedef struct {int object,paragraph,image;} MapText;
#include "map_data.h"
const WfMapSprite *wf_map_sprite(int image){for(size_t i=0;i<sizeof(map_sprites)/sizeof(map_sprites[0]);i++)if(map_sprites[i].sprite.id==image)return map_sprites+i;return NULL;}
size_t wf_map_bytes(void){return MAP_BYTES;}
static const MapMeta *meta(int id){for(size_t i=0;i<sizeof(map_meta)/sizeof(map_meta[0]);i++)if(map_meta[i].object==id)return map_meta+i;return NULL;}
static int unique(const WfMap *m,int id){int slot=-1;for(size_t i=0;i<m->vm.count;i++)if(m->entities[i].alive&&m->entities[i].object==id){if(slot>=0)return -2;slot=(int)i;}return slot;}
static bool coordinates(double x,double y){return isfinite(x)&&isfinite(y)&&x>=INT_MIN+32768.0&&x<=INT_MAX-32768.0&&y>=INT_MIN+32768.0&&y<=INT_MAX-32768.0;}
static bool image(WfMap *m,size_t slot,bool advance){
    WfVmEntity *e=m->entities+slot;const MapMeta *d=meta(e->object);if(!d)return true;
    WfGrassPart *p=m->parts+slot;bool playing=p->animation.playing;p->animation.playing=advance&&playing;
    p->image=wf_animation_step(d->bank,d->count,&p->animation);p->animation.playing=playing;
    const WfMapSprite *s=wf_map_sprite(p->image);if(!s)return false;
    e->animation=p->animation.animation;e->frame=p->animation.frame;e->animation_finished=p->animation.finished;
    e->mask=(WfMask){0,0,s->sprite.w,s->sprite.h,map_masks+s->sprite.mask_offset,(size_t)(s->sprite.w+7)/8};e->mask_offset_x=-s->sprite.hx;e->mask_offset_y=-s->sprite.hy;return true;
}
bool wf_map_enter(WfMap *m,int handle,const WfSceneGlobals *globals,const WfInput *held,int music){
    int index;if(!m||!held||held->direction>8||music<-1||!wf_scene_resolve_handle(handle,&index)||index!=3)return false;
    WfMap *next=calloc(1,sizeof(*next));if(!next)return false;
    next->loaded=true;next->pending_frame_handle=next->pending_frame_index=-1;next->music_handle=music;next->music_command=-1;next->camera_x=160;next->camera_y=100;
    next->vm.entities=next->entities;next->vm.count=sizeof(map_entities)/sizeof(map_entities[0]);next->vm.capacity=WF_VM_MAX_ENTITIES;next->vm.input=*held;wf_input_clear_edges(&next->vm.input);
    memcpy(next->entities,map_entities,sizeof(map_entities));memcpy(next->visible,map_visible,sizeof(map_visible));memcpy(next->groups,map_groups,sizeof(map_groups));
    bool ok=wf_scene_globals_restore(globals,&next->vm);
    int location=unique(next,0);
    if(location<0||!isfinite(next->entities[location].values[0])||next->entities[location].values[0]<1||next->entities[location].values[0]>12||next->entities[location].values[0]!=floor(next->entities[location].values[0]))ok=false;
    for(size_t i=0;i<next->vm.count&&ok;i++){wf_animation_init(&next->parts[i].animation);next->parts[i].animation.animation=next->entities[i].animation;ok=image(next,i,false);}
    if(ok){*m=*next;m->vm.entities=m->entities;}
    free(next);return ok;
}
static bool compare(double a,double b,int op,bool *pass){if(!isfinite(a)||!isfinite(b))return false;switch(op){case 0:*pass=a==b;break;case 1:*pass=a!=b;break;case 2:*pass=a<=b;break;case 3:*pass=a<b;break;case 4:*pass=a>=b;break;case 5:*pass=a>b;break;default:return false;}return true;}
static bool overlap(const WfMap *m,int a,int b,bool *pass){
    const WfVmEntity *first=m->entities+a,*second=m->entities+b;
    if(!coordinates(first->x,first->y)||!coordinates(second->x,second->y)||first->mask.width<=0||second->mask.width<=0)return false;
    WfMask x=first->mask,y=second->mask;x.x=(int)first->x+first->mask_offset_x;x.y=(int)first->y+first->mask_offset_y;y.x=(int)second->x+second->mask_offset_x;y.y=(int)second->y+second->mask_offset_y;
    *pass=wf_masks_overlap(&x,&y);return true;
}
static bool condition(WfMap *m,const MapCondition *c,int rule,bool *pass){
    *pass=false;int slot=unique(m,c->object);if(slot==-2)return false;
    if(c->type==-3&&c->code==-1){*pass=m->vm.time_ms==0;return true;}
    if(c->type==-1&&c->code==-1){*pass=true;return true;}
    if(c->type==-2&&c->code==-2){*pass=m->music_handle!=(int)c->value;return true;}
    if(c->type==-4){if(c->code==-1)*pass=m->vm.time_ms>=(uint64_t)c->value;else if(c->code==-4){if(m->vm.time_ms<m->every[rule])return false;*pass=m->vm.time_ms-m->every[rule]>=(uint64_t)c->value;}else return false;return true;}
    if(c->type==-6&&c->code==-1){*pass=(m->vm.pressed_keys[(int)c->value/32]&(UINT32_C(1)<<((int)c->value%32)))!=0;return true;}
    if(c->type==32&&c->code==-85){*pass=wf_input_pressed(&m->vm.input,1,(unsigned)c->value);return true;}
    if(c->type==2&&c->code==-32){int count=0;for(size_t i=0;i<m->vm.count;i++)if(m->entities[i].alive&&m->entities[i].object==c->object)count++;return compare(count,c->value,c->comparison,pass);}
    if(slot<0)return true;
    if(c->type==2&&c->code==-27){if(c->index<0||c->index>=32)return false;return compare(m->entities[slot].values[c->index],c->value,c->comparison,pass);}
    if(c->type==2&&c->code==-2){*pass=m->entities[slot].animation_finished&&m->entities[slot].animation==(int)c->value;return true;}
    if(c->type==2&&c->code==-14){int other=unique(m,(int)c->value);if(other==-2)return false;if(other<0)return true;return overlap(m,slot,other,pass);}
    return false;
}
static bool position(const WfMap *m,const MapAction *a,double *x,double *y){
    *x=a->x;*y=a->y;if(a->parent!=65535){int slot=unique(m,a->parent);if(slot<0)return false;*x+=m->entities[slot].x;*y+=m->entities[slot].y;}return coordinates(*x,*y);
}
static bool shoot(WfMap *m,int parent,const MapAction *a){
    if(m->vm.count==m->vm.capacity||a->target!=74||a->speed!=18)return false;
    const WfVmEntity *source=m->entities+parent;const WfMapSprite *s=wf_map_sprite(m->parts[parent].image);int target=unique(m,a->parent);
    if(!s||target<0)return false;
    double x=source->x-s->sprite.hx+s->ax,y=source->y-s->sprite.hy+s->ay;
    if(!coordinates(x,y)||!coordinates(m->entities[target].x,m->entities[target].y))return false;
    double angle=atan2(y-m->entities[target].y,m->entities[target].x-x);if(angle<0)angle+=6.2831853071795864769;
    int direction=(int)(angle*32/6.2831853071795864769)&31;size_t slot=m->vm.count++;
    m->entities[slot]=(WfVmEntity){.object=74,.alive=true,.x=x,.y=y};m->visible[slot]=true;m->projectile[slot]=true;
    wf_animation_init(&m->parts[slot].animation);m->parts[slot].animation.direction=direction;
    m->motion[slot]=(WfMotion){.x=(int)x,.y=(int)y,.type=4,.speed=18,.max_speed=18,.direction=direction,.moving=true,.projectile=true};
    return image(m,slot,false);
}
static bool action(WfMap *m,const MapAction *a){
    if(a->type==-1&&a->code==7){m->groups[(int)a->value]=false;return true;}
    if(a->type==-2&&a->code==5){if(!wf_audio_command(&m->vm.audio,WF_AUDIO_MUSIC,(int)a->value,0,0))return false;m->music_handle=m->music_command=(int)a->value;return true;}
    if(a->type==-3){
        if(a->code==2){if(!wf_scene_resolve_handle((int)a->value,&m->pending_frame_index))return false;m->pending_frame_handle=(int)a->value;return true;}
        if(a->code==4){m->ended=true;return true;}
        if(a->code==7){double x,y;if(!position(m,a,&x,&y))return false;m->camera_x=x;m->camera_y=y;return true;}
        return false;
    }
    int slot=unique(m,a->object);if(slot==-2)return false;if(slot<0)return true;WfVmEntity *e=m->entities+slot;
    if(a->code==24){e->alive=false;return true;}
    if(a->code==26||a->code==27){m->visible[slot]=a->code==27;return true;}
    if(a->code==1)return position(m,a,&e->x,&e->y);
    if(a->code==23){m->parts[slot].animation.direction=a->direction;return true;}
    if(a->code==30)return shoot(m,slot,a);
    if(a->code==84){e->paragraph=(int)a->value;return true;}
    if(a->code==31||a->code==32){if(a->index<0||a->index>=32)return false;double v=a->value+(a->code==32?e->values[a->index]:0);if(!isfinite(v))return false;e->values[a->index]=v;return true;}
    return false;
}
static bool step(WfMap *m,const WfInput *input){
    m->vm.input=*input;m->vm.audio.count=0;m->music_command=-1;memset(m->vm.pressed_keys,0,sizeof(m->vm.pressed_keys));
    if(input->pressed&15)m->vm.pressed_keys[0]|=UINT32_C(1)<<16;
    for(size_t n=0;n<sizeof(map_rules)/sizeof(map_rules[0]);n++){
        const MapRule *r=map_rules+n;m->error_rule=r->id;if(r->group>=0&&!m->groups[r->group])continue;
        bool pass=true,every=false;
        for(size_t i=0;i<r->condition_count;i++){bool filtered;if(!condition(m,r->conditions+i,r->id,&filtered))return false;if(!filtered){pass=false;break;}every|=r->conditions[i].type==-4&&r->conditions[i].code==-4;}
        if(!pass)continue;
        for(size_t i=0;i<r->action_count;i++)if(!action(m,r->actions+i))return false;
        if(every)m->every[r->id]=m->vm.time_ms;
    }
    for(size_t i=0;i<m->vm.count;i++)if(m->entities[i].alive){
        if(m->projectile[i]){m->error_rule=47;WfMotion *motion=m->motion+i;WfVmEntity *e=m->entities+i;
            if(motion->type!=4||motion->direction<0||motion->direction>=32||motion->speed!=18||motion->max_speed!=18||!motion->moving||!motion->projectile
                ||!coordinates(e->x,e->y)||motion->x!=e->x||motion->y!=e->y
                ||!isfinite(motion->fraction_x)||motion->fraction_x<0||motion->fraction_x>=1
                ||!isfinite(motion->fraction_y)||motion->fraction_y<0||motion->fraction_y>=1||!wf_motion_tick(motion))return false;
            e->x=motion->x;e->y=motion->y;}
        m->error_rule=42;if(!image(m,i,true))return false;
    }
    m->vm.time_ms+=20;m->error_rule=0;return true;
}
bool wf_map_step(WfMap *m,const WfInput *input){
    if(!m||!m->loaded||m->vm.entities!=m->entities||m->vm.count>m->vm.capacity||m->vm.capacity>WF_VM_MAX_ENTITIES||!input||input->direction>8||m->vm.time_ms>UINT64_MAX-20)return false;
    if(m->pending_frame_index>=0||m->ended)return true;
    WfMap *next=malloc(sizeof(*next));if(!next)return false;*next=*m;next->vm.entities=next->entities;bool ok=step(next,input);
    if(ok){*m=*next;m->vm.entities=m->entities;}else m->error_rule=next->error_rule;
    free(next);return ok;
}
bool wf_map_camera(const WfMap *m,int *x,int *y){
    if(!m||!m->loaded||!x||!y||!coordinates(m->camera_x,m->camera_y))return false;
    double left=m->camera_x-160,top=m->camera_y-100;*x=(int)fmax(0,fmin(320,left));*y=(int)fmax(0,fmin(200,top));return true;
}
bool wf_map_render_slot(const WfMap *m,size_t slot,int *out,bool *local,unsigned char *opacity){
    if(!m||!m->loaded||m->vm.entities!=m->entities||m->vm.count>WF_VM_MAX_ENTITIES||slot>=m->vm.count||!out||!local||!opacity||!m->entities[slot].alive||!m->visible[slot])return false;
    const WfVmEntity *e=m->entities+slot;const MapMeta *d=meta(e->object);
    if(d){*out=m->parts[slot].image;*local=d->local;*opacity=d->opacity;return wf_map_sprite(*out)!=NULL;}
    for(size_t i=0;i<sizeof(map_text)/sizeof(map_text[0]);i++)if(map_text[i].object==e->object&&map_text[i].paragraph==e->paragraph){*out=map_text[i].image;*local=true;*opacity=255;return true;}
    return false;
}
