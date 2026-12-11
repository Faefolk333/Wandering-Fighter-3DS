#include "wf_area4.h"
#define WF_SCENE_SCRIPT_DATA "area4b_script_data.h"
#define WF_SCENE_INDEX 9
#define WF_SCENE_WIDTH 1280
#define WF_SCENE_HEIGHT 800
#define WF_SCENE_INITIAL_COUNT 257
#define WF_SCENE_GROUP_COUNT 22
#define WF_SCENE_LEGACY_CONTACTS 0
#define WF_SCENE_CAPACITY 512
#define wf_tutorial_enter wf_area4b_enter
#define wf_tutorial_free wf_area4b_free
#define wf_tutorial_step wf_area4b_step
#define wf_tutorial_gameplay_step wf_area4b_gameplay_step
#define wf_tutorial_tick wf_area4b_tick
#define wf_tutorial_interaction_tick wf_area4b_interaction_tick
#define wf_tutorial_view_tick wf_area4b_view_tick
#define wf_tutorial_combat_tick wf_area4b_combat_tick
#define wf_tutorial_full_tick wf_area4b_full_tick
#define wf_tutorial_play_tick wf_area4b_play_tick
#define wf_tutorial_full_camera wf_area4b_full_camera
#define wf_tutorial_camera wf_area4b_camera
#define wf_tutorial_display_bounds wf_area4b_display_bounds
#include "wf_tutorial.c"
bool wf_area4b_from_area4a(WfTutorial *area,WfSceneGlobals *globals,WfTutorial *previous,WfInput *input,const char *path){
    if(!area||!globals||!previous||!input||input->direction>8||!previous->full||!previous->scene.loaded||previous->scene.scene!=8||!previous->scene.vm.entities||previous->scene.vm.count<270||previous->scene.vm.count>512||previous->scene.vm.capacity!=512||previous->pending_frame_index!=9||previous->pending_frame_handle!=11)return false;
    WfSceneGlobals *next=malloc(sizeof(*next));WfTutorial *fresh=calloc(1,sizeof(*fresh));if(!next||!fresh){free(next);free(fresh);return false;}*next=*globals;
    bool ok=wf_scene_globals_capture_coherent_extended(next,&previous->scene.vm)&&wf_area4b_enter(fresh,path,next,input,previous->music_handle);
    if(ok){if(area!=previous)wf_area4a_free(previous);wf_area4b_free(area);*area=*fresh;*globals=*next;wf_input_clear_edges(input);}
    else wf_area4b_free(fresh);
    free(next);free(fresh);return ok;
}
