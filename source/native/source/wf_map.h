#ifndef WF_MAP_H
#define WF_MAP_H
#include "wf_grass.h"
#include "wf_motion.h"
#include "wf_scene_globals.h"
typedef struct {WfGrassSprite sprite;int ax,ay;} WfMapSprite;
typedef struct {
    bool loaded,ended,groups[9],visible[WF_VM_MAX_ENTITIES],projectile[WF_VM_MAX_ENTITIES];
    int pending_frame_handle,pending_frame_index,error_rule,music_handle,music_command;
    double camera_x,camera_y;
    uint64_t every[64];
    WfVm vm;WfVmEntity entities[WF_VM_MAX_ENTITIES];
    WfGrassPart parts[WF_VM_MAX_ENTITIES];WfMotion motion[WF_VM_MAX_ENTITIES];
} WfMap;
bool wf_map_enter(WfMap *map,int handle,const WfSceneGlobals *globals,const WfInput *held,int music_handle);
bool wf_map_step(WfMap *map,const WfInput *input);
const WfMapSprite *wf_map_sprite(int image);
size_t wf_map_bytes(void);
/* World camera top-left, clamp to original 640x400 playfield. */
bool wf_map_camera(const WfMap *map,int *x,int *y);
/* Current image/opacity and original scroll-independent flag. */
bool wf_map_render_slot(const WfMap *map,size_t slot,int *image,bool *local,unsigned char *opacity);
#endif
