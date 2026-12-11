#include "wf_area2b.h"
#define WF_SCENE_SCRIPT_DATA "area2b_script_data.h"
#define WF_SCENE_INDEX 6
#define WF_SCENE_WIDTH 1800
#define WF_SCENE_HEIGHT 800
#define WF_SCENE_INITIAL_COUNT 245
#define WF_SCENE_GROUP_COUNT 23
#define WF_SCENE_LEGACY_CONTACTS 0
#define WF_SCENE_CAPACITY 512
#define wf_tutorial_enter wf_area2b_enter
#define wf_tutorial_free wf_area2b_free
#define wf_tutorial_step wf_area2b_step
#define wf_tutorial_gameplay_step wf_area2b_gameplay_step
#define wf_tutorial_tick wf_area2b_tick
#define wf_tutorial_interaction_tick wf_area2b_interaction_tick
#define wf_tutorial_view_tick wf_area2b_view_tick
#define wf_tutorial_combat_tick wf_area2b_combat_tick
#define wf_tutorial_full_tick wf_area2b_full_tick
#define wf_tutorial_play_tick wf_area2b_play_tick
#define wf_tutorial_full_camera wf_area2b_full_camera
#define wf_tutorial_camera wf_area2b_camera
#define wf_tutorial_display_bounds wf_area2b_display_bounds
#include "wf_tutorial.c"
bool wf_area2b_from_area2a(WfArea2B *area,WfSceneGlobals *globals,WfArea2A *previous,WfInput *input,const char *path){
    if(!area||!globals||!previous||!input||input->direction>8||!previous->full||!previous->scene.loaded||previous->scene.scene!=5||previous->scene.vm.count<238||previous->scene.vm.count>WF_AREA2A_CAPACITY||previous->scene.vm.capacity!=WF_AREA2A_CAPACITY||previous->pending_frame_index!=6||previous->pending_frame_handle!=26)return false;
    WfSceneGlobals *next=malloc(sizeof(*next));WfArea2B *fresh=calloc(1,sizeof(*fresh));if(!next||!fresh){free(next);free(fresh);return false;}*next=*globals;
    bool ok=wf_scene_globals_capture_coherent_extended(next,&previous->scene.vm)&&wf_area2b_enter(fresh,path,next,input,previous->music_handle);
    if(ok){if(area!=previous)wf_area2a_free(previous);wf_area2b_free(area);*area=*fresh;*globals=*next;wf_input_clear_edges(input);}
    else wf_area2b_free(fresh);
    free(next);free(fresh);return ok;
}
