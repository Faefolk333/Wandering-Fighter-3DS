#ifndef WF_MOTION_H
#define WF_MOTION_H
#include <stdbool.h>
#include <stddef.h>

/* Portable original-data motion used by scoped gameplay/frontend adapters. */
typedef struct {
    int speed, direction, dx, dy, cosine, sine, length;
} WfPathNode;
typedef struct {
    int x,y,direction,speed,max_speed,stopped_speed,type,node,travel_x,travel_y,path_direction;
    double fraction_x,fraction_y,remaining;
    bool moving,loop,reverse,reposition,projectile;
    bool finished_pulse; /* provisional one-update finite-path completion event */
    const WfPathNode *nodes;
    size_t node_count;
} WfMotion;
bool wf_path_enter(WfMotion *motion,int index);
bool wf_motion_tick(WfMotion *motion);
void wf_motion_stop(WfMotion *motion);
void wf_motion_start(WfMotion *motion);
/* Explicit original sprite policy, not a blanket offscreen optimization. */
bool wf_object_manual_sleep(int object);
/* Original active-sprite flags allow far retirement; caller scopes the policy. */
bool wf_object_auto_kill(int object);
#endif
