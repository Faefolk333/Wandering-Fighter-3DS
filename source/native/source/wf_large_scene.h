#ifndef WF_LARGE_SCENE_H
#define WF_LARGE_SCENE_H
#include "wf_scene_globals.h"
/* WFL1 initial scene data, not a full scheduler/renderer. Bounded256-slot
 * storage owns initial masks separately from later immutable animation masks. */
typedef struct {
    bool loaded;int scene,width,height;WfVm vm;
    uint8_t *kinds,*visible;const uint8_t **owned_masks;
    void *resume_paths; /* Optional owned immutable node arena; no VM pointers on disk. */
} WfLargeScene;
bool wf_large_scene_load(WfLargeScene *scene,const char *path,const WfSceneGlobals *globals,const WfInput *held);
/* Explicit source identity/dimensions; a mismatched file fails transactionally. */
bool wf_large_scene_load_for(WfLargeScene *scene,const char *path,const WfSceneGlobals *globals,const WfInput *held,int index,int width,int height);
bool wf_large_scene_load_capacity(WfLargeScene *scene,const char *path,const WfSceneGlobals *globals,const WfInput *held,int index,int width,int height,size_t capacity);
void wf_large_scene_free(WfLargeScene *scene);
#endif
