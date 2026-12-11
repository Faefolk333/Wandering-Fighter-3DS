#include "wf_stage_batch.h"
#define WF_SCENE_SCRIPT_DATA "area11b_script_data.h"
#define WF_SCENE_INDEX 25
#define WF_SCENE_WIDTH 1600
#define WF_SCENE_HEIGHT 1600
#define WF_SCENE_INITIAL_COUNT 221
#define WF_SCENE_GROUP_COUNT 23
#define WF_SCENE_LEGACY_CONTACTS 0
#define WF_SCENE_CAPACITY 512
#define wf_tutorial_enter wf_area11b_enter
#define wf_tutorial_free wf_area11b_free
#define wf_tutorial_step wf_area11b_step
#define wf_tutorial_gameplay_step wf_area11b_gameplay_step
#define wf_tutorial_tick wf_area11b_tick
#define wf_tutorial_interaction_tick wf_area11b_interaction_tick
#define wf_tutorial_view_tick wf_area11b_view_tick
#define wf_tutorial_combat_tick wf_area11b_combat_tick
#define wf_tutorial_full_tick wf_area11b_full_tick
#define wf_tutorial_play_tick wf_area11b_play_tick
#define wf_tutorial_full_camera wf_area11b_full_camera
#define wf_tutorial_camera wf_area11b_camera
#define wf_tutorial_display_bounds wf_area11b_display_bounds
#include "wf_tutorial.c"
bool wf_area11b_to_menu(WfSceneGlobals *g,WfContinueMenu *menu,WfTutorial *a,WfInput *input){return wf_scene_full_to_menu(g,menu,a,input,25,221,512);}
