#ifndef WF_SCENE_GLOBALS_H
#define WF_SCENE_GLOBALS_H
#include "wf_events.h"
typedef struct {int identity;double values[32],counter;} WfGlobalEntry;
typedef struct {size_t count;WfGlobalEntry entries[WF_VM_MAX_ENTITIES];double system[64];} WfSceneGlobals;
/* Named original globals survive scenes which do not instantiate them.
 * No positions, masks, particles, timers or runtime pointers are persisted. */
bool wf_scene_globals_capture(WfSceneGlobals *globals,const WfVm *vm);
bool wf_scene_globals_valid(const WfSceneGlobals *globals);
/* Immutable original named-global identity metadata, not mutable-store validity. */
bool wf_scene_globals_is_shared(int object);
bool wf_scene_globals_restore(const WfSceneGlobals *globals,WfVm *vm);
/* Explicit large-scene adapter; persistent identity storage remains64 entries.
 * Duplicate named globals still fail atomically, regardless of scene size. */
bool wf_scene_globals_capture_large(WfSceneGlobals *globals,const WfVm *vm);
bool wf_scene_globals_restore_large(const WfSceneGlobals *globals,WfVm *vm);
/* Opt-in shared-alterable profile (Chowdren default config). Capture admits
 * duplicates ONLY when their values/counters are identical; never merges.
 * Publish copies one global object's alterables to every stored same-identity
 * instance and the persistent store; counters are not shared. Call in an outer
 * transaction when pairing this with an event write. Legacy APIs stay strict. */
bool wf_scene_globals_capture_coherent_large(WfSceneGlobals *globals,const WfVm *vm);
bool wf_scene_globals_publish_shared_large(WfSceneGlobals *globals,WfVm *vm,size_t slot);
/* Extended full-scene path up to512 entities, same64 persistent identities. */
bool wf_scene_globals_capture_coherent_extended(WfSceneGlobals *globals,const WfVm *vm);
bool wf_scene_globals_restore_extended(const WfSceneGlobals *globals,WfVm *vm);
bool wf_scene_globals_publish_shared_extended(WfSceneGlobals *globals,WfVm *vm,size_t slot);
#endif
