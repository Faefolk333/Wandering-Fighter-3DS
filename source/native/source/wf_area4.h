#ifndef WF_AREA4_H
#define WF_AREA4_H
#include "wf_area3.h"
bool wf_area4a_enter(WfTutorial *area,const char *path,const WfSceneGlobals *globals,const WfInput *input,int music);
bool wf_area4a_play_tick(WfTutorial *area,WfSceneGlobals *globals,const WfInput *input);
bool wf_area4a_full_camera(WfTutorial *area,double x,double y);
void wf_area4a_free(WfTutorial *area);
bool wf_area4a_camera(const WfTutorial *area,int *x,int *y);
bool wf_area4a_display_bounds(const WfVmEntity *entity,int image,WfRect *bounds);
size_t wf_area4a_display_bytes(void);
bool wf_area4a_render(const WfTutorial *area,const uint8_t *rgba,size_t rgba_bytes,uint8_t *rgb,size_t rgb_bytes);
bool wf_area4b_enter(WfTutorial *area,const char *path,const WfSceneGlobals *globals,const WfInput *input,int music);
bool wf_area4b_play_tick(WfTutorial *area,WfSceneGlobals *globals,const WfInput *input);
bool wf_area4b_full_camera(WfTutorial *area,double x,double y);
void wf_area4b_free(WfTutorial *area);
bool wf_area4b_camera(const WfTutorial *area,int *x,int *y);
bool wf_area4b_display_bounds(const WfVmEntity *entity,int image,WfRect *bounds);
size_t wf_area4b_display_bytes(void);
bool wf_area4b_render(const WfTutorial *area,const uint8_t *rgba,size_t rgba_bytes,uint8_t *rgb,size_t rgb_bytes);
bool wf_area4c_enter(WfTutorial *area,const char *path,const WfSceneGlobals *globals,const WfInput *input,int music);
bool wf_area4c_play_tick(WfTutorial *area,WfSceneGlobals *globals,const WfInput *input);
bool wf_area4c_full_camera(WfTutorial *area,double x,double y);
void wf_area4c_free(WfTutorial *area);
bool wf_area4c_camera(const WfTutorial *area,int *x,int *y);
bool wf_area4c_display_bounds(const WfVmEntity *entity,int image,WfRect *bounds);
size_t wf_area4c_display_bytes(void);
bool wf_area4c_render(const WfTutorial *area,const uint8_t *rgba,size_t rgba_bytes,uint8_t *rgb,size_t rgb_bytes);
bool wf_area4a_from_map(WfTutorial *area,WfSceneGlobals *globals,WfMap *map,WfInput *input,const char *path);
bool wf_area4b_from_area4a(WfTutorial *area,WfSceneGlobals *globals,WfTutorial *previous,WfInput *input,const char *path);
bool wf_area4c_from_area4b(WfTutorial *area,WfSceneGlobals *globals,WfTutorial *previous,WfInput *input,const char *path);
#endif
