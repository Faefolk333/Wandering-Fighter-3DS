#ifndef WF_PRESENTATION_H
#define WF_PRESENTATION_H
#include <stdint.h>
#include <stdbool.h>

typedef struct {int x,y,width,height;} WfRect;
typedef struct {int flash_interval,flash_clock;bool visible,alive;uint8_t opacity;} WfDisplayState;
bool wf_near_border(WfRect object,WfRect window,int margin);
bool wf_ink_alpha(int effect,int value,uint8_t *alpha);
/* Static original RGBA filters need object metadata; unknown filters fail.
 * Dynamic ink actions retain the strict generic mode/parameter API above. */
bool wf_object_ink_alpha(int object,int effect,int value,uint8_t *alpha);
void wf_flash_tick(WfDisplayState *state,int elapsed_ms);
void wf_blend_rgb(uint8_t *destination,const uint8_t *rgba,uint8_t opacity);
#endif
