#ifndef WF_GRASS_H
#define WF_GRASS_H
#include "wf_animation.h"
#include "wf_events.h"
typedef struct {int id,w,h,hx,hy,offset,mask_offset;} WfGrassSprite;
typedef struct {WfAnimationState animation;int image;} WfGrassPart;
typedef struct {WfGrassPart parts[WF_VM_MAX_ENTITIES];uint64_t timer;} WfGrass;
/* Stable VM slot indices; reinitialize on scene reload. Explicit original
 * 246 animation/reaction slice, not death, drops or forced restoration. */
bool wf_grass_init(WfGrass *grass,WfVm *vm);
bool wf_grass_rules(WfGrass *grass,WfVm *vm);
bool wf_grass_advance(WfGrass *grass,WfVm *vm);
const WfGrassSprite *wf_grass_sprite(int image);
size_t wf_grass_bytes(void);
#endif
