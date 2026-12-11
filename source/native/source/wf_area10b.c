#include "wf_stage_batch.h"
#define WF_SCENE_SCRIPT_DATA "area10b_script_data.h"
#define WF_SCENE_INDEX 22
#define WF_SCENE_WIDTH 1000
#define WF_SCENE_HEIGHT 1200
#define WF_SCENE_INITIAL_COUNT 291
#define WF_SCENE_GROUP_COUNT 21
#define WF_SCENE_LEGACY_CONTACTS 0
#define WF_SCENE_CAPACITY 512
#define wf_tutorial_enter wf_area10b_enter
#define wf_tutorial_free wf_area10b_free
#define wf_tutorial_step wf_area10b_step
#define wf_tutorial_gameplay_step wf_area10b_gameplay_step
#define wf_tutorial_tick wf_area10b_tick
#define wf_tutorial_interaction_tick wf_area10b_interaction_tick
#define wf_tutorial_view_tick wf_area10b_view_tick
#define wf_tutorial_combat_tick wf_area10b_combat_tick
#define wf_tutorial_full_tick wf_area10b_full_tick
#define wf_tutorial_play_tick wf_area10b_play_tick
#define wf_tutorial_full_camera wf_area10b_full_camera
#define wf_tutorial_camera wf_area10b_camera
#define wf_tutorial_display_bounds wf_area10b_display_bounds
#include "wf_tutorial.c"
bool wf_area10b_to_menu(WfSceneGlobals *g,WfContinueMenu *menu,WfTutorial *a,WfInput *input){return wf_scene_full_to_menu(g,menu,a,input,22,291,512);}
