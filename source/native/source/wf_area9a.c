#include "wf_stage_batch.h"
#define WF_SCENE_SCRIPT_DATA "area9a_script_data.h"
#define WF_SCENE_INDEX 18
#define WF_SCENE_WIDTH 1850
#define WF_SCENE_HEIGHT 800
#define WF_SCENE_INITIAL_COUNT 261
#define WF_SCENE_GROUP_COUNT 23
#define WF_SCENE_LEGACY_CONTACTS 0
#define WF_SCENE_CAPACITY 512
#define wf_tutorial_enter wf_area9a_enter
#define wf_tutorial_free wf_area9a_free
#define wf_tutorial_step wf_area9a_step
#define wf_tutorial_gameplay_step wf_area9a_gameplay_step
#define wf_tutorial_tick wf_area9a_tick
#define wf_tutorial_interaction_tick wf_area9a_interaction_tick
#define wf_tutorial_view_tick wf_area9a_view_tick
#define wf_tutorial_combat_tick wf_area9a_combat_tick
#define wf_tutorial_full_tick wf_area9a_full_tick
#define wf_tutorial_play_tick wf_area9a_play_tick
#define wf_tutorial_full_camera wf_area9a_full_camera
#define wf_tutorial_camera wf_area9a_camera
#define wf_tutorial_display_bounds wf_area9a_display_bounds
#include "wf_tutorial.c"
bool wf_area9a_to_menu(WfSceneGlobals *g,WfContinueMenu *menu,WfTutorial *a,WfInput *input){return wf_scene_full_to_menu(g,menu,a,input,18,261,512);}
