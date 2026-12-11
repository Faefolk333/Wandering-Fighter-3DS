#ifndef WF_BOTTOM_UI_H
#define WF_BOTTOM_UI_H
#include <stdbool.h>
#include <stdint.h>
enum {WF_UI_MENU,WF_UI_HIDDEN,WF_UI_CONFIRM};
enum {WF_UI_NONE,WF_UI_CONTINUE,WF_UI_NEW,WF_UI_EXIT};
typedef struct {int mode,selected;bool has_save,in_game,dirty,error;int error_scene,error_rule;} WfBottomUi;
void wf_bottom_ui_init(WfBottomUi*,bool has_save);
/* Touch-down wakes only. The wake touch never selects a menu command.
 * Action keys are fresh edges; released/held buttons cannot leak to the VM. */
int wf_bottom_ui_event(WfBottomUi*,int move,bool accept,bool back,bool touch,int tx,int ty);
/* Row-major RGB888, 320x240. No hardware/font/asset dependencies. */
void wf_bottom_ui_render(const WfBottomUi*,const char *save_status,uint8_t rgb[320*240*3]);
void wf_bottom_ui_rgb565(const uint8_t rgb[320*240*3],uint16_t rotated[320*240]);
#endif
