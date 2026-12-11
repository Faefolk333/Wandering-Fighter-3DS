#ifndef WF_CONTINUE_MENU_H
#define WF_CONTINUE_MENU_H
#include "wf_events.h"
#include "wf_grass.h"
#include "wf_save.h"
#include "wf_gold.h"
typedef struct {int image,x,y;} WfMenuBackdrop;
typedef struct {
    bool loaded,ended,groups[8],once[73],previous[73],timer_seen[73];
    int pending_frame_handle,pending_frame_index,error_rule;
    unsigned previous_direction;
    uint64_t every[73];
    WfIniCursor cursor;
    WfVm vm;WfVmEntity entities[WF_VM_MAX_ENTITIES];
} WfContinueMenu;
/* Real original EXE table; false for an invalid handle, not an identity guess. */
bool wf_scene_resolve_handle(int handle,int *index);
bool wf_scene_raw_handle(int index,int *handle);
/* Only supported destination is original scene 1 / handle28. Enter is atomic,
 * carries checked global data, clears input edges and resets the scene clock.
 * Missing continues36 uses its original default 0, never invented credits. */
bool wf_continue_menu_enter(WfContinueMenu *menu,int handle,const WfVm *prior,const WfInput *held);
/* Reads a bounded memory checkpoint only; no SD or original PC-save writes. */
bool wf_continue_menu_step(WfContinueMenu *menu,const WfInput *input,const WfSaveStore *checkpoint);
const WfGrassSprite *wf_continue_menu_sprite(int image);
size_t wf_continue_menu_bytes(void);
size_t wf_continue_menu_backdrop_count(void);
const WfMenuBackdrop *wf_continue_menu_backdrop(size_t index);
bool wf_continue_menu_credit_glyphs(const WfContinueMenu *menu,WfGoldGlyph *glyphs,size_t capacity,size_t *count);
#endif
