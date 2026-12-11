#ifndef WF_AREA3_H
#define WF_AREA3_H
#include "wf_area2b.h"
typedef WfTutorial WfArea3;
bool wf_area3_enter(WfArea3 *area,const char *path,const WfSceneGlobals *globals,const WfInput *input,int music);
bool wf_area3_play_tick(WfArea3 *area,WfSceneGlobals *globals,const WfInput *input);
bool wf_area3_from_map(WfArea3 *area,WfSceneGlobals *globals,WfMap *map,WfInput *input,const char *path);
bool wf_area3_full_camera(WfArea3 *area,double x,double y);
void wf_area3_free(WfArea3 *area);
bool wf_area3_camera(const WfArea3 *area,int *x,int *y);
bool wf_area3_display_bounds(const WfVmEntity *entity,int image,WfRect *bounds);
size_t wf_area3_display_bytes(void);
bool wf_area3_render(const WfArea3 *area,const uint8_t *rgba,size_t rgba_bytes,uint8_t *rgb,size_t rgb_bytes);
#endif
