#ifndef WF_REVIVAL_H
#define WF_REVIVAL_H
#include "wf_movement_game.h"
#include "wf_grass.h"
#include "wf_motion.h"
typedef struct {
    bool enabled,window_enabled;
    int window_x,window_y,window_width,window_height;
    uint64_t name_timer;
    bool active[WF_VM_MAX_ENTITIES];
    WfMotion motion[WF_VM_MAX_ENTITIES];
    WfAnimationState animation[WF_VM_MAX_ENTITIES];
    double fraction_x[WF_VM_MAX_ENTITIES],fraction_y[WF_VM_MAX_ENTITIES];
} WfRevival;
/* Original 1187 only; no debug potion, hero death or other name animations. */
bool wf_revival_init(WfRevival *revival,const WfVm *vm);
bool wf_revival_window(WfRevival *revival,int x,int y,int width,int height);
/* Includes original 1092/1210 projection for revival-owned 126 notifications. */
bool wf_revival_step(WfMovementGame *game,WfRevival *revival);
bool wf_revival_advance(WfMovementGame *game,WfRevival *revival);
const WfGrassSprite *wf_revival_sprite(void);
size_t wf_revival_bytes(void);
#endif
