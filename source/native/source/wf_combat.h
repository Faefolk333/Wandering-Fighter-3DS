#ifndef WF_COMBAT_H
#define WF_COMBAT_H
#include "wf_movement_game.h"
#include "wf_body.h"
/* Original partial scheduler: attack states and completion, not enemy damage. */
bool wf_combat_step(WfMovementGame *game,WfBody *body,int horizontal,int vertical,
                    bool jump_pressed,bool attack_pressed,bool guard_pressed,
                    bool jump_held,bool attack_held,bool guard_held);
typedef bool (*WfCombatPhase)(WfMovementGame *,const WfBody *,void *);
/* Optional original enemy phase after input rules, before attack completion
 * and final body animation/time advancement. Still a partial scene scheduler. */
bool wf_combat_step_with_phase(WfMovementGame *game,WfBody *body,int horizontal,int vertical,
                    bool jump_pressed,bool attack_pressed,bool guard_pressed,
                    bool jump_held,bool attack_held,bool guard_held,WfCombatPhase phase,void *context);
#endif
