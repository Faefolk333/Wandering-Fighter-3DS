#ifndef WF_TUTORIAL_H
#define WF_TUTORIAL_H
#include "wf_large_scene.h"
#include "wf_animation.h"
#include "wf_motion.h"
/* Original74-rule SCRIPT boundary, opt-in1002-rule movement/body projection
 * and1220-rule acquisition/lifetime plus1242/1382-rule view/combat extensions
 * and1562-rule alternative-engine full source model (shops/audio/world scroll).
 * Both manual pair fixtures and transactional first-contact dispatch are explicit.
 * Full mode is wired into unreleased main; original EXE parity is unverified. */
typedef struct {int rule;size_t first,second;} WfTutorialContact;
#define WF_TUTORIAL_MAX_SURFACE_CONTACTS 1024
/* second==scene capacity denotes the union of original backdrop masks. These are slot
 * indexes, not object IDs; play mode remaps them when collecting dead objects. */
typedef struct {uint16_t rule,first,second;} WfTutorialSurfaceContact;
typedef struct {
    WfLargeScene scene;WfAnimationState animation[WF_VM_SCENE_MAX_ENTITIES];
    WfMotion motion[WF_VM_SCENE_MAX_ENTITIES];
    bool animating[WF_VM_SCENE_MAX_ENTITIES],combat,full;
    uint8_t ink_opacity[WF_VM_SCENE_MAX_ENTITIES];bool ink_override[WF_VM_SCENE_MAX_ENTITIES];
    /* Deterministic reference-model MT19937 seed0, not the Windows EXE RNG. */
    uint32_t rng[624];unsigned rng_index;
    bool stop_samples;int music_repeat;uint64_t music_end_ms;
    /* Silent32-channel alternative-engine clock, not DSP playback.
     * end_ms is ceiling(original WAV duration)+integer start time. */
    struct {int handle;uint64_t end_ms;bool active;} voices[32];
    double camera_x,camera_y; /* original world center, not 3DS pixels */
    int images[WF_VM_SCENE_MAX_ENTITIES];bool groups[64],seen[WF_VM_SCENE_MAX_RULES],once[WF_VM_SCENE_MAX_RULES];
    int order[WF_VM_SCENE_MAX_ENTITIES];uint32_t flash_interval[WF_VM_SCENE_MAX_ENTITIES],flash_clock[WF_VM_SCENE_MAX_ENTITIES];
    uint64_t contact_overlap[10][WF_VM_SCENE_MAX_ENTITIES/64]; /* legacy profiles use first4 words */
    WfTutorialSurfaceContact surface_overlap[WF_TUTORIAL_MAX_SURFACE_CONTACTS];size_t surface_overlap_count;
    uint64_t every[WF_VM_SCENE_MAX_RULES];int pending_frame_handle,pending_frame_index,music_handle,music_command,error_rule;bool ended;
    /* Borrowed tick-local membership index. Always NULL at API boundaries;
     * never persisted, owned, or shared between scenes/transactions. */
    void *selection_index;
    /* Borrowed tick-local destruction markers plus one "any pending" entry.
     * Read-only predicates may see same-tick destruction; actions may not.
     * Always NULL at API boundaries; never serialized or retained on failure. */
    bool *pending_destruction;
} WfTutorial;
bool wf_tutorial_enter(WfTutorial *tutorial,const char *path,const WfSceneGlobals *globals,const WfInput *held,int music);
bool wf_tutorial_step(WfTutorial *tutorial,WfSceneGlobals *globals,const WfInput *input,const WfTutorialContact *contacts,size_t count);
/* Opt-in1002-rule scene-specific movement/body + script + input projection.
 * Original ball/path motion; combat/AI/pickup scheduler/render still separate. */
bool wf_tutorial_gameplay_step(WfTutorial *tutorial,WfSceneGlobals *globals,const WfInput *input,const WfTutorialContact *contacts,size_t count);
/* Same projection with per-rule opaque-mask first-contact/separation/reentry
 * dispatch. Provisional native ordering, not an original EXE scheduler trace. */
bool wf_tutorial_tick(WfTutorial *tutorial,WfSceneGlobals *globals,const WfInput *input);
/* Extends that projection with original pickup acquisition/lifetime, equipment
 * state and post-animation command resets. No combat/AI/camera/render claim. */
bool wf_tutorial_interaction_tick(WfTutorial *tutorial,WfSceneGlobals *globals,const WfInput *input);
/* Opt-in original camera/window and notification cleanup, preserving older APIs. */
bool wf_tutorial_view_tick(WfTutorial *tutorial,WfSceneGlobals *globals,const WfInput *input);
/* Opt-in1382-rule combat/AI/rewards extension. Shops and audio playback
 * remain separate; bounded256 stable slots fail atomically when exhausted.
 * Frame-local alterables are not exported each tick. Existing scene transfer
 * rejects ambiguous duplicate globals (including original effect262). */
bool wf_tutorial_combat_tick(WfTutorial *tutorial,WfSceneGlobals *globals,const WfInput *input);
/* All1562 active source events, including shops/healing/audio predicates.
 * Declared Anaconda world-scroll/empty-coordinate semantics; sample flags1
 * are retained as commands but ignored by the Chowdren-style silent clock.
 * Chowdren default shared named alterables, not shared counters; divergent
 * initial/captured aliases are rejected, not merged. Main/title/NewGame/map
 * wiring is host-tested; no original EXE or hardware-parity guarantee. */
bool wf_tutorial_full_tick(WfTutorial *tutorial,WfSceneGlobals *globals,const WfInput *input);
/* Full profile with between-tick reclamation of destroyed dynamic objects.
 * Initial189 slots remain fixed; live dynamic order/contact identity is kept.
 * Dynamic slot numbers are not persistent handles. All256 live/storage slots
 * can still fill within one tick; that tick then fails without changing state. */
bool wf_tutorial_play_tick(WfTutorial *tutorial,WfSceneGlobals *globals,const WfInput *input);
/* Transactional world-coordinate scroll for the full model and test cuts.
 * Call before full_tick only; older projection coordinates remain unchanged. */
bool wf_tutorial_full_camera(WfTutorial *tutorial,double x,double y);
void wf_tutorial_free(WfTutorial *tutorial);
#endif
