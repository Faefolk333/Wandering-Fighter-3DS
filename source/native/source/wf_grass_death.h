#ifndef WF_GRASS_DEATH_H
#define WF_GRASS_DEATH_H
#include "wf_grass.h"
#include "wf_motion.h"
typedef struct {
    WfGrassPart parts[WF_VM_MAX_ENTITIES];
    WfMotion motion[WF_VM_MAX_ENTITIES];
    bool active[WF_VM_MAX_ENTITIES],visible[WF_VM_MAX_ENTITIES];
} WfGrassDeaths;
/* Explicit complete immediate actions of 1301. Appends stable slots without
 * reuse; caller must own at least vm.capacity entities. No explosion expansion,
 * pickup, path ticks or hardware playback implied by this action phase. */
int wf_grass_death_step(WfVm *vm,WfGrassDeaths *deaths);
/* End-of-frame motion/animation for this slice's created 120/129 objects.
 * Original timer-driven expansion and pickup rules are not part of this call.
 * Whole update is rolled back on invalid motion, coordinates or animation. */
bool wf_grass_spawn_advance(WfVm *vm,WfGrassDeaths *deaths);
const WfGrassSprite *wf_grass_death_sprite(int image);
size_t wf_grass_death_bytes(void);
#endif
