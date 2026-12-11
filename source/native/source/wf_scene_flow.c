#include "wf_scene_flow.h"
#include "wf_area2a.h"
#include <stdlib.h>
#include <string.h>
typedef struct {int object,index;double value;bool counter;} RestartAction;
#include "scene_flow_data.h"
bool wf_scene_boot_area1(WfSceneGlobals *globals,WfVm *vm){
    if(!globals||!vm||!vm->entities||vm->count>vm->capacity||vm->capacity>WF_VM_MAX_ENTITIES)return false;
    WfSceneGlobals *next=calloc(1,sizeof(*next));if(!next)return false;
    WfVmEntity *entities=calloc(WF_VM_MAX_ENTITIES,sizeof(*entities));if(!entities){free(next);return false;}
    memcpy(entities,vm->entities,vm->count*sizeof(*entities));WfVm projected=*vm;projected.entities=entities;
    bool ok=wf_scene_globals_capture(next,vm);
    WfVm association={.entities=(WfVmEntity *)area1_association,.count=2,.capacity=2};
    if(ok)ok=wf_scene_globals_capture(next,&association);
    if(ok)ok=wf_scene_globals_restore(next,&projected);
    if(ok){*globals=*next;memcpy(vm->entities,entities,vm->count*sizeof(*entities));}
    free(entities);free(next);return ok;
}
bool wf_scene_death_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,const WfMovementGame *game,const WfPlayerDeath *death,WfInput *input){
    if(!globals||!menu||!game||!death||!input||death->pending_frame_handle!=28)return false;
    WfSceneGlobals *next=malloc(sizeof(*next));WfContinueMenu *fresh=calloc(1,sizeof(*fresh));if(!next||!fresh){free(next);free(fresh);return false;}*next=*globals;
    bool ok=wf_scene_globals_capture(next,&game->vm)&&wf_continue_menu_enter(fresh,28,&game->vm,input)&&wf_scene_globals_restore(next,&fresh->vm);
    if(ok){*globals=*next;*menu=*fresh;menu->vm.entities=menu->entities;wf_input_clear_edges(input);}
    free(next);free(fresh);return ok;
}
bool wf_scene_menu_to_map(WfSceneGlobals *globals,WfMap *map,WfContinueMenu *menu,WfInput *input,int music){
    if(!globals||!map||!menu||!input||input->direction>8||!menu->loaded||menu->vm.entities!=menu->entities||menu->pending_frame_index!=3||menu->pending_frame_handle!=4)return false;
    WfSceneGlobals *next=malloc(sizeof(*next));WfMap *fresh=calloc(1,sizeof(*fresh));if(!next||!fresh){free(next);free(fresh);return false;}*next=*globals;
    bool ok=wf_scene_globals_capture(next,&menu->vm)&&wf_map_enter(fresh,4,next,input,music);
    if(ok){*globals=*next;*map=*fresh;map->vm.entities=map->entities;menu->loaded=false;wf_input_clear_edges(input);}
    free(next);free(fresh);return ok;
}
static bool restart(WfSceneGlobals *globals,WfVm *vm){
    WfVmEntity location=area1_association[0];WfVm cursor={.entities=&location,.count=1,.capacity=1};
    if(!wf_scene_globals_restore(globals,&cursor))return false;
    for(size_t n=0;n<sizeof(restart_actions)/sizeof(restart_actions[0]);n++){
        const RestartAction *a=restart_actions+n;bool found=false;
        if(a->object==0)location.values[a->index]=a->value;
        for(size_t i=0;i<vm->count;i++)if(vm->entities[i].alive&&vm->entities[i].object==a->object){
            if(found)return false;
            found=true;if(a->counter)vm->entities[i].counter=a->value;else vm->entities[i].values[a->index]=a->value;
        }
        if(!found&&a->object!=0)return false;
    }
    return wf_scene_globals_capture(globals,&cursor)&&wf_scene_globals_capture(globals,vm);
}
bool wf_scene_menu_to_frontend(WfSceneGlobals *globals,WfFrontEnd *front,WfContinueMenu *menu,WfInput *input,int music){
    if(!globals||!front||!menu||!input||input->direction>8||!menu->loaded||menu->vm.entities!=menu->entities||menu->pending_frame_handle!=0||menu->pending_frame_index!=0)return false;
    WfSceneGlobals *next=malloc(sizeof(*next));WfFrontEnd *fresh=calloc(1,sizeof(*fresh));if(!next||!fresh){free(next);free(fresh);return false;}*next=*globals;
    bool ok=wf_scene_globals_capture(next,&menu->vm)&&wf_frontend_enter(fresh,0,next,input,music);
    if(ok){*globals=*next;*front=*fresh;front->vm.entities=front->entities;menu->loaded=false;wf_input_clear_edges(input);}
    free(next);free(fresh);return ok;
}
bool wf_scene_frontend_next(WfSceneGlobals *globals,WfFrontEnd *front,WfInput *input){
    int index;if(!globals||!front||!front->loaded||front->vm.entities!=front->entities||!input||input->direction>8||!wf_scene_resolve_handle(front->pending_frame_handle,&index)||index!=front->pending_frame_index)return false;
    WfSceneGlobals *next=malloc(sizeof(*next));WfFrontEnd *fresh=calloc(1,sizeof(*fresh));if(!next||!fresh){free(next);free(fresh);return false;}*next=*globals;
    bool ok=wf_scene_globals_capture(next,&front->vm)&&wf_frontend_enter(fresh,front->pending_frame_handle,next,input,front->music_handle);
    if(ok){*globals=*next;*front=*fresh;front->vm.entities=front->entities;wf_input_clear_edges(input);}
    free(next);free(fresh);return ok;
}
bool wf_scene_frontend_to_map(WfSceneGlobals *globals,WfMap *map,WfFrontEnd *front,WfInput *input){
    if(!globals||!map||!front||!input||input->direction>8||!front->loaded||(front->scene!=34&&front->scene!=2)||front->vm.entities!=front->entities||front->pending_frame_handle!=4||front->pending_frame_index!=3)return false;
    WfSceneGlobals *next=malloc(sizeof(*next));WfMap *fresh=calloc(1,sizeof(*fresh));if(!next||!fresh){free(next);free(fresh);return false;}*next=*globals;
    bool ok=wf_scene_globals_capture(next,&front->vm)&&wf_map_enter(fresh,4,next,input,front->music_handle);
    if(ok){*globals=*next;*map=*fresh;map->vm.entities=map->entities;front->loaded=false;wf_input_clear_edges(input);}
    free(next);free(fresh);return ok;
}
bool wf_scene_frontend_to_tutorial(WfSceneGlobals *globals,WfTutorial *tutorial,WfFrontEnd *front,WfInput *input,const char *path){
    if(!globals||!tutorial||!front||!input||input->direction>8||!front->loaded||front->scene!=29||front->vm.entities!=front->entities||front->pending_frame_handle!=10||front->pending_frame_index!=28)return false;
    WfSceneGlobals *next=malloc(sizeof(*next));WfTutorial *fresh=calloc(1,sizeof(*fresh));if(!next||!fresh){free(next);free(fresh);return false;}*next=*globals;
    bool ok=wf_scene_globals_capture(next,&front->vm)&&wf_tutorial_enter(fresh,path,next,input,front->music_handle);
    if(ok){wf_tutorial_free(tutorial);*tutorial=*fresh;*globals=*next;front->loaded=false;wf_input_clear_edges(input);}
    else wf_tutorial_free(fresh);
    free(next);free(fresh);return ok;
}
bool wf_scene_tutorial_to_frontend(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *tutorial,WfInput *input){
    if(!globals||!front||!tutorial||!input||input->direction>8||!tutorial->scene.loaded||tutorial->scene.scene!=28||tutorial->pending_frame_handle!=34||tutorial->pending_frame_index!=34)return false;
    WfSceneGlobals *next=malloc(sizeof(*next));WfFrontEnd *fresh=calloc(1,sizeof(*fresh));if(!next||!fresh){free(next);free(fresh);return false;}*next=*globals;
    bool ok=(tutorial->full?wf_scene_globals_capture_coherent_large(next,&tutorial->scene.vm):wf_scene_globals_capture_large(next,&tutorial->scene.vm))&&wf_frontend_enter(fresh,34,next,input,tutorial->music_handle);
    if(ok){*globals=*next;*front=*fresh;front->vm.entities=front->entities;tutorial->scene.loaded=false;wf_input_clear_edges(input);}
    free(next);free(fresh);return ok;
}
bool wf_scene_full_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,WfTutorial *tutorial,WfInput *input,int scene,size_t initial,size_t capacity){
    if(!globals||!menu||!tutorial||!input||input->direction>8||!tutorial->full||!tutorial->scene.loaded||tutorial->scene.scene!=scene||!tutorial->scene.vm.entities||tutorial->scene.vm.count<initial||tutorial->scene.vm.count>capacity||tutorial->scene.vm.capacity!=capacity||tutorial->pending_frame_handle!=28||tutorial->pending_frame_index!=1)return false;
    WfSceneGlobals *next=malloc(sizeof(*next));WfContinueMenu *fresh=calloc(1,sizeof(*fresh));if(!next||!fresh){free(next);free(fresh);return false;}*next=*globals;
    /* Enter from original menu defaults, then restore the complete named
     * store. A256-slot scene must not be truncated to the old64-slot adapter. */
    WfVmEntity unused={0};WfVm empty={.entities=&unused};
    bool ok=wf_scene_globals_capture_coherent_extended(next,&tutorial->scene.vm)&&wf_continue_menu_enter(fresh,28,&empty,input)&&wf_scene_globals_restore(next,&fresh->vm);
    if(ok){*globals=*next;*menu=*fresh;menu->vm.entities=menu->entities;tutorial->scene.loaded=false;wf_input_clear_edges(input);}
    free(next);free(fresh);return ok;
}
bool wf_scene_tutorial_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,WfTutorial *tutorial,WfInput *input){return wf_scene_full_to_menu(globals,menu,tutorial,input,28,189,256);}
bool wf_scene_area1_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,WfTutorial *area,WfInput *input){return wf_scene_full_to_menu(globals,menu,area,input,4,196,256);}
bool wf_scene_area2a_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,WfTutorial *area,WfInput *input){return wf_scene_full_to_menu(globals,menu,area,input,5,238,WF_AREA2A_CAPACITY);}
bool wf_scene_area2b_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,WfTutorial *area,WfInput *input){return wf_scene_full_to_menu(globals,menu,area,input,6,245,512);}
bool wf_scene_area3_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,WfTutorial *area,WfInput *input){return wf_scene_full_to_menu(globals,menu,area,input,7,225,512);}
bool wf_scene_full_to_title(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input,int scene,size_t initial,size_t capacity){
    if(!globals||!front||!area||!input||input->direction>8||!area->full||!area->scene.loaded||area->scene.scene!=scene||!area->scene.vm.entities||area->scene.vm.count<initial||area->scene.vm.count>capacity||area->scene.vm.capacity!=capacity||area->pending_frame_handle!=1||area->pending_frame_index!=29)return false;
    WfSceneGlobals *next=malloc(sizeof(*next));WfFrontEnd *fresh=calloc(1,sizeof(*fresh));if(!next||!fresh){free(next);free(fresh);return false;}*next=*globals;
    bool ok=wf_scene_globals_capture_coherent_extended(next,&area->scene.vm)&&wf_frontend_enter(fresh,1,next,input,area->music_handle);
    if(ok){*globals=*next;*front=*fresh;front->vm.entities=front->entities;area->scene.loaded=false;wf_input_clear_edges(input);}
    free(next);free(fresh);return ok;
}
bool wf_scene_full_to_between(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input,int scene,size_t initial,size_t capacity){
    if(!globals||!front||!area||!input||input->direction>8||!area->full||!area->scene.loaded||area->scene.scene!=scene||!area->scene.vm.entities||area->scene.vm.count<initial||area->scene.vm.count>capacity||area->scene.vm.capacity!=capacity||area->pending_frame_handle!=2||area->pending_frame_index!=2)return false;
    WfSceneGlobals *next=malloc(sizeof(*next));WfFrontEnd *fresh=calloc(1,sizeof(*fresh));if(!next||!fresh){free(next);free(fresh);return false;}*next=*globals;
    bool ok=wf_scene_globals_capture_coherent_extended(next,&area->scene.vm)&&wf_frontend_enter(fresh,2,next,input,area->music_handle);
    if(ok){*globals=*next;*front=*fresh;front->vm.entities=front->entities;area->scene.loaded=false;wf_input_clear_edges(input);}
    free(next);free(fresh);return ok;
}
bool wf_scene_area1_to_between(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input){return wf_scene_full_to_between(globals,front,area,input,4,196,256);}
bool wf_scene_area12_to_ending(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input){
    if(!globals||!front||!area||!input||input->direction>8||!area->full||!area->scene.loaded||area->scene.scene!=27||!area->scene.vm.entities||area->scene.vm.count<380||area->scene.vm.count>512||area->scene.vm.capacity!=512||area->pending_frame_handle!=31||area->pending_frame_index!=31)return false;
    WfSceneGlobals *next=malloc(sizeof(*next));WfFrontEnd *fresh=calloc(1,sizeof(*fresh));if(!next||!fresh){free(next);free(fresh);return false;}*next=*globals;
    bool ok=wf_scene_globals_capture_coherent_extended(next,&area->scene.vm)&&wf_frontend_enter(fresh,31,next,input,area->music_handle);
    if(ok){*globals=*next;*front=*fresh;front->vm.entities=front->entities;area->scene.loaded=false;wf_input_clear_edges(input);}
    free(next);free(fresh);return ok;
}
bool wf_scene_area2b_to_between(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input){return wf_scene_full_to_between(globals,front,area,input,6,245,512);}
bool wf_scene_area3_to_between(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input){return wf_scene_full_to_between(globals,front,area,input,7,225,512);}
bool wf_scene_map_to_area1(WfSceneGlobals *globals,WfMovementGame *game,WfBody *body,WfGrassEncounter *encounter,WfMap *map,WfInput *input,const char *path){
    if(!globals||!game||!body||!encounter||!map||!input||input->direction>8||!map->loaded||map->vm.entities!=map->entities||map->pending_frame_index!=4||map->pending_frame_handle!=5)return false;
    WfSceneGlobals *next=malloc(sizeof(*next));WfMovementGame *fresh=calloc(1,sizeof(*fresh));WfBody *pose=malloc(sizeof(*pose));WfGrassEncounter *context=calloc(1,sizeof(*context));
    if(!next||!fresh||!pose||!context){free(next);free(fresh);free(pose);free(context);return false;}*next=*globals;fresh->hero=fresh->mode=-1;wf_body_init(pose);
    bool ok=wf_scene_globals_capture(next,&map->vm)&&wf_movement_load(fresh,path)&&wf_scene_globals_restore(next,&fresh->vm)&&restart(next,&fresh->vm)
        &&wf_body_prime(pose)&&wf_grass_init(&context->grass,&fresh->vm)&&wf_gold_init(&context->gold,&fresh->vm)&&wf_gold_playfield(&context->gold,1352,800)
        &&wf_player_hurt_init(&context->hurt,&fresh->vm)&&wf_revival_init(&context->revival,&fresh->vm)&&wf_player_death_init(&context->player_death,&fresh->vm);
    if(ok){wf_movement_free(game);*game=*fresh;*body=*pose;*encounter=*context;*globals=*next;map->loaded=false;wf_input_clear_edges(input);}
    else wf_movement_free(fresh);
    free(next);free(fresh);free(pose);free(context);return ok;
}
bool wf_scene_area2a_to_title(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input){return wf_scene_full_to_title(globals,front,area,input,5,238,WF_AREA2A_CAPACITY);}
bool wf_scene_area4a_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,WfTutorial *area,WfInput *input){return wf_scene_full_to_menu(globals,menu,area,input,8,270,512);}
bool wf_scene_area4a_to_title(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input){return wf_scene_full_to_title(globals,front,area,input,8,270,512);}
bool wf_scene_area4b_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,WfTutorial *area,WfInput *input){return wf_scene_full_to_menu(globals,menu,area,input,9,257,512);}
bool wf_scene_area4b_to_title(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input){return wf_scene_full_to_title(globals,front,area,input,9,257,512);}
bool wf_scene_area4c_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,WfTutorial *area,WfInput *input){return wf_scene_full_to_menu(globals,menu,area,input,10,267,512);}
bool wf_scene_area4c_to_between(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input){return wf_scene_full_to_between(globals,front,area,input,10,267,512);}

