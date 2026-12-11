#include "wf_player_death.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "player_death_data.h"
const WfPlayerDeathSprite *wf_player_death_sprite(int image){
    for(size_t i=0;i<sizeof(pd_sprites)/sizeof(pd_sprites[0]);i++)if(pd_sprites[i].sprite.id==image)return pd_sprites+i;
    return NULL;
}
size_t wf_player_death_bytes(void){return PD_BYTES;}
static bool valid(const WfVm *vm){return vm&&vm->entities&&vm->count<=vm->capacity&&vm->capacity<=WF_VM_MAX_ENTITIES&&vm->sample_count<=32;}
static int unique(const WfVm *vm,int oid){
    int found=-1;for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive&&vm->entities[i].object==oid){if(found>=0)return -1;found=(int)i;}return found;
}
static bool coordinates(double x,double y){return isfinite(x)&&isfinite(y)&&x>=INT_MIN+32768.0&&x<=INT_MAX-32768.0&&y>=INT_MIN+32768.0&&y<=INT_MAX-32768.0;}
bool wf_player_death_init(WfPlayerDeath *death,const WfVm *vm){
    if(!death||!valid(vm))return false;
    const int ids[]={7,12,80,82,115,117};
    for(size_t i=0;i<sizeof(ids)/sizeof(ids[0]);i++)if(unique(vm,ids[i])<0)return false;
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive&&(vm->entities[i].object==170||vm->entities[i].object==171||vm->entities[i].object==172||vm->entities[i].object==254))return false;
    *death=(WfPlayerDeath){.enabled=true,.pending_frame_handle=-1};return true;
}
bool wf_player_death_camera(WfPlayerDeath *death,int x,int y){
    if(!death||!coordinates(x,y))return false;
    death->camera_x=x;death->camera_y=y;return true;
}
static bool image(WfVmEntity *e,WfGrassPart *part){
    const WfPlayerDeathSprite *data=wf_player_death_sprite(part->image);if(!data)return false;
    const WfGrassSprite *s=&data->sprite;
    e->animation=part->animation.animation;e->frame=part->animation.frame;e->animation_finished=part->animation.finished;
    e->mask=(WfMask){0,0,s->w,s->h,pd_masks+s->mask_offset,(size_t)(s->w+7)/8};e->mask_offset_x=-s->hx;e->mask_offset_y=-s->hy;return true;
}
static int animate(int oid,WfAnimationState *state){
    switch(oid){
        case 170:return wf_animation_step(pd_bank_170,sizeof(pd_bank_170)/sizeof(pd_bank_170[0]),state);
        case 171:return wf_animation_step(pd_bank_171,sizeof(pd_bank_171)/sizeof(pd_bank_171[0]),state);
        case 172:return wf_animation_step(pd_bank_172,sizeof(pd_bank_172)/sizeof(pd_bank_172[0]),state);
        case 254:return wf_animation_step(pd_bank_254,sizeof(pd_bank_254)/sizeof(pd_bank_254[0]),state);
        default:return -1;
    }
}
static int spawn(WfVm *vm,WfPlayerDeath *death,int oid,double x,double y,int direction){
    if(!coordinates(x,y)||direction<0||direction>=32||death->serial==UINT64_MAX)return -1;
    size_t slot=vm->count;
    /* Only dead, owned 171 particles are reused. Extraction checks prove they
     * have no qualifiers or external event references/contact identities.
     * Never recycle loader slots, gold/revival objects or another adapter. */
    if(oid==171)for(size_t i=0;i<vm->count;i++)if(death->active[i]&&!vm->entities[i].alive&&vm->entities[i].object==171){slot=i;break;}
    if(slot==vm->count&&slot==vm->capacity)return -1;
    WfVmEntity e=oid==170?pd_template_170:oid==171?pd_template_171:oid==172?pd_template_172:pd_template_254;
    e.x=x;e.y=y;WfMotion motion={.x=(int)x,.y=(int)y,.direction=direction};
    if(oid==170){motion=pd_motion;motion.x=(int)x;motion.y=(int)y;if(!wf_path_enter(&motion,0))return -1;}
    if(oid==171){motion.type=4;motion.speed=motion.max_speed=6;motion.moving=motion.projectile=true;}
    WfGrassPart part={0};wf_animation_init(&part.animation);part.animation.animation=e.animation;part.animation.direction=direction;part.animation.playing=false;
    part.image=animate(oid,&part.animation);if(!image(&e,&part))return -1;
    part.animation.playing=true;vm->entities[slot]=e;
    death->active[slot]=death->visible[slot]=true;death->birth[slot]=++death->serial;
    death->motion[slot]=motion;death->parts[slot]=part;
    death->fraction_x[slot]=x-motion.x;death->fraction_y[slot]=y-motion.y;
    if(slot==vm->count)vm->count++;
    return (int)slot;
}
static bool due(WfVm *vm,WfPlayerDeath *death,int timer,uint64_t delay,bool *ready){
    if(vm->time_ms<death->timers[timer])return false;
    *ready=vm->time_ms-death->timers[timer]>=delay;return true;
}
static bool step(WfMovementGame *game,WfPlayerDeath *death){
    WfVm *vm=&game->vm;death->audio_count=0;game->error_rule=1188;
    if(!death->started){
        int life=unique(vm,12),potion=unique(vm,7),hero=unique(vm,80),mode=unique(vm,82);
        if(life<0||potion<0||hero<0||mode<0)return false;
        WfVmEntity *h=vm->entities+hero;
        if(!isfinite(vm->entities[life].counter)||!isfinite(vm->entities[potion].values[0])||!isfinite(h->values[1]))return false;
        if(vm->entities[life].counter==0&&vm->entities[potion].values[0]==0&&h->values[1]!=7){
            if(vm->sample_count==32||spawn(vm,death,170,h->x,h->y,8)<0)return false;
            for(size_t i=0;i<vm->count;i++)for(size_t j=0;j<sizeof(pd_destroy)/sizeof(pd_destroy[0]);j++)
                if(vm->entities[i].object==pd_destroy[j])vm->entities[i].alive=false;
            vm->entities[mode].values[0]=2;
            death->audio[death->audio_count++]=(WfDeathAudio){WF_PD_STOP_SAMPLES,0,0};
            death->audio[death->audio_count++]=(WfDeathAudio){WF_PD_PLAY_SAMPLE,17,1};
            death->audio[death->audio_count++]=(WfDeathAudio){WF_PD_STOP_MUSIC,0,0};
            vm->samples[vm->sample_count]=17;vm->sample_flags[vm->sample_count++]=1;
            h->alive=false;death->started=true;
        }
    }
    bool ready;game->error_rule=1189;
    if(!due(vm,death,0,200,&ready))return false;
    int ghost=unique(vm,170);
    if(ghost>=0&&!death->active[ghost])return false;
    if(ready&&ghost>=0){
        const WfVmEntity *e=vm->entities+ghost;const WfPlayerDeathSprite *s=wf_player_death_sprite(death->parts[ghost].image);
        if(!s)return false;
        death->random=death->random*UINT32_C(214013)+UINT32_C(2531011);
        int direction=(32*((death->random>>16)&32767))/32768;
        if(spawn(vm,death,171,e->x-s->sprite.hx+s->ax,e->y-s->sprite.hy+s->ay,direction)<0)return false;
        death->timers[0]=vm->time_ms; /* conditional Every: no ghost, no commit */
    }
    game->error_rule=1190;if(!due(vm,death,1,1000,&ready))return false;
    if(ready){
        for(size_t i=0;i<vm->count;i++)if(death->active[i]&&vm->entities[i].alive){
            WfVmEntity *e=vm->entities+i;if(!isfinite(e->values[0]))return false;
            if(e->object==170||e->object==171)e->values[0]-=1;
            else if(e->object==172)e->values[0]+=1;
            else if(e->object!=254)return false;
            if(!isfinite(e->values[0]))return false;
        }
        death->timers[1]=vm->time_ms; /* unconditional, no catch-up loop */
    }
    game->error_rule=1191;
    for(size_t i=0;i<vm->count;i++)if(death->active[i]&&vm->entities[i].alive&&vm->entities[i].object==171&&vm->entities[i].values[0]==-2)vm->entities[i].alive=false;
    for(int n=0;n<2;n++){
        game->error_rule=1192+n;if(!due(vm,death,2+n,n?50:20,&ready))return false;
        if(ready){if(ghost>=0)death->visible[ghost]=n==0;death->timers[2+n]=vm->time_ms;}
    }
    game->error_rule=1194;
    if(ghost>=0&&vm->entities[ghost].values[0]==-4){
        int upper=unique(vm,117),left=unique(vm,115);if(upper<0||left<0||death->audio_count==4||death->serial>UINT64_MAX-3)return false;
        /* These parents are scroll-independent in the inspected runtime and
         * move with the viewport. 172 follows the world; 254 stays screen-local. */
        int text=spawn(vm,death,172,death->camera_x+vm->entities[upper].x,death->camera_y+vm->entities[upper].y+107,0);
        if(text<0)return false;
        death->audio[death->audio_count++]=(WfDeathAudio){WF_PD_PLAY_MUSIC,0,0};
        if(spawn(vm,death,254,vm->entities[left].x,vm->entities[left].y,0)<0)return false;
        vm->entities[ghost].alive=false;death->game_over=true;
        death->birth[text]=++death->serial; /* original BringToFront after 254 */
    }
    game->error_rule=1648;
    for(size_t i=0;i<vm->count;i++)if(death->active[i]&&vm->entities[i].alive&&vm->entities[i].object==172&&vm->entities[i].values[0]==5)death->pending_frame_handle=28;
    return true;
}
static bool advance(WfMovementGame *game,WfPlayerDeath *death){
    WfVm *vm=&game->vm;game->error_rule=1189;
    for(size_t i=0;i<vm->count;i++)if(death->active[i]&&vm->entities[i].alive){
        WfVmEntity *e=vm->entities+i;WfMotion *m=death->motion+i;WfGrassPart *p=death->parts+i;
        int expected=e->object==170?5:e->object==171?4:0;
        if((e->object!=170&&e->object!=171&&e->object!=172&&e->object!=254)||e->qualifier_count||!coordinates(e->x,e->y)||m->type!=expected||
           m->speed<0||m->speed>100||m->max_speed<0||m->max_speed>100||m->direction<0||m->direction>=32||
           !isfinite(m->fraction_x)||!isfinite(m->fraction_y)||m->fraction_x<0||m->fraction_x>=1||m->fraction_y<0||m->fraction_y>=1||
           !isfinite(m->remaining)||m->remaining<0||m->remaining>32768||m->travel_x<-32768||m->travel_x>32768||m->travel_y<-32768||m->travel_y>32768||
           !isfinite(death->fraction_x[i])||!isfinite(death->fraction_y[i])||fabs(death->fraction_x[i])>=1||fabs(death->fraction_y[i])>=1||
           e->x!=m->x+death->fraction_x[i]||e->y!=m->y+death->fraction_y[i]||
           (expected==5&&(m->nodes!=pd_nodes||m->node_count!=1||(m->node!=0&&m->node!=-2)||m->path_direction!=1||m->loop||m->reverse||m->reposition))||
           (expected==4&&(!m->projectile||m->nodes||m->node_count))||!wf_motion_tick(m))return false;
        e->x=m->x+death->fraction_x[i];e->y=m->y+death->fraction_y[i];
        p->animation.direction=m->direction;p->image=animate(e->object,&p->animation);
        if(!image(e,p))return false;
    }
    return true;
}
static bool transaction(WfMovementGame *game,WfPlayerDeath *death,bool ticking){
    if(!game||!death||!death->enabled||!valid(&game->vm))return false;
    WfVm before=game->vm;WfPlayerDeath *next=malloc(sizeof(*next));WfVmEntity *entities=malloc(before.capacity*sizeof(*entities));
    if(!next||!entities){free(next);free(entities);return false;}
    *next=*death;memcpy(entities,before.entities,before.capacity*sizeof(*entities));int previous_error=game->error_rule;
    bool ok=ticking?advance(game,next):step(game,next);
    if(ok){*death=*next;game->error_rule=previous_error;}else{memcpy(before.entities,entities,before.capacity*sizeof(*entities));game->vm=before;}
    free(next);free(entities);return ok;
}
bool wf_player_death_step(WfMovementGame *game,WfPlayerDeath *death){return transaction(game,death,false);}
bool wf_player_death_advance(WfMovementGame *game,WfPlayerDeath *death){return transaction(game,death,true);}
