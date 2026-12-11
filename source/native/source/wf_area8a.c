#include "wf_stage_batch.h"
#define WF_SCENE_SCRIPT_DATA "area8a_script_data.h"
#define WF_SCENE_INDEX 16
#define WF_SCENE_WIDTH 1600
#define WF_SCENE_HEIGHT 1600
#define WF_SCENE_INITIAL_COUNT 272
#define WF_SCENE_GROUP_COUNT 24
#define WF_SCENE_LEGACY_CONTACTS 0
#define WF_SCENE_CAPACITY 512
#define wf_tutorial_enter wf_area8a_enter
#define wf_tutorial_free wf_area8a_free
#define wf_tutorial_step wf_area8a_step
#define wf_tutorial_gameplay_step wf_area8a_gameplay_step
#define wf_tutorial_tick wf_area8a_tick
#define wf_tutorial_interaction_tick wf_area8a_interaction_tick
#define wf_tutorial_view_tick wf_area8a_view_tick
#define wf_tutorial_combat_tick wf_area8a_combat_tick
#define wf_tutorial_full_tick wf_area8a_full_tick
#define wf_tutorial_play_tick wf_area8a_play_tick
#define wf_tutorial_full_camera wf_area8a_full_camera
#define wf_tutorial_camera wf_area8a_camera
#define wf_tutorial_display_bounds wf_area8a_display_bounds
#include "wf_tutorial.c"
bool wf_area8a_to_menu(WfSceneGlobals *g,WfContinueMenu *menu,WfTutorial *a,WfInput *input){return wf_scene_full_to_menu(g,menu,a,input,16,272,512);}
