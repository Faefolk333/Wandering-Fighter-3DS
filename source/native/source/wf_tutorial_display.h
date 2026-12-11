#ifndef WF_TUTORIAL_DISPLAY_H
#define WF_TUTORIAL_DISPLAY_H
#include "wf_tutorial.h"
#include "wf_presentation.h"
#include "wf_viewport.h"
typedef struct {int image,w,h,hx,hy;size_t offset;} TutorialDisplaySprite;
typedef struct {int image,x,y;} WfTutorialGlyph;
/* Validated world bounds; dynamic decimal width, independent of display flags. */
bool wf_tutorial_display_bounds(const WfVmEntity *entity,int image,WfRect *bounds);
bool wf_tutorial_camera(const WfTutorial *tutorial,int *x,int *y);
const TutorialDisplaySprite *wf_tutorial_display_sprite(int image);
size_t wf_tutorial_display_bytes(void);
bool wf_tutorial_counter_glyphs(const WfVmEntity *entity,WfTutorialGlyph *glyphs,size_t capacity,size_t *count);
/* Composes RGB directly at400x240. Source320x200 window, no physics scaling.
 * rgba can be legacy RGBA or an explicit registered compact-art handle from
 * wf_pixels_load_compact; rgba_bytes remains the original logical bank size.
 * Original bitmap assets and source-order z sorting; approximate text/animated
 * counter recipe, not EXE/GDI parity. Unknown visible ink is a hard failure.
 * All commands are checked before touching output; does not mutate tutorial. */
bool wf_tutorial_render(const WfTutorial *tutorial,const uint8_t *rgba,size_t rgba_bytes,uint8_t *rgb,size_t rgb_bytes);
#endif
