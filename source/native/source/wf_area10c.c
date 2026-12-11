#include "wf_stage_batch.h"
#define WF_SCENE_SCRIPT_DATA "area10c_script_data.h"
#define WF_SCENE_INDEX 23
#define WF_SCENE_WIDTH 2500
#define WF_SCENE_HEIGHT 1000
#define WF_SCENE_INITIAL_COUNT 248
#define WF_SCENE_GROUP_COUNT 23
#define WF_SCENE_LEGACY_CONTACTS 0
#define WF_SCENE_CAPACITY 512
#define wf_tutorial_enter wf_area10c_enter
#define wf_tutorial_free wf_area10c_free
#define wf_tutorial_step wf_area10c_step
#define wf_tutorial_gameplay_step wf_area10c_gameplay_step
#define wf_tutorial_tick wf_area10c_tick
#define wf_tutorial_interaction_tick wf_area10c_interaction_tick
#define wf_tutorial_view_tick wf_area10c_view_tick
#define wf_tutorial_combat_tick wf_area10c_combat_tick
#define wf_tutorial_full_tick wf_area10c_full_tick
#define wf_tutorial_play_tick wf_area10c_play_tick
#define wf_tutorial_full_camera wf_area10c_full_camera
#define wf_tutorial_camera wf_area10c_camera
#define wf_tutorial_display_bounds wf_area10c_display_bounds
#include "wf_tutorial.c"
bool wf_area10c_to_menu(WfSceneGlobals *g,WfContinueMenu *menu,WfTutorial *a,WfInput *input){return wf_scene_full_to_menu(g,menu,a,input,23,248,512);}
