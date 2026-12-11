#ifndef WF_AREA2A_H
#define WF_AREA2A_H
#include "wf_tutorial_display.h"
#include "wf_map.h"
/* Fixed initial slots include dead loader-owned templates. Two ordinary
 * enemy deaths exceed256 storage slots while their source explosions overlap.
 * Use the existing bounded512 adapter consistently in engine/render/handoffs. */
#define WF_AREA2A_CAPACITY WF_VM_SCENE_MAX_ENTITIES
typedef WfTutorial WfArea2A;
bool wf_area2a_enter(WfArea2A *area,const char *path,const WfSceneGlobals *globals,const WfInput *input,int music);
bool wf_area2a_play_tick(WfArea2A *area,WfSceneGlobals *globals,const WfInput *input);
bool wf_area2a_from_map(WfArea2A *area,WfSceneGlobals *globals,WfMap *map,WfInput *input,const char *path);
bool wf_area2a_full_camera(WfArea2A *area,double x,double y);
void wf_area2a_free(WfArea2A *area);
bool wf_area2a_camera(const WfArea2A *area,int *x,int *y);
bool wf_area2a_display_bounds(const WfVmEntity *entity,int image,WfRect *bounds);
size_t wf_area2a_display_bytes(void);
bool wf_area2a_render(const WfArea2A *area,const uint8_t *rgba,size_t rgba_bytes,uint8_t *rgb,size_t rgb_bytes);
#endif
