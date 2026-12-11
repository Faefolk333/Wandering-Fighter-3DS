#include "wf_area1.h"
/* Compile the shared engine with AREA1's original program, not a second fork
 * of event behavior. Larger scenes still need runtime program loading. */
#define WF_SCENE_SCRIPT_DATA "area1_script_data.h"
#define WF_SCENE_INDEX 4
#define WF_SCENE_WIDTH 1352
#define WF_SCENE_HEIGHT 800
#define WF_SCENE_INITIAL_COUNT 196
#define WF_SCENE_GROUP_COUNT 20
#define WF_SCENE_LEGACY_CONTACTS 0
#define wf_tutorial_enter wf_area1_enter
#define wf_tutorial_free wf_area1_free
#define wf_tutorial_step wf_area1_step
#define wf_tutorial_gameplay_step wf_area1_gameplay_step
#define wf_tutorial_tick wf_area1_tick
#define wf_tutorial_interaction_tick wf_area1_interaction_tick
#define wf_tutorial_view_tick wf_area1_view_tick
#define wf_tutorial_combat_tick wf_area1_combat_tick
#define wf_tutorial_full_tick wf_area1_full_tick
#define wf_tutorial_play_tick wf_area1_play_tick
#define wf_tutorial_full_camera wf_area1_full_camera
#define wf_tutorial_camera wf_area1_camera
#define wf_tutorial_display_bounds wf_area1_display_bounds
#include "wf_tutorial.c"
bool wf_area1_from_map(WfArea1 *area,WfSceneGlobals *globals,WfMap *map,WfInput *input,const char *path){
    if(!area||!globals||!map||!input||input->direction>8||!map->loaded||map->vm.entities!=map->entities||map->pending_frame_index!=4||map->pending_frame_handle!=5)return false;
    WfSceneGlobals *next=malloc(sizeof(*next));WfArea1 *fresh=calloc(1,sizeof(*fresh));if(!next||!fresh){free(next);free(fresh);return false;}*next=*globals;
    bool ok=wf_scene_globals_capture(next,&map->vm)&&wf_area1_enter(fresh,path,next,input,map->music_handle);
    if(ok){wf_area1_free(area);*area=*fresh;*globals=*next;map->loaded=false;wf_input_clear_edges(input);}
    else wf_area1_free(fresh);
    free(next);free(fresh);return ok;
}
