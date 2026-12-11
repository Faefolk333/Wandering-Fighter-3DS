#include "wf_gold.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "gold_data.h"
#include "gold_rules.h"
const WfGrassSprite *wf_gold_sprite(int image){
    for(size_t i=0;i<sizeof(gold_sprites)/sizeof(gold_sprites[0]);i++)if(gold_sprites[i].id==image)return gold_sprites+i;
    return NULL;
}
size_t wf_gold_bytes(void){return GOLD_BYTES;}
int wf_gold_symbol(void){return GOLD_SYMBOL_IMAGE;}
bool wf_gold_layout(double value,int x,int y,WfGoldGlyph *glyphs,size_t capacity,size_t *count){
    if(!glyphs||!count||!isfinite(value)||value<0||value>9999||value!=floor(value))return false;
    WfGoldGlyph next[4];size_t used=0;unsigned number=(unsigned)value;int64_t right=x;
    do{
        const WfGrassSprite *s=wf_gold_sprite(gold_digits[number%10]);
        if(!s||used==4||used==capacity)return false;
        right-=s->w;int64_t top=(int64_t)y-s->h;
        if(right<INT_MIN||right>INT_MAX||top<INT_MIN||top>INT_MAX)return false;
        next[used++]=(WfGoldGlyph){s->id,(int)right,(int)top};number/=10;
    }while(number);
    memcpy(glyphs,next,used*sizeof(*glyphs));*count=used;return true;
}
static int unique(const WfVm *vm,int object){
    int result=-1;
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive&&vm->entities[i].object==object){if(result!=-1)return -1;result=(int)i;}
    return result;
}
static bool world_mask(const WfVmEntity *e,WfMask *shape){
    if(!isfinite(e->x)||!isfinite(e->y)||e->x<INT_MIN||e->x>INT_MAX||e->y<INT_MIN||e->y>INT_MAX)return false;
    int64_t x=(int)e->x+(int64_t)e->mask_offset_x,y=(int)e->y+(int64_t)e->mask_offset_y;
    if(x<INT_MIN||x>INT_MAX||y<INT_MIN||y>INT_MAX)return false;
    *shape=e->mask;shape->x=(int)x;shape->y=(int)y;return true;
}
static bool collector(WfVm *vm){
    int hero=unique(vm,80),helper=unique(vm,134);
    if(hero<0||helper<0)return false;
    double state=vm->entities[hero].values[1];
    if(!isfinite(state))return false;
    int animation=state==4||state==6?13:12;
    const WfGrassSprite *s=wf_gold_sprite(animation==13?GOLD_COLLECTOR_13:GOLD_COLLECTOR_12);
    if(!s)return false;
    WfVmEntity *e=vm->entities+helper;
    e->animation=animation;e->frame=0;e->animation_finished=false;
    e->mask=(WfMask){0,0,s->w,s->h,gold_masks+s->mask_offset,(size_t)(s->w+7)/8};
    e->mask_offset_x=-s->hx;e->mask_offset_y=-s->hy;return true;
}
bool wf_gold_init(WfGold *gold,WfVm *vm){
    if(!gold||!vm||!vm->entities||vm->count>WF_VM_MAX_ENTITIES||unique(vm,6)<0||unique(vm,77)<0||unique(vm,82)<0)return false;
    if(!collector(vm))return false;
    *gold=(WfGold){.enabled=true};return true;
}
bool wf_gold_window(WfGold *gold,int x,int y,int width,int height){
    if(!gold||width<=0||height<=0||(int64_t)x+width>INT_MAX||(int64_t)y+height>INT_MAX)return false;
    gold->window_enabled=true;gold->window_x=x;gold->window_y=y;
    gold->window_width=width;gold->window_height=height;return true;
}
bool wf_gold_playfield(WfGold *gold,int width,int height){
    if(!gold||width<=0||height<=0)return false;
    gold->playfield_enabled=true;gold->playfield_width=width;gold->playfield_height=height;return true;
}
static bool projectile_bounds(WfGold *gold,WfVmEntity *e,size_t slot){
    if(!gold->playfield_enabled||e->object!=130)return true;
    if(gold->playfield_width<=0||gold->playfield_height<=0||e->mask.width<=0||e->mask.height<=0)return false;
    WfMask shape;if(!world_mask(e,&shape))return false;
    int64_t left=shape.x,top=shape.y,right=left+shape.width,bottom=top+shape.height;
    uint64_t bit=UINT64_C(1)<<slot;
    bool outside=left>gold->playfield_width||top>gold->playfield_height||right<0||bottom<0;
    if(outside&&(gold->projectile_entered&bit))e->alive=false;
    else if(left>=0&&top>=0&&right<=gold->playfield_width&&bottom<=gold->playfield_height)gold->projectile_entered|=bit;
    /* Inspected instance.pyx: outsideKill, XBORDER=480/YBORDER=300,
     * extended by the current object's dimensions. Only checked object 130. */
    if(left<-480-(int64_t)shape.width||top<-300-(int64_t)shape.height||
       right>(int64_t)gold->playfield_width+480+shape.width||bottom>(int64_t)gold->playfield_height+300+shape.height)e->alive=false;
    return true;
}
static bool counter_mask(WfVmEntity *e){
    if(!isfinite(e->x)||!isfinite(e->y)||e->x<INT_MIN||e->x>INT_MAX||e->y<INT_MIN||e->y>INT_MAX)return false;
    WfGoldGlyph glyphs[4];size_t count;
    if(!wf_gold_layout(e->counter,(int)e->x,(int)e->y,glyphs,4,&count))return false;
    int width=0,height=0;
    for(size_t i=0;i<count;i++){
        const WfGrassSprite *s=wf_gold_sprite(glyphs[i].image);width+=s->w;if(height<s->h)height=s->h;
    }
    if(width>64||height>64)return false;
    e->mask=(WfMask){0,0,width,height,gold_counter_box,8};e->mask_offset_x=-width;e->mask_offset_y=-height;
    return true;
}
static bool pickup(WfVm *vm,WfGold *gold,size_t target){
    WfVmEntity *coin=vm->entities+target;
    if(!isfinite(coin->values[1]))return false;
    if(coin->values[1]==0)return true; /* original comparison is != 0 */
    int torso=unique(vm,77),money=unique(vm,6);
    if(torso<0||money<0||vm->capacity-vm->count<2||vm->sample_count>=32)return false;
    double amount=coin->values[25];WfVmEntity *wallet=vm->entities+money;
    if(!isfinite(amount)||amount!=floor(amount)||!isfinite(wallet->counter))return false;
    amount=fmax(0,fmin(9999,amount));double total=wallet->counter+amount;
    if(!isfinite(total))return false;
    if(wallet->counter_bounded){
        if(!isfinite(wallet->counter_min)||!isfinite(wallet->counter_max)||wallet->counter_min>wallet->counter_max)return false;
        total=fmax(wallet->counter_min,fmin(wallet->counter_max,total));
    }
    WfVmEntity entities[2]={gold_template_127,gold_template_128};
    WfMotion motions[2]={gold_motion_127,gold_motion_128};
    const WfVmEntity *body=vm->entities+torso;
    for(int i=0;i<2;i++){
        entities[i].x=body->x+(i?10:0);entities[i].y=body->y-24;
        if(!isfinite(entities[i].x)||!isfinite(entities[i].y)||entities[i].x<INT_MIN+32768.0||entities[i].x>INT_MAX-32768.0||entities[i].y<INT_MIN+32768.0||entities[i].y>INT_MAX-32768.0)return false;
        motions[i].x=(int)entities[i].x;motions[i].y=(int)entities[i].y;
        if(!wf_path_enter(motions+i,0))return false;
    }
    entities[0].counter=amount;if(!counter_mask(entities))return false;
    WfAnimationState symbol;wf_animation_init(&symbol);symbol.playing=false;
    if(wf_animation_step(gold_bank_128,1,&symbol)<0)return false;
    symbol.playing=true;
    for(int i=0;i<2;i++){
        size_t slot=vm->count+i;vm->entities[slot]=entities[i];gold->active[slot]=true;gold->motion[slot]=motions[i];
        gold->fraction_x[slot]=entities[i].x-motions[i].x;gold->fraction_y[slot]=entities[i].y-motions[i].y;
        if(i)gold->animations[slot]=symbol;
    }
    vm->count+=2;wallet->counter=total;coin->alive=false;
    vm->samples[vm->sample_count]=4;vm->sample_flags[vm->sample_count++]=1;
    return true;
}
static bool lifetime(WfVm *vm,WfGold *gold,int mode){
    const uint64_t delays[]={300,30,50};
    for(int phase=0;phase<3;phase++){
        gold->error_rule=991+phase;uint64_t *timer=gold->timers+2+phase;
        if(vm->time_ms<*timer)return false;
        if(vm->time_ms-*timer<delays[phase]||(phase==0&&vm->entities[mode].values[0]!=1))continue;
        bool used=false;
        for(size_t i=0;i<vm->count;i++){
            WfVmEntity *e=vm->entities+i;
            if(!e->alive||e->object!=129)continue;
            if(!isfinite(e->values[1])||!isfinite(e->values[4]))return false;
            if(phase==0){if(e->values[1]!=3)continue;e->values[4]+=1;}
            else{
                if(e->values[4]<=9)continue;
                if(phase==1)gold->hidden&=~(UINT64_C(1)<<i);
                else gold->hidden|=UINT64_C(1)<<i;
            }
            used=true;
        }
        if(used)*timer=vm->time_ms;
    }
    gold->error_rule=994;
    for(size_t i=0;i<vm->count;i++){
        WfVmEntity *e=vm->entities+i;
        if(!e->alive||e->object!=129)continue;
        if(!isfinite(e->values[4]))return false;
        if(e->values[4]>12)e->alive=false;
    }
    return true;
}
static bool reward_window(WfVm *vm,WfGold *gold){
    if(!gold->window_enabled)return true;
    gold->error_rule=1207;
    if(gold->window_width<=0||gold->window_height<=0)return false;
    int64_t right=(int64_t)gold->window_x+gold->window_width,bottom=(int64_t)gold->window_y+gold->window_height;
    if(right>INT_MAX||bottom>INT_MAX)return false;
    for(size_t i=0;i<vm->count;i++){
        WfVmEntity *e=vm->entities+i;WfMask shape;
        if(!e->alive||e->object!=127)continue;
        if(!counter_mask(e)||!world_mask(e,&shape))return false;
        if(shape.x<=gold->window_x||shape.y<=gold->window_y||
           (int64_t)shape.x+shape.width>=right||(int64_t)shape.y+shape.height>=bottom)e->alive=false;
    }
    return true;
}
static bool reward_contacts(WfVm *vm,WfGold *gold){
    WfMask shapes[WF_VM_MAX_ENTITIES]={0};uint64_t first=0,second=0;
    gold->error_rule=1095;
    for(size_t i=0;i<vm->count;i++){
        WfVmEntity *e=vm->entities+i;if(!e->alive||(e->object!=127&&e->object!=130))continue;
        if(e->object==127&&!counter_mask(e))return false;
        if(!world_mask(e,shapes+i))return false;
        if(e->object==130)first|=UINT64_C(1)<<i;else second|=UINT64_C(1)<<i;
    }
    size_t capacity=vm->count*vm->count,count=0;WfContactState next;
    WfContactPair *pairs=malloc((capacity?capacity:1)*sizeof(*pairs));if(!pairs)return false;
    bool ok=wf_contacts_prepare(shapes,vm->count,first,second,&gold->rewards,&next,pairs,capacity,&count);
    if(ok)for(size_t i=0;i<count;i++){
        WfVmEntity *shot=vm->entities+pairs[i].first,*counter=vm->entities+pairs[i].second;
        if(!shot->alive||!counter->alive)continue;
        counter->alive=false;shot->values[0]=4;
    }
    if(ok)gold->rewards=next;
    free(pairs);return ok;
}
static bool reward_expire(WfVm *vm,WfGold *gold){
    gold->error_rule=1097;size_t selected[WF_VM_MAX_ENTITIES],count=0;
    for(size_t i=0;i<vm->count;i++){
        const WfVmEntity *e=vm->entities+i;if(!e->alive||e->object!=128)continue;
        if(!isfinite(e->values[0]))return false;
        if(e->values[0]==4)selected[count++]=i;
    }
    if(count>vm->capacity-vm->count)return false;
    for(size_t i=0;i<count;i++){
        const WfVmEntity *e=vm->entities+selected[i];
        if(!isfinite(e->x)||!isfinite(e->y)||e->x<INT_MIN+32768.0||e->x>INT_MAX-32768.0||e->y<INT_MIN+32768.0||e->y>INT_MAX-32768.0)return false;
    }
    WfAnimationState animation;wf_animation_init(&animation);animation.direction=16;animation.playing=false;
    if(wf_animation_step(gold_bank_130,1,&animation)<0)return false;
    animation.playing=true;
    for(size_t i=0;i<count;i++){
        WfVmEntity *parent=vm->entities+selected[i];parent->alive=false;
        size_t slot=vm->count++;WfVmEntity *e=vm->entities+slot;
        *e=gold_template_130;e->x=parent->x;e->y=parent->y; /* checked action point == hotspot */
        gold->active[slot]=true;gold->hidden|=UINT64_C(1)<<slot;
        gold->projectile_entered&=~(UINT64_C(1)<<slot);
        gold->motion[slot]=gold_motion_130;gold->motion[slot].x=(int)e->x;gold->motion[slot].y=(int)e->y;
        gold->fraction_x[slot]=e->x-(int)e->x;gold->fraction_y[slot]=e->y-(int)e->y;
        gold->animations[slot]=animation;
    }
    return true;
}
static bool reward_timer(WfVm *vm,WfGold *gold){
    gold->error_rule=1099;if(vm->time_ms<gold->timers[5])return false;
    if(vm->time_ms-gold->timers[5]<300)return true;
    for(size_t i=0;i<vm->count;i++){
        WfVmEntity *e=vm->entities+i;if(!e->alive||e->object!=128)continue;
        if(!isfinite(e->values[0]))return false;
        e->values[0]+=1;
    }
    /* 1099 has only Every, no object-existence condition: its clock commits
     * even when no live symbols receive the action. */
    gold->timers[5]=vm->time_ms;
    return true;
}
static bool step(WfVm *vm,WfGold *gold){
    if(!collector(vm)){gold->error_rule=51;return false;}
    int mode=unique(vm,82);
    if(mode<0)return false;
    for(int gate=0;gate<2;gate++){
        gold->error_rule=982+gate;
        if(vm->time_ms<gold->timers[gate])return false;
        if(vm->time_ms-gold->timers[gate]<70||vm->entities[mode].values[0]!=1)continue;
        bool used=false;
        for(size_t i=0;i<vm->count;i++){
            WfVmEntity *e=vm->entities+i;
            if(!e->alive||e->object!=129||e->values[1]!=gate)continue;
            if(!isfinite(e->values[2]))return false;
            e->values[2]+=1;used=true;
        }
        if(used)gold->timers[gate]=vm->time_ms;
    }
    for(size_t i=0;i<sizeof(original_rules)/sizeof(original_rules[0]);i++){
        if(original_rules[i].original_index==995&&!lifetime(vm,gold,mode))return false;
        gold->error_rule=original_rules[i].original_index;
        if(wf_rule_execute(vm,original_rules+i)<0)return false;
    }
    gold->error_rule=999;
    if(!wf_gold_solid_step(vm,gold))return false;
    gold->error_rule=1093;
    if(!isfinite(vm->entities[mode].values[0]))return false;
    if(vm->entities[mode].values[0]>1)for(size_t i=0;i<vm->count;i++)
        if(vm->entities[i].object==127||vm->entities[i].object==128)vm->entities[i].alive=false;
    WfMask shapes[WF_VM_MAX_ENTITIES]={0};uint64_t first=0,second=0;
    gold->error_rule=1094;
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive&&(vm->entities[i].object==134||vm->entities[i].object==129)){
        if(!world_mask(vm->entities+i,shapes+i))return false;
        if(vm->entities[i].object==134)first|=UINT64_C(1)<<i;else second|=UINT64_C(1)<<i;
    }
    WfContactPair pairs[WF_VM_MAX_ENTITIES];size_t count;WfContactState next;
    if(!wf_contacts_prepare(shapes,vm->count,first,second,&gold->contacts,&next,pairs,WF_VM_MAX_ENTITIES,&count))return false;
    for(size_t i=0;i<count;i++)if(!pickup(vm,gold,pairs[i].second))return false;
    gold->contacts=next;
    if(!reward_contacts(vm,gold)||!reward_expire(vm,gold))return false;
    gold->error_rule=1098;
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive&&vm->entities[i].object==129){
        gold->random=gold->random*UINT32_C(214013)+UINT32_C(2531011);
        vm->entities[i].values[25]=1+(5*((gold->random>>16)&32767))/32768;
    }
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive&&vm->entities[i].object==130)gold->hidden|=UINT64_C(1)<<i;
    if(!reward_timer(vm,gold))return false;
    if(!reward_window(vm,gold))return false;
    gold->error_rule=0;return true;
}
bool wf_gold_step(WfVm *vm,WfGold *gold){
    if(!vm||!gold||!gold->enabled||!vm->entities||vm->count>vm->capacity||vm->capacity>WF_VM_MAX_ENTITIES)return false;
    WfVm before=*vm;WfGold *saved=malloc(sizeof(*saved));
    WfVmEntity *entities=malloc((vm->capacity?vm->capacity:1)*sizeof(*entities));
    if(!saved||!entities){free(saved);free(entities);return false;}
    *saved=*gold;memcpy(entities,vm->entities,vm->capacity*sizeof(*entities));
    bool ok=step(vm,gold);
    if(!ok){int error=gold->error_rule;*gold=*saved;gold->error_rule=error;memcpy(before.entities,entities,before.capacity*sizeof(*entities));*vm=before;}
    free(saved);free(entities);return ok;
}
bool wf_gold_advance(WfVm *vm,WfGold *gold){
    if(!vm||!gold||!vm->entities||vm->count>vm->capacity||vm->capacity>WF_VM_MAX_ENTITIES)return false;
    WfGold *next=malloc(sizeof(*next));WfVmEntity *entities=malloc((vm->count?vm->count:1)*sizeof(*entities));
    if(!next||!entities){free(next);free(entities);return false;}
    *next=*gold;memcpy(entities,vm->entities,vm->count*sizeof(*entities));bool ok=true;
    for(size_t i=0;i<vm->count;i++)if(next->active[i]&&entities[i].alive){
        WfMotion *m=next->motion+i;WfVmEntity *e=entities+i;
        const WfPathNode *expected=e->object==127?&gold_node_127:e->object==128?&gold_node_128:NULL;
        bool projectile=e->object==130;
        if((!expected&&!projectile)||
           (!projectile&&(m->nodes!=expected||m->node_count!=1||m->type!=5||m->node!=0||m->speed!=5||m->max_speed!=5||m->direction!=8||!m->loop||m->projectile))||
           (projectile&&(m->type!=4||!m->projectile||m->nodes||m->node_count||m->speed!=100||m->max_speed!=100||m->direction!=16||m->loop||m->travel_x||m->travel_y))||m->path_direction!=1||
           !isfinite(m->remaining)||m->remaining<0||m->remaining>66||
           !isfinite(m->fraction_x)||m->fraction_x<0||m->fraction_x>=1||!isfinite(m->fraction_y)||m->fraction_y<0||m->fraction_y>=1||
           !m->moving||m->reverse||m->reposition||
           m->travel_x!=0||m->travel_y>0||m->travel_y<-66||
           m->x<INT_MIN+32768||m->x>INT_MAX-32768||m->y<INT_MIN+32768||m->y>INT_MAX-32768||
           !isfinite(next->fraction_x[i])||fabs(next->fraction_x[i])>=1||!isfinite(next->fraction_y[i])||fabs(next->fraction_y[i])>=1||
           e->x!=m->x+next->fraction_x[i]||e->y!=m->y+next->fraction_y[i]||
           !isfinite(e->x)||!isfinite(e->y)||e->x<INT_MIN+32768.0||e->x>INT_MAX-32768.0||e->y<INT_MIN+32768.0||e->y>INT_MAX-32768.0||
           !wf_motion_tick(m)){ok=false;break;}
        e->x=m->x+next->fraction_x[i];e->y=m->y+next->fraction_y[i];
        if(projectile){
            if(!projectile_bounds(next,e,i)){ok=false;break;}
            if(!e->alive)continue;
        }
        if(e->object==127&&!counter_mask(e)){ok=false;break;}
        if(e->object==128||e->object==130){
            const WfAnimation *bank=e->object==128?gold_bank_128:gold_bank_130;
            next->animations[i].direction=m->direction;
            int image=wf_animation_step(bank,1,next->animations+i);const WfGrassSprite *s=wf_gold_sprite(image);
            if(!s){ok=false;break;}
            e->animation=next->animations[i].animation;e->frame=next->animations[i].frame;e->animation_finished=next->animations[i].finished;
            e->mask=(WfMask){0,0,s->w,s->h,gold_masks+s->mask_offset,(size_t)(s->w+7)/8};e->mask_offset_x=-s->hx;e->mask_offset_y=-s->hy;
        }
    }
    if(ok){*gold=*next;memcpy(vm->entities,entities,vm->count*sizeof(*entities));}
    free(next);free(entities);return ok;
}
