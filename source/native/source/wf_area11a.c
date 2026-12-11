#include "wf_stage_batch.h"
#define WF_SCENE_SCRIPT_DATA "area11a_script_data.h"
#define WF_SCENE_INDEX 24
#define WF_SCENE_WIDTH 2500
#define WF_SCENE_HEIGHT 800
#define WF_SCENE_INITIAL_COUNT 241
#define WF_SCENE_GROUP_COUNT 21
#define WF_SCENE_LEGACY_CONTACTS 0
#define WF_SCENE_CAPACITY 512
#define wf_tutorial_enter wf_area11a_enter
#define wf_tutorial_free wf_area11a_free
#define wf_tutorial_step wf_area11a_step
#define wf_tutorial_gameplay_step wf_area11a_gameplay_step
#define wf_tutorial_tick wf_area11a_tick
#define wf_tutorial_interaction_tick wf_area11a_interaction_tick
#define wf_tutorial_view_tick wf_area11a_view_tick
#define wf_tutorial_combat_tick wf_area11a_combat_tick
#define wf_tutorial_full_tick wf_area11a_full_tick
#define wf_tutorial_play_tick wf_area11a_play_tick
#define wf_tutorial_full_camera wf_area11a_full_camera
#define wf_tutorial_camera wf_area11a_camera
#define wf_tutorial_display_bounds wf_area11a_display_bounds
#include "wf_tutorial.c"
bool wf_area11a_to_menu(WfSceneGlobals *g,WfContinueMenu *menu,WfTutorial *a,WfInput *input){return wf_scene_full_to_menu(g,menu,a,input,24,241,512);}
