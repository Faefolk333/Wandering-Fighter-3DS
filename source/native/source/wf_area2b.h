#ifndef WF_AREA2B_H
#define WF_AREA2B_H
#include "wf_area2a.h"
typedef WfTutorial WfArea2B;
bool wf_area2b_enter(WfArea2B *area,const char *path,const WfSceneGlobals *globals,const WfInput *input,int music);
bool wf_area2b_play_tick(WfArea2B *area,WfSceneGlobals *globals,const WfInput *input);
bool wf_area2b_from_area2a(WfArea2B *area,WfSceneGlobals *globals,WfArea2A *previous,WfInput *input,const char *path);
bool wf_area2b_full_camera(WfArea2B *area,double x,double y);
void wf_area2b_free(WfArea2B *area);
bool wf_area2b_camera(const WfArea2B *area,int *x,int *y);
bool wf_area2b_display_bounds(const WfVmEntity *entity,int image,WfRect *bounds);
size_t wf_area2b_display_bytes(void);
bool wf_area2b_render(const WfArea2B *area,const uint8_t *rgba,size_t rgba_bytes,uint8_t *rgb,size_t rgb_bytes);
#endif
