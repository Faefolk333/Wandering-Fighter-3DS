#ifndef WF_FRONTEND_H
#define WF_FRONTEND_H
#include "wf_scene_globals.h"
#include "wf_save.h"
#include "wf_grass.h"
#include "wf_motion.h"
/* Original frontend/options30/new-game34/between-stages2.
 * Checkpoints stay bounded/in memory (main has a separate disk adapter).
 * Audio metadata and ordered journal commit atomically; device is separate. */
#define WF_FRONT_RULE_CAPACITY 256
#define WF_FRONT_GROUP_CAPACITY 16
typedef struct {
    bool loaded,ended,groups[WF_FRONT_GROUP_CAPACITY],timer_seen[WF_FRONT_RULE_CAPACITY],visible[WF_VM_MAX_ENTITIES],previous[WF_FRONT_RULE_CAPACITY];uint64_t every[WF_FRONT_RULE_CAPACITY];
    unsigned previous_direction;int scene,pending_frame_handle,pending_frame_index,error_rule,music_handle,music_command;
    WfVm vm;WfVmEntity entities[WF_VM_MAX_ENTITIES];WfMotion motion[WF_VM_MAX_ENTITIES];WfGrassPart parts[WF_VM_MAX_ENTITIES];WfIniCursor cursor;
    int camera_x,camera_y,order[WF_VM_MAX_ENTITIES];
} WfFrontEnd;
typedef struct {int scene,image,x,y;} WfFrontBackdrop;
typedef struct {int image,x,y;} WfFrontGlyph;
bool wf_frontend_enter(WfFrontEnd *front,int handle,const WfSceneGlobals *globals,const WfInput *held,int music);
bool wf_frontend_step(WfFrontEnd *front,WfSceneGlobals *globals,const WfInput *input,WfSaveStore *checkpoint);
const WfGrassSprite *wf_frontend_sprite(int image);
size_t wf_frontend_bytes(void);
size_t wf_frontend_backdrop_count(void);
const WfFrontBackdrop *wf_frontend_backdrop(size_t index);
bool wf_frontend_render_slot(const WfFrontEnd *front,size_t slot,int *image);
bool wf_frontend_counter_glyphs(const WfFrontEnd *front,size_t slot,WfFrontGlyph *glyphs,size_t capacity,size_t *count);
bool wf_frontend_camera(const WfFrontEnd *front,int *x,int *y);
bool wf_frontend_draw_order(const WfFrontEnd *front,size_t *slots,size_t capacity,size_t *count);
#endif
