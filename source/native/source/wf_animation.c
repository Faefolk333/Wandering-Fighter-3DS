#include "wf_animation.h"
#include <limits.h>
static const int aliases[16][3]={{3,1,2},{2,0,-1},{1,0,-1},{0,1,2},{0,-1,-1},{0,1,2},{0,1,2},{1,2,0},{0,1,2},{1,2,0},{0,1,2},{0,1,2},{-1,-1,-1},{-1,-1,-1},{-1,-1,-1},{-1,-1,-1}};
void wf_animation_init(WfAnimationState *s){
    if(!s)return;
    *s=(WfAnimationState){.last_exact_direction=-1,.key_animation=-1,.key_direction=-1,.playing=true};
}
static const WfAnimation *find(const WfAnimation *b,size_t n,int id){
    for(size_t i=0;i<n;i++)if(b[i].id==id){
        for(size_t j=0;j<b[i].count;j++)if(b[i].directions[j].count)return b+i;
    }
    return NULL;
}
int wf_animation_step(const WfAnimation *b,size_t n,WfAnimationState *s){
    if(!b||!n||!s)return -1;
    for(size_t i=0;i<n;i++)if(b[i].id<0||(!b[i].directions&&b[i].count))return -1;
    int maximum=-1,minimum=INT_MAX;
    for(size_t i=0;i<n;i++){
        if(b[i].id>maximum)maximum=b[i].id;
        /* Availability is a property of this immutable bank entry; do not
         * rescan the entire bank by ID for each entry on every sprite update. */
        for(size_t j=0;j<b[i].count;j++)if(b[i].directions[j].count){if(b[i].id<minimum)minimum=b[i].id;break;}
    }
    if(minimum==INT_MAX)return -1;
    WfAnimationState next=*s;
    int requested=next.animation>maximum?maximum:next.animation;
    const WfAnimation *a=find(b,n,requested);
    if(!a){
        if(requested<0)requested=0;
        if(requested<16&&aliases[requested][0]>=0)a=find(b,n,aliases[requested][0]);
        if(!a)a=find(b,n,minimum);
    }
    const WfAnimationDirection *d=NULL;
    int direction=next.direction&31;
    int step=next.last_exact_direction!=-1&&((direction-next.last_exact_direction)&31)<=15?-1:1;
    /* Chowdren's generated dirs[32] already contains the UNIQUE nearest
     * available direction. Its runtime history-based search is only for an
     * equidistant NULL entry. Searching raw sparse directions by history for
     * every missing direction can select the opposite-facing sprite. */
    int nearest=33;bool preferred=false;
    for(size_t i=0;i<a->count;i++){
        const WfAnimationDirection *candidate=a->directions+i;
        if(!candidate->count||candidate->direction<0||candidate->direction>=32)continue;
        int delta=(candidate->direction-direction)&31,distance=delta<=16?delta:32-delta;
        bool side=step>0?delta<=16:delta>=16||delta==0;
        if(distance<nearest||(distance==nearest&&side&&!preferred)){d=candidate;nearest=distance;preferred=side;}
    }
    if(!d||!d->images||d->count>INT_MAX||d->speed<0||d->speed>10000||d->repeat<0||d->repeat_frame<0||(size_t)d->repeat_frame>=d->count||next.frame<0||next.clock<0||next.clock>INT_MAX-d->speed)return -1;
    next.animation=a->id;
    if(d->direction==direction)next.last_exact_direction=direction;
    if(next.key_animation!=a->id||next.key_direction!=d->direction){
        next.key_animation=a->id;next.key_direction=d->direction;
        next.loops=d->repeat?d->repeat:-1;
        if((size_t)next.frame>=d->count)next.frame=0;
    }
    if((size_t)next.frame>=d->count)return -1;
    if(next.playing&&next.loops!=0){
        next.clock+=d->speed;
        while(next.clock>100){
            next.clock-=100;next.frame++;
            if((size_t)next.frame<d->count)continue;
            if(next.loops>0)next.loops--;
            if(next.loops==0){next.frame=(int)d->count-1;next.finished=true;break;}
            next.frame=d->repeat_frame;
        }
    }
    *s=next;return d->images[next.frame];
}
