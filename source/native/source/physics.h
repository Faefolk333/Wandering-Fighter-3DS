#ifndef WF_PHYSICS_H
#define WF_PHYSICS_H
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct { float x,y,vy; int facing; bool grounded; } Player;
#ifdef WF_HOST_TEST
static const uint8_t *collision;
static bool solid(int x,int y) {
    if(x<0 || x>=WORLD_W) return true;
    if(y<200) return false;
    if(y>=WORLD_H) return true;
    return collision[y*WORLD_W+x]!=0;
}
static bool blocked(float x,float y) {
    for(int py=(int)y-35;py<(int)y;py++)
        for(int px=(int)x-5;px<=(int)x+5;px++)
            if(solid(px,py)) return true;
    return false;
}
#endif
static void reset_player(Player *p) { *p=(Player){29,291,0,0,false}; }
#ifdef WF_HOST_TEST
static void step_player(Player *p,int direction,bool jump) {
    if(direction) p->facing=direction<0?16:0;
    if(jump && p->grounded) { p->vy=-9.0f; p->grounded=false; }
    float nx=p->x+direction*2.0f;
    if(!blocked(nx,p->y)) p->x=nx;
    else if(p->grounded) {
        // Short steps approximate sloped silhouettes; original MMF movement is not yet converted.
        for(int rise=1;rise<=4;rise++) if(!blocked(nx,p->y-rise)) {p->x=nx;p->y-=rise;break;}
    }
    p->vy=fminf(p->vy+0.35f,8.0f);
    float target=p->y+p->vy;
    float delta=p->vy>=0?1.0f:-1.0f;
    p->grounded=false;
    while(fabsf(target-p->y)>0.001f) {
        float next=fabsf(target-p->y)<=1.0f?target:p->y+delta;
        if(blocked(p->x,next)) { p->grounded=p->vy>0; p->vy=0;break; }
        p->y=next;
    }
    if(p->y>WORLD_H-50) reset_player(p);
}
#endif
#endif
