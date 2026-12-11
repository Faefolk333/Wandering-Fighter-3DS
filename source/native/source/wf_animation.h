#ifndef WF_ANIMATION_H
#define WF_ANIMATION_H
#include <stddef.h>
#include <stdbool.h>
typedef struct {
    int direction, speed, repeat, repeat_frame;
    const int *images; size_t count;
} WfAnimationDirection;
typedef struct {
    int id; const WfAnimationDirection *directions; size_t count;
} WfAnimation;
typedef struct {
    int animation, direction, last_exact_direction;
    int key_animation, key_direction, frame, clock, loops;
    bool playing, finished;
} WfAnimationState;
void wf_animation_init(WfAnimationState *state);
/* Sparse MMF animation lookup and 50 Hz timing. Returns image handle or -1.
 * Forced-animation restoration is a separate event-runtime responsibility. */
int wf_animation_step(const WfAnimation *bank,size_t count,WfAnimationState *state);
#endif
