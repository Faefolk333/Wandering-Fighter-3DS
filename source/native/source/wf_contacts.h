#ifndef WF_CONTACTS_H
#define WF_CONTACTS_H
#include "wf_collision.h"
/* One stable-index state per distinct object/qualifier collision group.
 * Matches inspected Chowdren non-repeated dispatch; not executable-trace parity.
 * Entity-slot reuse must clear its bits before scanning. */
typedef struct {uint64_t first,second;} WfContactState;
typedef struct {uint8_t first,second;} WfContactPair;
/* Disjoint groups only for this first weapon/enemy implementation. No entity
 * actions occur here. Caller executes each returned pair then commits state.
 * On failure all caller outputs remain unchanged. */
bool wf_contacts_prepare(const WfMask *shapes,size_t count,uint64_t first,uint64_t second,
    const WfContactState *previous,WfContactState *next,WfContactPair *pairs,
    size_t capacity,size_t *pair_count);
#endif
