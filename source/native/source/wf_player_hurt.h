#ifndef WF_PLAYER_HURT_H
#define WF_PLAYER_HURT_H
#include "wf_movement_game.h"
typedef struct {
    bool enabled,visible[4];
    uint64_t immunity_timer,blink_timers[8];
} WfPlayerHurt;
/* Explicit AREA 1 projection. Initialization applies original rule 18's
 * life=20 to a new scene fixture; not a save/load or revival operation. */
bool wf_player_hurt_init(WfPlayerHurt *hurt,WfVm *vm);
/* Early visibility/helpers and 897..920 before 1288/1289 grass contact.
 * Current integration uses the provisional encounter callback ordering. */
bool wf_player_hurt_before(WfMovementGame *game,WfPlayerHurt *hurt);
bool wf_player_hurt_grass(WfMovementGame *game,WfPlayerHurt *hurt);
#endif
