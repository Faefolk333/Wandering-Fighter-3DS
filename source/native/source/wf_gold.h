#ifndef WF_GOLD_H
#define WF_GOLD_H
#include "wf_grass_death.h"
#include "wf_contacts.h"
typedef struct {int image,x,y;} WfGoldGlyph;
typedef struct {
    WfContactState contacts,solids,rewards;uint32_t random;uint64_t timers[6],hidden;bool enabled;
    bool window_enabled;int window_x,window_y,window_width,window_height;
    bool playfield_enabled;int playfield_width,playfield_height;uint64_t projectile_entered;
    bool active[WF_VM_MAX_ENTITIES];WfMotion motion[WF_VM_MAX_ENTITIES];
    double fraction_x[WF_VM_MAX_ENTITIES],fraction_y[WF_VM_MAX_ENTITIES];
    WfAnimationState animations[WF_VM_MAX_ENTITIES];
    int error_rule;
} WfGold;
/* Integer image counter 127 only; original right/bottom glyph anchoring.
 * On invalid input/capacity, outputs remain unchanged. */
bool wf_gold_layout(double value,int x,int y,WfGoldGlyph *glyphs,size_t capacity,size_t *count);
const WfGrassSprite *wf_gold_sprite(int image);
size_t wf_gold_bytes(void);
int wf_gold_symbol(void);
bool wf_gold_init(WfGold *gold,WfVm *vm);
/* Original logical game window, not the 400x240 framebuffer. Optional for
 * isolated motion fixtures; invalid requests preserve the previous window. */
bool wf_gold_window(WfGold *gold,int x,int y,int width,int height);
/* Opt-in inspected Anaconda projectile/far-field policy for controller 130.
 * Full EXE destruction timing is not verified. Independent from camera. */
bool wf_gold_playfield(WfGold *gold,int width,int height);
/* Explicit pair-scoped 1094/999, gold-only bounce/lifetime/timers and 1098.
 * Inspected alternative-runtime RNG; not
 * original executable seed/order parity. New floating slots are appended.
 * 1207 is optional on caller-supplied logical window. Original non-gold parts
 * of 1098 and upper-border cleanup remain separate. Optional playfield cleanup
 * uses inspected Anaconda policy, not verified EXE timing. Reward rules
 * 1093/1095/1097/1099 and 1098-hide are included. */
bool wf_gold_step(WfVm *vm,WfGold *gold);
bool wf_gold_advance(WfVm *vm,WfGold *gold);
/* Internal compiled original rule 999; caller supplies transaction boundary. */
bool wf_gold_solid_step(WfVm *vm,WfGold *gold);
#endif
