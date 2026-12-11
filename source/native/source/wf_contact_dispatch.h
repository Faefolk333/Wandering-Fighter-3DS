#ifndef WF_CONTACT_DISPATCH_H
#define WF_CONTACT_DISPATCH_H
#include "wf_contacts.h"
#include "wf_events.h"
/* Execute one collision group atomically. Shapes are current world-space
 * masks, indexed exactly like vm->entities. State commits only on success.
 * Returns executed rule count, or -1 with VM and contact state unchanged. */
int wf_contact_dispatch(WfVm *vm,const WfRule *rule,const WfMask *shapes,
    uint64_t first,uint64_t second,WfContactState *state);
#endif
