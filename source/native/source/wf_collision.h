#ifndef WF_COLLISION_H
#define WF_COLLISION_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/* One bit per pixel, least significant bit first, independently padded rows. */
typedef struct {
    int x,y,width,height;
    const uint8_t *pixels;
    size_t stride;
} WfMask;
bool wf_masks_overlap(const WfMask *a,const WfMask *b);
#endif
