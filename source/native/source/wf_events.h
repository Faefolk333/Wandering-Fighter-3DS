#ifndef WF_EVENTS_H
#define WF_EVENTS_H
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "wf_input.h"
#include "wf_collision.h"
#include "wf_audio_commands.h"

/* First bounded native event VM. Unsupported instruction/data is an error,
 * never an ignored rule. Not yet the complete MMF event surface. */
#define WF_VM_MAX_ENTITIES 64
/* Opt-in large scenes. Existing movement/grass/contact adapters stay64-slot;
 * widening their storage without widening selection would be unsafe. */
#define WF_VM_LARGE_MAX_ENTITIES 256
/* Full scene engine's explicit extended profile; legacy64/256 APIs retain
 * their old limits. Not a blanket widening of existing collision adapters. */
#define WF_VM_SCENE_MAX_ENTITIES 512
/* AREA12's original event IDs reach2191. Storage grows only; the legacy
 * rule executor keeps its explicit2048-ID contract. */
#define WF_VM_SCENE_MAX_RULES 2304
#define WF_VM_MAX_STACK 32
typedef struct {
    int object;bool alive;double x,y,values[32];
    unsigned qualifiers[8],qualifier_count;
    /* Immutable pixel data with offsets relative to the current entity point. */
    WfMask mask;int mask_offset_x,mask_offset_y;
    int animation,frame;bool animation_finished;
    double counter,counter_min,counter_max;bool counter_bounded;int paragraph;
} WfVmEntity;
typedef enum {WF_E_NUMBER,WF_E_X,WF_E_Y,WF_E_ALT,WF_E_ADD,WF_E_SUB,WF_E_MUL,WF_E_DIV,WF_E_COUNTER} WfExprOp;
typedef struct {int op,object,index;double value;} WfExprToken;
typedef struct {const WfExprToken *tokens;size_t count;} WfExpression;
typedef enum {WF_C_ALWAYS,WF_C_ALT,WF_C_KEY_HELD,WF_C_KEY_PRESSED,WF_C_JOY_PRESSED,WF_C_JOY_RELEASED,WF_C_JOY_DIRECTION,WF_C_OVERLAP,WF_C_BACKDROP,WF_C_START,WF_C_EDGE,WF_C_ANIMATION_FINISHED,WF_C_CONTACT,WF_C_COUNTER} WfConditionOp;
typedef struct {int op,object,index,comparison;bool negated;WfExpression expression;} WfCondition;
typedef enum {WF_A_SET_ALT,WF_A_ADD_ALT,WF_A_SUB_ALT,WF_A_SET_X,WF_A_SET_Y,WF_A_SAMPLE,WF_A_COUNTER,WF_A_PARAGRAPH,WF_A_ADD_COUNTER,WF_A_SUB_COUNTER} WfActionOp;
typedef struct {int op,object,index;WfExpression expression;} WfAction;
typedef struct {int original_index;const WfCondition *conditions;size_t condition_count;const WfAction *actions;size_t action_count;} WfRule;
typedef struct {
    WfVmEntity *entities;size_t count;
    /* Storage capacity is needed only by explicit spawning adapters. */
    size_t capacity;
    uint32_t keys[8],pressed_keys[8];
    WfInput input;
    const WfMask *background;size_t background_count;
    uint64_t time_ms;
    bool previous[WF_VM_SCENE_MAX_RULES];
    /* Per-tick commands; hardware playback remains a separate integration. */
    int samples[32];size_t sample_count;
    unsigned sample_flags[32]; /* Original command metadata, not playback. */
    WfAudioCommands audio;
} WfVm;
/* Returns 1 executed, 0 predicate false, -1 unsupported/invalid. Actions are
 * rolled back on error. Caller supplies original event order/group gating. */
int wf_rule_execute(WfVm *vm,const WfRule *rule);
/* Triggered collision rules require an explicit pair selected by the caller.
 * They cannot be run as ordinary continuous-overlap rules. */
int wf_rule_execute_pair(WfVm *vm,const WfRule *rule,size_t first,size_t second);
/* Explicit256-slot selection path. count <= capacity <=256 is mandatory.
 * Per-rule rollback is heap-backed; this is not a full scene scheduler. */
int wf_rule_execute_large(WfVm *vm,const WfRule *rule);
int wf_rule_execute_large_pair(WfVm *vm,const WfRule *rule,size_t first,size_t second);
#endif
