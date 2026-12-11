#ifndef WF_MOVEMENT_GAME_H
#define WF_MOVEMENT_GAME_H
#include "wf_events.h"
typedef struct {int entity,dx,dy;} WfMovementBinding;
typedef struct {
    WfVm vm;WfMovementBinding *bindings;size_t binding_count;
    /* Loader-owned silhouettes stay owned even when live animation masks
     * replace entity.mask with immutable sprite-bank memory. */
    const uint8_t **owned_masks;
    int hero,mode;int error_rule;
} WfMovementGame;
bool wf_movement_load(WfMovementGame *game,const char *path);
void wf_movement_free(WfMovementGame *game);
bool wf_movement_step(WfMovementGame *game,int direction,bool jump_pressed);
/* Input commands only: attack/guard flags still require full combat rules. */
bool wf_movement_step_input(WfMovementGame *game,int direction,int vertical,bool jump_pressed,bool attack_pressed,bool guard_pressed);
bool wf_movement_begin(WfMovementGame *game,int direction,int vertical,bool jump_pressed,bool attack_pressed,bool guard_pressed);
bool wf_movement_rules(WfMovementGame *game,int first,int last);
#endif
