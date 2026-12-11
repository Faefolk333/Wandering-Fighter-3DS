#ifndef WF_AREA1_H
#define WF_AREA1_H
#include "wf_tutorial_display.h"
#include "wf_map.h"
/* AREA1 uses the same transactional source-event/motion/render implementation.
 * Current 256-object bound remains; this is an opt-in source model, not a
 * completed console stage or proof of Windows-runtime parity. */
typedef WfTutorial WfArea1;
bool wf_area1_enter(WfArea1 *area,const char *path,const WfSceneGlobals *globals,const WfInput *input,int music);
bool wf_area1_play_tick(WfArea1 *area,WfSceneGlobals *globals,const WfInput *input);
/* Original completed map destination, complete globals, fresh full context.
 * Does not execute the dormant debug/restart18 projection. */
bool wf_area1_from_map(WfArea1 *area,WfSceneGlobals *globals,WfMap *map,WfInput *input,const char *path);
bool wf_area1_full_camera(WfArea1 *area,double x,double y);
void wf_area1_free(WfArea1 *area);
bool wf_area1_camera(const WfArea1 *area,int *x,int *y);
bool wf_area1_display_bounds(const WfVmEntity *entity,int image,WfRect *bounds);
size_t wf_area1_display_bytes(void);
bool wf_area1_render(const WfArea1 *area,const uint8_t *rgba,size_t rgba_bytes,uint8_t *rgb,size_t rgb_bytes);
#endif
