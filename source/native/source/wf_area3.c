#include "wf_area3.h"
#define WF_SCENE_SCRIPT_DATA "area3_script_data.h"
#define WF_SCENE_INDEX 7
#define WF_SCENE_WIDTH 1800
#define WF_SCENE_HEIGHT 800
#define WF_SCENE_INITIAL_COUNT 225
#define WF_SCENE_GROUP_COUNT 24
#define WF_SCENE_LEGACY_CONTACTS 0
#define WF_SCENE_CAPACITY 512
#define wf_tutorial_enter wf_area3_enter
#define wf_tutorial_free wf_area3_free
#define wf_tutorial_step wf_area3_step
#define wf_tutorial_gameplay_step wf_area3_gameplay_step
#define wf_tutorial_tick wf_area3_tick
#define wf_tutorial_interaction_tick wf_area3_interaction_tick
#define wf_tutorial_view_tick wf_area3_view_tick
#define wf_tutorial_combat_tick wf_area3_combat_tick
#define wf_tutorial_full_tick wf_area3_full_tick
#define wf_tutorial_play_tick wf_area3_play_tick
#define wf_tutorial_full_camera wf_area3_full_camera
#define wf_tutorial_camera wf_area3_camera
#define wf_tutorial_display_bounds wf_area3_display_bounds
#include "wf_tutorial.c"
bool wf_area3_from_map(WfArea3 *area,WfSceneGlobals *globals,WfMap *map,WfInput *input,const char *path){
    if(!area||!globals||!map||!input||input->direction>8||!map->loaded||map->vm.entities!=map->entities||map->pending_frame_index!=7||map->pending_frame_handle!=20)return false;
    WfSceneGlobals *next=malloc(sizeof(*next));WfArea3 *fresh=calloc(1,sizeof(*fresh));if(!next||!fresh){free(next);free(fresh);return false;}*next=*globals;
    bool ok=wf_scene_globals_capture(next,&map->vm)&&wf_area3_enter(fresh,path,next,input,map->music_handle);
    if(ok){wf_area3_free(area);*area=*fresh;*globals=*next;map->loaded=false;wf_input_clear_edges(input);}else wf_area3_free(fresh);
    free(next);free(fresh);return ok;
}
