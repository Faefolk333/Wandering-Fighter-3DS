#ifndef WF_SCRIPT_TYPES_H
#define WF_SCRIPT_TYPES_H
#include "wf_events.h"
/* Immutable source instructions only. Mutable selection, edge state, clocks
 * and journal/RNG state remain in the per-scene transaction. */
typedef struct {int type,code,object,index,comparison;bool negated;WfExpression expression;int extra[4];} ScriptCondition;
typedef struct {int type,code,object,index;WfExpression expression;int extra[4];} ScriptAction;
_Static_assert(sizeof(ScriptCondition)==(sizeof(void*)==4?48:56),"unchanged condition ABI");
_Static_assert(sizeof(ScriptAction)==(sizeof(void*)==4?40:48),"unchanged action ABI");
#endif
