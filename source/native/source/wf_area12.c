#include "wf_stage_batch.h"
#define WF_SCENE_SCRIPT_DATA "area12_script_data.h"
#define WF_SCENE_INDEX 27
#define WF_SCENE_WIDTH 2600
#define WF_SCENE_HEIGHT 1800
#define WF_SCENE_INITIAL_COUNT 380
#define WF_SCENE_GROUP_COUNT 37
#define WF_SCENE_LEGACY_CONTACTS 0
#define WF_SCENE_CAPACITY 512
#define wf_tutorial_enter wf_area12_enter
#define wf_tutorial_free wf_area12_free
#define wf_tutorial_step wf_area12_step
#define wf_tutorial_gameplay_step wf_area12_gameplay_step
#define wf_tutorial_tick wf_area12_tick
#define wf_tutorial_interaction_tick wf_area12_interaction_tick
#define wf_tutorial_view_tick wf_area12_view_tick
#define wf_tutorial_combat_tick wf_area12_combat_tick
#define wf_tutorial_full_tick wf_area12_full_tick
#define wf_tutorial_play_tick wf_area12_play_tick
#define wf_tutorial_full_camera wf_area12_full_camera
#define wf_tutorial_camera wf_area12_camera
#define wf_tutorial_display_bounds wf_area12_display_bounds
#include "wf_tutorial.c"
bool wf_area12_to_menu(WfSceneGlobals *g,WfContinueMenu *menu,WfTutorial *a,WfInput *input){return wf_scene_full_to_menu(g,menu,a,input,27,380,512);}
