#ifdef WF_HOST_TEST
#include "../tests/host_3ds.h"
#else
#include <3ds.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#include "assets.h"
#include "physics.h"
#include "wf_viewport.h"
#include "wf_presentation.h"
#include "wf_input.h"
#include "wf_movement_game.h"
#include "wf_body.h"
#include "wf_combat.h"
#include "wf_grass.h"
#include "wf_grass_death.h"
#include "wf_grass_encounter.h"
#include "wf_continue_menu.h"
#include "wf_scene_flow.h"
#include "wf_tutorial_display.h"
#include "wf_area1.h"
#include "wf_area2a.h"
#include "wf_area2b.h"
#include "wf_area3.h"
#include "wf_area4.h"
#include "wf_stage_batch.h"
#include "wf_persistence.h"
#include "wf_audio_device.h"
#include "wf_pixels.h"
#include "wf_resume.h"
#include "wf_bottom_ui.h"
#ifndef WF_HOST_TEST
#include "wf_platform.h"
#endif
#ifdef WF_HOST_TEST
static bool packed_graphics;
#else
static bool packed_graphics=true;
#endif

/* Called exactly once after a successful tick, before handoff can free its VM.
 * Never reconstruct event order from final stop/music metadata. Old diagnostic
 * slices have only samples; the shipped source-flow contexts use the journal. */
static inline bool application_audio_commit(WfAudioDevice *device,WfVm *vm,bool legacy){
    if(!vm)return false;
    if(!device){vm->audio.count=0;return true;}
    if(legacy){
        WfAudioCommands commands={0};if(vm->sample_count>32)return false;
        for(size_t i=0;i<vm->sample_count;i++)if(!wf_audio_command(&commands,WF_AUDIO_SAMPLE,vm->samples[i],vm->sample_flags[i],1))return false;
        return wf_audio_device_submit(device,&commands);
    }
    bool ok=wf_audio_device_submit(device,&vm->audio);if(ok)vm->audio.count=0;return ok;
}
static inline void application_audio_service(WfAudioDevice **device,WfSoundResult *status){
    if(*device&&!wf_audio_device_pump(*device)){*status=WF_SOUND_OUTPUT_ERROR;wf_audio_device_close(*device);*device=NULL;}
}

/* One explicit registry ties each loaded source scene to its own full program,
 * renderer/art size and death handoff. Unknown scenes have no fallback. */
typedef struct {
    int scene;
    bool (*tick)(WfTutorial *,WfSceneGlobals *,const WfInput *);
    size_t (*bytes)(void);
    bool (*render)(const WfTutorial *,const uint8_t *,size_t,uint8_t *,size_t);
    bool (*menu)(WfSceneGlobals *,WfContinueMenu *,WfTutorial *,WfInput *);
} FullProfile;
static const FullProfile full_profiles[]={
    {28,wf_tutorial_play_tick,wf_tutorial_display_bytes,wf_tutorial_render,wf_scene_tutorial_to_menu},
    {4,wf_area1_play_tick,wf_area1_display_bytes,wf_area1_render,wf_scene_area1_to_menu},
    {5,wf_area2a_play_tick,wf_area2a_display_bytes,wf_area2a_render,wf_scene_area2a_to_menu},
    {6,wf_area2b_play_tick,wf_area2b_display_bytes,wf_area2b_render,wf_scene_area2b_to_menu},
    {7,wf_area3_play_tick,wf_area3_display_bytes,wf_area3_render,wf_scene_area3_to_menu},
    {8,wf_area4a_play_tick,wf_area4a_display_bytes,wf_area4a_render,wf_scene_area4a_to_menu},
    {9,wf_area4b_play_tick,wf_area4b_display_bytes,wf_area4b_render,wf_scene_area4b_to_menu},
    {10,wf_area4c_play_tick,wf_area4c_display_bytes,wf_area4c_render,wf_scene_area4c_to_menu},
#include "stage_batch_profiles.h"
};
static const FullProfile *full_profile(int scene){for(size_t i=0;i<sizeof(full_profiles)/sizeof(full_profiles[0]);i++)if(full_profiles[i].scene==scene)return full_profiles+i;return NULL;}

static unsigned char *world,*sky,*hero;
static unsigned char *body_pixels;
static const WfBody *render_body;
static const WfPlayerHurt *render_hurt;
/* Explicit live grass slice; other enemy families are still baked scenery. */
static const WfGrass *render_grass;
static const WfVm *render_grass_vm;
static unsigned char *grass_pixels;
static const WfGrassDeaths *render_deaths;
static const WfVm *render_deaths_vm;
static unsigned char *death_pixels;
static unsigned char *gold_pixels;
static const WfGold *render_gold;
static const WfVm *render_gold_vm;
static unsigned char *revival_pixels;
static const WfRevival *render_revival;
static const WfVm *render_revival_vm;
static unsigned char *player_death_pixels;
static const WfPlayerDeath *render_player_death;
static const WfVm *render_player_death_vm;
static unsigned char *continue_menu_pixels;
static const WfContinueMenu *render_menu;
static unsigned char *map_pixels;
static const WfMap *render_map;
static unsigned char *frontend_pixels;
static const WfFrontEnd *render_frontend;
static unsigned char *tutorial_pixels;
static const WfTutorial *render_tutorial;
static bool render_failed;
static inline bool continue_menu_from_death(WfContinueMenu *menu,const WfMovementGame *game,const WfPlayerDeath *death,WfInput *input){
    if(!menu||!game||!death||!input||death->pending_frame_handle<0||!wf_continue_menu_enter(menu,death->pending_frame_handle,&game->vm,input))return false;
    wf_input_clear_edges(input);return true;
}
static inline bool scene_step(WfMovementGame *game,WfBody *body,WfGrassEncounter *encounter,WfContinueMenu *menu,const WfInput *input,int direction,int vertical,const WfSaveStore *checkpoint);
static inline bool grass_phase(WfMovementGame *game,const WfBody *body,void *context){
    return wf_grass_encounter_step(game,body,(WfGrassEncounter *)context);
}
static inline bool scene_step(WfMovementGame *game,WfBody *body,WfGrassEncounter *encounter,WfContinueMenu *menu,const WfInput *input,int direction,int vertical,const WfSaveStore *checkpoint){
    if(menu&&menu->loaded)return wf_continue_menu_step(menu,input,checkpoint);
    return wf_combat_step_with_phase(game,body,direction,vertical,wf_input_pressed(input,1,1),wf_input_pressed(input,1,2),wf_input_pressed(input,1,3),(input->held&1)!=0,(input->held&2)!=0,(input->held&4)!=0,grass_phase,encounter);
}
static inline bool active_scene_step(WfMovementGame *game,WfBody *body,WfGrassEncounter *encounter,WfContinueMenu *menu,WfMap *map,const WfInput *input,int direction,int vertical,const WfSaveStore *checkpoint){
    if(map&&map->loaded)return wf_map_step(map,input);
    return scene_step(game,body,encounter,menu,input,direction,vertical,checkpoint);
}
static inline bool application_scene_step(WfMovementGame *game,WfBody *body,WfGrassEncounter *encounter,WfContinueMenu *menu,WfMap *map,WfFrontEnd *front,WfSceneGlobals *globals,const WfInput *input,int direction,int vertical,WfSaveStore *checkpoint){
    if(front&&front->loaded)return wf_frontend_step(front,globals,input,checkpoint);
    return active_scene_step(game,body,encounter,menu,map,input,direction,vertical,checkpoint);
}
/* 3DS logical buttons drive both original input modes. Pressed edges are
 * latched by the polling adapter, never reconstructed from held A/B/Y/X.
 * On the first scene tick, held directions do not become fresh key presses. */
static inline bool tutorial_console_step(WfTutorial *t,WfSceneGlobals *globals,const WfInput *input,int x,int y){
    if(!t||!input||x<-1||x>1||y<-1||y>1||input->direction>8)return false;
    const FullProfile *profile=full_profile(t->scene.scene);if(!profile)return false;
    bool area=t->scene.scene!=28;WfInput mapped=*input;
    if(t->pending_frame_index>=0||t->ended)return profile->tick(t,globals,area?&mapped:input);
    uint32_t old_keys[8],old_pressed[8];memcpy(old_keys,t->scene.vm.keys,sizeof(old_keys));memcpy(old_pressed,t->scene.vm.pressed_keys,sizeof(old_pressed));
    memset(t->scene.vm.keys,0,sizeof(old_keys));memset(t->scene.vm.pressed_keys,0,sizeof(old_pressed));
    /* Source joystick1 and Shift set jump(alt21), joystick2 and Ctrl attack
     * (alt22). Physical A/B already produce those1/2 bits: do not swap again. */
    const int tutorial_buttons[4]={96,17,16,13},area_buttons[4]={16,17,13,8};const int *buttons=area?area_buttons:tutorial_buttons;
    if(input->attached){
        for(int b=0;b<4;b++){int k=buttons[b];if(input->held&(1u<<b))t->scene.vm.keys[k/32]|=UINT32_C(1)<<(k%32);if(input->pressed&(1u<<b))t->scene.vm.pressed_keys[k/32]|=UINT32_C(1)<<(k%32);}
        int arrows[2]={x>0?39:x<0?37:-1,y>0?38:y<0?40:-1};
        for(int a=0;a<2;a++)if(arrows[a]>=0){int k=arrows[a];uint32_t bit=UINT32_C(1)<<(k%32);t->scene.vm.keys[k/32]|=bit;if(t->scene.vm.time_ms&&!(old_keys[k/32]&bit))t->scene.vm.pressed_keys[k/32]|=bit;}
    }
    bool ok=profile->tick(t,globals,area?&mapped:input);
    if(!ok){memcpy(t->scene.vm.keys,old_keys,sizeof(old_keys));memcpy(t->scene.vm.pressed_keys,old_pressed,sizeof(old_pressed));}
    return ok;
}
static inline bool tutorial_application_step(WfMovementGame *game,WfBody *body,WfGrassEncounter *encounter,WfContinueMenu *menu,WfMap *map,WfFrontEnd *front,WfTutorial *tutorial,WfSceneGlobals *globals,const WfInput *input,int direction,int vertical,WfSaveStore *checkpoint){
    if(tutorial&&tutorial->scene.loaded)return tutorial_console_step(tutorial,globals,input,direction,vertical);
    return application_scene_step(game,body,encounter,menu,map,front,globals,input,direction,vertical,checkpoint);
}
static unsigned char frame[WF_SCREEN_WIDTH*WF_SCREEN_HEIGHT*3];
static int clamp(int n,int low,int high) {return n<low?low:(n>high?high:n);}
static inline void movement_player(Player *player,const WfMovementGame *game) {
    const WfVmEntity *entity=&game->vm.entities[game->hero];
    player->x=(float)entity->x;player->y=(float)entity->y;
    player->grounded=entity->values[1]!=5 && entity->values[1]!=12;
    player->facing=game->vm.entities[game->mode].values[1]==1?16:0;
}
static bool load(const char *path,unsigned char **dst,size_t bytes) {
    if(!path||!dst||!bytes)return false;
    if(packed_graphics&&wf_pixels_compactable(path))return wf_pixels_load_compact(path,dst,bytes);
    FILE *f=fopen(path,"rb");
    if(!f) return false;
    unsigned char *next=malloc(bytes);
    bool ok=next && fread(next,1,bytes,f)==bytes && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    if(ok){wf_pixels_free(*dst);*dst=next;}else free(next);
    return ok;
}
/* Frontend/map/tutorial art is loaded only when needed. At title -> tutorial
 * the map pack is already absent; frontend stays intact until both tutorial
 * loads succeed. At exit, keep tutorial pixels until frontend is ready too.
 * Peak overlapping art is base + frontend + tutorial, not all scene packs. */
static inline bool application_enter_tutorial(WfSceneGlobals *globals,WfTutorial *t,WfFrontEnd *front,WfInput *input,const char *scene_path,const char *pixels_path){
    if(!front||!front->loaded||front->scene!=29||front->pending_frame_index!=28)return false;
    bool fresh=tutorial_pixels==NULL;
    if(fresh&&!load(pixels_path,&tutorial_pixels,wf_tutorial_display_bytes()))return false;
    bool ok=wf_scene_frontend_to_tutorial(globals,t,front,input,scene_path);
    if(ok){wf_pixels_free(frontend_pixels);frontend_pixels=NULL;}
    else if(fresh){wf_pixels_free(tutorial_pixels);tutorial_pixels=NULL;}
    return ok;
}
static inline bool application_leave_tutorial(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *t,WfInput *input,const char *pixels_path){
    if(!t||!t->scene.loaded||t->pending_frame_index!=34)return false;
    bool fresh=frontend_pixels==NULL;
    if(fresh&&!load(pixels_path,&frontend_pixels,wf_frontend_bytes()))return false;
    bool ok=wf_scene_tutorial_to_frontend(globals,front,t,input);
    if(ok){wf_pixels_free(tutorial_pixels);tutorial_pixels=NULL;wf_tutorial_free(t);}
    else if(fresh){wf_pixels_free(frontend_pixels);frontend_pixels=NULL;}
    return ok;
}
static inline bool application_tutorial_game_over(WfSceneGlobals *globals,WfContinueMenu *menu,WfTutorial *t,WfInput *input){
    if(!t||!continue_menu_pixels)return false;
    const FullProfile *profile=full_profile(t->scene.scene);if(!profile||!profile->menu(globals,menu,t,input))return false;
    wf_pixels_free(tutorial_pixels);tutorial_pixels=NULL;wf_tutorial_free(t);return true;
}
static inline bool application_map_to_full_area1(WfSceneGlobals *globals,WfTutorial *area,WfMap *map,WfInput *input,const char *scene_path,const char *pixels_path){
    if(!area||area->scene.loaded||!map||!map->loaded||map->pending_frame_index!=4||map->pending_frame_handle!=5)return false;
    unsigned char *next_pixels=NULL;if(!load(pixels_path,&next_pixels,wf_area1_display_bytes()))return false;
    bool ok=wf_area1_from_map(area,globals,map,input,scene_path);
    if(ok){wf_pixels_free(tutorial_pixels);tutorial_pixels=next_pixels;wf_pixels_free(map_pixels);map_pixels=NULL;}
    else wf_pixels_free(next_pixels);
    return ok;
}
static inline bool application_area1_to_between(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input,const char *pixels_path){
    if(!area||!area->scene.loaded||area->scene.scene!=4||area->pending_frame_index!=2||area->pending_frame_handle!=2)return false;
    unsigned char *next_pixels=NULL;if(!load(pixels_path,&next_pixels,wf_frontend_bytes()))return false;
    bool ok=wf_scene_area1_to_between(globals,front,area,input);
    if(ok){wf_pixels_free(frontend_pixels);frontend_pixels=next_pixels;wf_pixels_free(tutorial_pixels);tutorial_pixels=NULL;wf_tutorial_free(area);}
    else wf_pixels_free(next_pixels);
    return ok;
}
static inline bool application_area2a_to_area2b(WfSceneGlobals *globals,WfTutorial *area,WfInput *input,const char *scene_path,const char *pixels_path){
    if(!area||!area->scene.loaded||area->scene.scene!=5||area->pending_frame_index!=6||area->pending_frame_handle!=26)return false;
    unsigned char *next_pixels=NULL;if(!load(pixels_path,&next_pixels,wf_area2b_display_bytes()))return false;
    bool ok=wf_area2b_from_area2a(area,globals,area,input,scene_path);
    if(ok){wf_pixels_free(tutorial_pixels);tutorial_pixels=next_pixels;}else wf_pixels_free(next_pixels);
    return ok;
}
static inline bool application_area2b_to_between(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input,const char *pixels_path){
    if(!area||!area->scene.loaded||area->scene.scene!=6||area->pending_frame_index!=2||area->pending_frame_handle!=2)return false;
    unsigned char *next_pixels=NULL;if(!load(pixels_path,&next_pixels,wf_frontend_bytes()))return false;
    bool ok=wf_scene_area2b_to_between(globals,front,area,input);
    if(ok){wf_pixels_free(frontend_pixels);frontend_pixels=next_pixels;wf_pixels_free(tutorial_pixels);tutorial_pixels=NULL;wf_tutorial_free(area);}else wf_pixels_free(next_pixels);
    return ok;
}
static inline bool application_map_to_full_area2a(WfSceneGlobals *globals,WfTutorial *area,WfMap *map,WfInput *input,const char *scene_path,const char *pixels_path){
    if(!area||area->scene.loaded||!map||!map->loaded||map->pending_frame_index!=5||map->pending_frame_handle!=3)return false;
    unsigned char *next_pixels=NULL;if(!load(pixels_path,&next_pixels,wf_area2a_display_bytes()))return false;
    bool ok=wf_area2a_from_map(area,globals,map,input,scene_path);
    if(ok){wf_pixels_free(tutorial_pixels);tutorial_pixels=next_pixels;wf_pixels_free(map_pixels);map_pixels=NULL;}
    else wf_pixels_free(next_pixels);
    return ok;
}
static inline bool application_map_to_full_area3(WfSceneGlobals *globals,WfTutorial *area,WfMap *map,WfInput *input,const char *scene_path,const char *pixels_path){
    if(!area||area->scene.loaded||!map||!map->loaded||map->pending_frame_index!=7||map->pending_frame_handle!=20)return false;
    unsigned char *next_pixels=NULL;if(!load(pixels_path,&next_pixels,wf_area3_display_bytes()))return false;
    bool ok=wf_area3_from_map(area,globals,map,input,scene_path);
    if(ok){wf_pixels_free(tutorial_pixels);tutorial_pixels=next_pixels;wf_pixels_free(map_pixels);map_pixels=NULL;}else wf_pixels_free(next_pixels);
    return ok;
}
static inline bool application_area3_to_between(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input,const char *pixels_path){
    if(!area||!area->scene.loaded||area->scene.scene!=7||area->pending_frame_index!=2||area->pending_frame_handle!=2)return false;
    unsigned char *next_pixels=NULL;if(!load(pixels_path,&next_pixels,wf_frontend_bytes()))return false;
    bool ok=wf_scene_area3_to_between(globals,front,area,input);
    if(ok){wf_pixels_free(frontend_pixels);frontend_pixels=next_pixels;wf_pixels_free(tutorial_pixels);tutorial_pixels=NULL;wf_tutorial_free(area);}else wf_pixels_free(next_pixels);
    return ok;
}
static inline bool application_area2a_to_title(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input,const char *pixels_path){
    if(!area||!area->scene.loaded||area->scene.scene!=5||area->pending_frame_index!=29||area->pending_frame_handle!=1)return false;
    unsigned char *next_pixels=NULL;if(!load(pixels_path,&next_pixels,wf_frontend_bytes()))return false;
    bool ok=wf_scene_area2a_to_title(globals,front,area,input);
    if(ok){wf_pixels_free(frontend_pixels);frontend_pixels=next_pixels;wf_pixels_free(tutorial_pixels);tutorial_pixels=NULL;wf_tutorial_free(area);}
    else wf_pixels_free(next_pixels);
    return ok;
}
static inline bool application_map_to_full_area4a(WfSceneGlobals *globals,WfTutorial *area,WfMap *map,WfInput *input,const char *scene_path,const char *pixels_path){
    if(!area||area->scene.loaded||!map||!map->loaded||map->pending_frame_index!=8||map->pending_frame_handle!=15)return false;
    unsigned char *next_pixels=NULL;if(!load(pixels_path,&next_pixels,wf_area4a_display_bytes()))return false;
    bool ok=wf_area4a_from_map(area,globals,map,input,scene_path);
    if(ok){wf_pixels_free(tutorial_pixels);tutorial_pixels=next_pixels;wf_pixels_free(map_pixels);map_pixels=NULL;}else wf_pixels_free(next_pixels);
    return ok;
}
static inline bool application_area4a_to_area4b(WfSceneGlobals *globals,WfTutorial *area,WfInput *input,const char *scene_path,const char *pixels_path){
    if(!area||!area->scene.loaded||area->scene.scene!=8||area->pending_frame_index!=9||area->pending_frame_handle!=11)return false;
    unsigned char *next_pixels=NULL;if(!load(pixels_path,&next_pixels,wf_area4b_display_bytes()))return false;
    bool ok=wf_area4b_from_area4a(area,globals,area,input,scene_path);
    if(ok){wf_pixels_free(tutorial_pixels);tutorial_pixels=next_pixels;}else wf_pixels_free(next_pixels);
    return ok;
}
static inline bool application_area4b_to_area4c(WfSceneGlobals *globals,WfTutorial *area,WfInput *input,const char *scene_path,const char *pixels_path){
    if(!area||!area->scene.loaded||area->scene.scene!=9||area->pending_frame_index!=10||area->pending_frame_handle!=8)return false;
    unsigned char *next_pixels=NULL;if(!load(pixels_path,&next_pixels,wf_area4c_display_bytes()))return false;
    bool ok=wf_area4c_from_area4b(area,globals,area,input,scene_path);
    if(ok){wf_pixels_free(tutorial_pixels);tutorial_pixels=next_pixels;}else wf_pixels_free(next_pixels);
    return ok;
}
static inline bool application_area4c_to_between(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input,const char *pixels_path){
    if(!area||!area->scene.loaded||area->scene.scene!=10||area->pending_frame_index!=2||area->pending_frame_handle!=2)return false;
    unsigned char *next_pixels=NULL;if(!load(pixels_path,&next_pixels,wf_frontend_bytes()))return false;
    bool ok=wf_scene_area4c_to_between(globals,front,area,input);
    if(ok){wf_pixels_free(frontend_pixels);frontend_pixels=next_pixels;wf_pixels_free(tutorial_pixels);tutorial_pixels=NULL;wf_tutorial_free(area);}else wf_pixels_free(next_pixels);
    return ok;
}
static inline bool application_area4_to_title(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input,const char *pixels_path){
    if(!area||!area->scene.loaded||(area->scene.scene!=8&&area->scene.scene!=9)||area->pending_frame_index!=29||area->pending_frame_handle!=1)return false;
    unsigned char *next_pixels=NULL;if(!load(pixels_path,&next_pixels,wf_frontend_bytes()))return false;
    bool ok=area->scene.scene==8?wf_scene_area4a_to_title(globals,front,area,input):wf_scene_area4b_to_title(globals,front,area,input);
    if(ok){wf_pixels_free(frontend_pixels);frontend_pixels=next_pixels;wf_pixels_free(tutorial_pixels);tutorial_pixels=NULL;wf_tutorial_free(area);}else wf_pixels_free(next_pixels);
    return ok;
}
#ifdef WF_HOST_TEST
#define WF_STAGE_ASSET_ROOT "romfs/"
#else
#define WF_STAGE_ASSET_ROOT "romfs:/"
#endif
static inline bool stage_paths(const WfStageProfile *p,char *scene,size_t sn,char *art,size_t an){
    if(!p||!scene||!art)return false;
    int s=snprintf(scene,sn,WF_STAGE_ASSET_ROOT "%s-initial.bin",p->name),a=snprintf(art,an,WF_STAGE_ASSET_ROOT "%s.rgba",p->name);
    return s>=0&&(size_t)s<sn&&a>=0&&(size_t)a<an;
}
static inline bool application_map_to_batch(WfSceneGlobals *g,WfTutorial *area,WfMap *map,WfInput *input,const char *scene_path,const char *art_path){
    if(!g||!area||area->scene.loaded||!map||!map->loaded||map->vm.entities!=map->entities||!input||input->direction>8)return false;
    const WfStageProfile *p=wf_stage_profile(map->pending_frame_index);const FullProfile *dispatch=full_profile(map->pending_frame_index);
    if(!p||!dispatch||map->pending_frame_handle!=p->raw)return false;
    unsigned char *pixels=NULL;WfSceneGlobals *next=malloc(sizeof(*next));WfTutorial *fresh=calloc(1,sizeof(*fresh));
    if(!next||!fresh){free(next);free(fresh);return false;}*next=*g;
    bool ok=load(art_path,&pixels,dispatch->bytes())&&wf_scene_globals_capture(next,&map->vm)&&p->enter(fresh,scene_path,next,input,map->music_handle);
    if(ok){wf_tutorial_free(area);*area=*fresh;*g=*next;map->loaded=false;wf_input_clear_edges(input);wf_pixels_free(tutorial_pixels);tutorial_pixels=pixels;wf_pixels_free(map_pixels);map_pixels=NULL;}
    else{wf_tutorial_free(fresh);wf_pixels_free(pixels);}free(next);free(fresh);return ok;
}
static inline bool application_batch_next(WfSceneGlobals *g,WfTutorial *area,WfInput *input,const char *scene_path,const char *art_path){
    if(!g||!area||!area->full||!area->scene.loaded||!input||input->direction>8)return false;
    const WfStageProfile *source=wf_stage_profile(area->scene.scene),*p=wf_stage_profile(area->pending_frame_index);const FullProfile *dispatch=full_profile(area->pending_frame_index);
    if(!source||!p||!dispatch||area->scene.vm.count<source->initial||area->scene.vm.count>512||area->scene.vm.capacity!=512||!wf_stage_exit(source->scene,area->pending_frame_handle,p->scene))return false;
    unsigned char *pixels=NULL;WfSceneGlobals *next=malloc(sizeof(*next));WfTutorial *fresh=calloc(1,sizeof(*fresh));
    if(!next||!fresh){free(next);free(fresh);return false;}*next=*g;
    bool ok=load(art_path,&pixels,dispatch->bytes())&&wf_scene_globals_capture_coherent_extended(next,&area->scene.vm)&&p->enter(fresh,scene_path,next,input,area->music_handle);
    if(ok){wf_tutorial_free(area);*area=*fresh;*g=*next;wf_input_clear_edges(input);wf_pixels_free(tutorial_pixels);tutorial_pixels=pixels;}
    else{wf_tutorial_free(fresh);wf_pixels_free(pixels);}free(next);free(fresh);return ok;
}
static inline bool application_batch_front(WfSceneGlobals *g,WfFrontEnd *front,WfTutorial *area,WfInput *input,const char *art_path){
    if(!area||!area->scene.loaded)return false;
    const WfStageProfile *p=wf_stage_profile(area->scene.scene);
    if(!p||!wf_stage_exit(p->scene,area->pending_frame_handle,area->pending_frame_index)||(area->pending_frame_index!=2&&area->pending_frame_index!=29&&area->pending_frame_index!=31))return false;
    unsigned char *pixels=NULL;if(!load(art_path,&pixels,wf_frontend_bytes()))return false;
    bool ok=area->pending_frame_index==31?wf_scene_area12_to_ending(g,front,area,input):area->pending_frame_index==2?wf_scene_full_to_between(g,front,area,input,p->scene,p->initial,512):wf_scene_full_to_title(g,front,area,input,p->scene,p->initial,512);
    if(ok){wf_pixels_free(frontend_pixels);frontend_pixels=pixels;wf_pixels_free(tutorial_pixels);tutorial_pixels=NULL;wf_tutorial_free(area);}else wf_pixels_free(pixels);return ok;
}
static const char *resume_scene_name(int scene){
    static const char *names[]={"area1","area2a","area2b","area3","area4a","area4b","area4c","area5a","area5b","area6","area7a","area7b","area8a","area8b","area9a","area9b","area9c","area10a","area10b","area10c","area11a","area11b","area11c","area12","tutorial"};
    return scene>=4&&scene<=28?names[scene-4]:NULL;
}
static inline WfDiskResult application_save_run(WfResumeDisk*disk,const WfTutorial*t,const WfMap*map,const WfSceneGlobals*g,const WfSaveStore*store,uint64_t now){
    if(!disk||!disk->ready)return WF_DISK_DISABLED;
    if(wf_resume_eligible(t)){
        const FullProfile*p=full_profile(t->scene.scene);uint8_t*preview=malloc(400*240*3);
        bool ok=p&&preview&&tutorial_pixels&&p->render(t,tutorial_pixels,p->bytes(),preview,400*240*3);free(preview);
        return ok?wf_resume_disk_save(disk,WF_RESUME_AREA,t,g,store,now):WF_DISK_INVALID;
    }
    if(map&&map->loaded){WfSceneGlobals*next=malloc(sizeof(*next));if(!next)return WF_DISK_IO_ERROR;*next=*g;bool ok=wf_scene_globals_capture(next,&map->vm);WfDiskResult r=ok?wf_resume_disk_save(disk,WF_RESUME_MAP,NULL,next,store,now):WF_DISK_INVALID;free(next);return r;}
    return WF_DISK_CLEAN; /* Death/menu/title do not destroy a healthy resume. */
}
static inline bool application_resume_run(WfResumeState*saved,WfTutorial*t,WfMap*map,WfFrontEnd*front,WfContinueMenu*menu,WfSceneGlobals*g,WfSaveStore*store,WfInput*input,const char*root){
    if(!saved||!root||!g||!t||!map||!front||!menu||!store||!store->entries||store->capacity<saved->count||!input||(saved->kind!=WF_RESUME_AREA&&saved->kind!=WF_RESUME_MAP))return false;
    uint8_t*pixels=NULL;char path[192];WfMap*candidate=NULL;bool ok=false;
    if(saved->kind==WF_RESUME_AREA){
        const FullProfile*p=full_profile(saved->area.scene.scene);const char*name=resume_scene_name(saved->area.scene.scene);
        if(!p||!name||!wf_resume_eligible(&saved->area))return false;
        int n=snprintf(path,sizeof(path),"%s/%s.rgba",root,name);uint8_t*preview=malloc(400*240*3);
        ok=n>0&&n<(int)sizeof(path)&&preview&&load(path,&pixels,p->bytes())&&p->render(&saved->area,pixels,p->bytes(),preview,400*240*3);free(preview);
    }else{
        candidate=calloc(1,sizeof(*candidate));int n=snprintf(path,sizeof(path),"%s/map.rgba",root);
        ok=candidate&&n>0&&n<(int)sizeof(path)&&load(path,&pixels,wf_map_bytes())&&wf_map_enter(candidate,4,&saved->globals,input,-1);
    }
    if(!ok){wf_pixels_free(pixels);free(candidate);return false;}
    wf_tutorial_free(t);memset(map,0,sizeof(*map));memset(front,0,sizeof(*front));memset(menu,0,sizeof(*menu));
    wf_pixels_free(tutorial_pixels);tutorial_pixels=NULL;wf_pixels_free(map_pixels);map_pixels=NULL;wf_pixels_free(frontend_pixels);frontend_pixels=NULL;
    if(saved->kind==WF_RESUME_AREA){*t=saved->area;memset(&saved->area,0,sizeof(saved->area));tutorial_pixels=pixels;memset(t->scene.vm.pressed_keys,0,sizeof(t->scene.vm.pressed_keys));wf_input_clear_edges(&t->scene.vm.input);*input=t->scene.vm.input;}
    else{*map=*candidate;map->vm.entities=map->entities;map_pixels=pixels;*input=map->vm.input;}
    *g=saved->globals;store->count=saved->count;if(saved->count)memcpy(store->entries,saved->entries,saved->count*sizeof(*store->entries));store->dirty=true;wf_input_clear_edges(input);saved->kind=0;free(candidate);return true;
}
static inline bool application_new_run(WfTutorial*t,WfMap*map,WfFrontEnd*front,WfContinueMenu*menu,WfSceneGlobals*g,WfSaveStore*store,WfInput*input,WfResumeDisk*disk,const char*root,uint64_t now){
    WfFrontEnd*fresh=calloc(1,sizeof(*fresh));WfSceneGlobals*next=calloc(1,sizeof(*next));WfSaveEntry*entries=calloc(64,sizeof(*entries));uint8_t*pixels=NULL;
    if(!fresh||!next||!entries){free(fresh);free(next);free(entries);return false;}
    WfSaveStore cloned={.entries=entries,.count=store->count,.capacity=64,.dirty=store->dirty};if(store->count>64){free(fresh);free(next);free(entries);return false;}memcpy(entries,store->entries,store->count*sizeof(*entries));
    WfInput neutral={.direction=8,.attached=true};
    char path[192];int n=snprintf(path,sizeof(path),"%s/frontend.rgba",root);
    /* The original logo's Start-of-Frame initializes system globals used by
     * New Game. Skipping that frame leaves the map location at zero. Execute
     * its initialization (without waiting for the logo), not guessed defaults. */
    bool ok=n>0&&n<(int)sizeof(path)&&load(path,&pixels,wf_frontend_bytes())
        &&wf_frontend_enter(fresh,0,next,&neutral,-1)&&wf_frontend_step(fresh,next,&neutral,&cloned)
        &&wf_scene_frontend_next(next,fresh,&neutral)&&fresh->scene==32&&wf_frontend_step(fresh,next,&neutral,&cloned)
        &&wf_frontend_enter(fresh,34,next,&neutral,-1);
    if(ok&&disk&&disk->ready)ok=wf_resume_disk_save(disk,WF_RESUME_EMPTY,NULL,next,&cloned,now)==WF_DISK_SAVED;
    if(ok){wf_tutorial_free(t);memset(map,0,sizeof(*map));memset(menu,0,sizeof(*menu));*front=*fresh;front->vm.entities=front->entities;*g=*next;memcpy(store->entries,entries,cloned.count*sizeof(*entries));store->count=cloned.count;store->dirty=true;*input=neutral;
        wf_pixels_free(frontend_pixels);frontend_pixels=pixels;wf_pixels_free(tutorial_pixels);tutorial_pixels=NULL;wf_pixels_free(map_pixels);map_pixels=NULL;
    }else wf_pixels_free(pixels);
    free(fresh);free(next);free(entries);return ok;
}
static void paint_screen_pixel(int x,int y,const unsigned char *rgba) {
    if(x<0 || x>=WF_SCREEN_WIDTH || y<0 || y>=WF_SCREEN_HEIGHT || rgba[3]==0) return;
    unsigned char *p=frame+(y*WF_SCREEN_WIDTH+x)*3;
    wf_blend_rgb(p,rgba,255);
}
static void paint_pixel_opacity(int x,int y,const unsigned char *rgba,unsigned char opacity) {
    if(x<0 || x>=WF_GAME_WIDTH || y<0 || y>=WF_GAME_HEIGHT || rgba[3]==0)return;
    int left=wf_screen_edge(x,WF_GAME_WIDTH,WF_SCREEN_WIDTH);
    int right=wf_screen_edge(x+1,WF_GAME_WIDTH,WF_SCREEN_WIDTH);
    int top=wf_screen_edge(y,WF_GAME_HEIGHT,WF_SCREEN_HEIGHT);
    int bottom=wf_screen_edge(y+1,WF_GAME_HEIGHT,WF_SCREEN_HEIGHT);
    for(int py=top;py<bottom;py++)for(int px=left;px<right;px++)
        wf_blend_rgb(frame+(py*WF_SCREEN_WIDTH+px)*3,rgba,opacity);
}
static void paint_pixel(int x,int y,const unsigned char *rgba){paint_pixel_opacity(x,y,rgba,255);}
static void draw_menu_image(int image,int x,int y,bool hotspot){
    const WfGrassSprite *s=wf_continue_menu_sprite(image);if(!s||!continue_menu_pixels)return;
    WfPixels pixels;if(!wf_pixels_view(continue_menu_pixels,wf_continue_menu_bytes(),&pixels)||!wf_pixels_sprite(&pixels,s->offset,s->w,s->h)){render_failed=true;return;}
    int left=x-(hotspot?s->hx:0),top=y-(hotspot?s->hy:0);
    for(int py=top<0?-top:0;py<s->h&&top+py<200;py++){const uint8_t *row=wf_pixels_row(&pixels,s->offset,s->w,s->h,py);for(int px=left<0?-left:0;px<s->w&&left+px<320;px++)paint_pixel(left+px,top+py,row+px*4);}
}
static void draw_continue_menu(void){
    memset(frame,0,sizeof(frame));
    /* Original visible scene slots: scenery, credits, selector and cover.
     * No Area1 bodies, enemies or particles may leak into this scene. */
    if(!render_menu||render_menu->vm.entities!=render_menu->entities||render_menu->vm.count>WF_VM_MAX_ENTITIES)return;
    for(size_t i=0;i<wf_continue_menu_backdrop_count();i++){
        const WfMenuBackdrop *b=wf_continue_menu_backdrop(i);if(b)draw_menu_image(b->image,b->x,b->y,false);
    }
    for(size_t i=0;i<render_menu->vm.count;i++){
        const WfVmEntity *e=render_menu->entities+i;if(!e->alive)continue;
        if(e->object==36){
            WfGoldGlyph glyphs[2];size_t count=0;
            if(wf_continue_menu_credit_glyphs(render_menu,glyphs,2,&count))
                for(size_t g=0;g<count;g++)draw_menu_image(glyphs[g].image,glyphs[g].x,glyphs[g].y,false);
        }else{
            int image=e->object==35?1731:e->object==37?(e->animation==12?2212:2213):e->object==43?514:-1;
            if(image>=0)draw_menu_image(image,(int)e->x,(int)e->y,true);
        }
    }
}
static void draw_map_image(int image,int x,int y,unsigned char opacity){
    const WfMapSprite *data=wf_map_sprite(image);if(!data||!map_pixels)return;
    const WfGrassSprite *s=&data->sprite;
    WfPixels pixels;if(!wf_pixels_view(map_pixels,wf_map_bytes(),&pixels)||!wf_pixels_sprite(&pixels,s->offset,s->w,s->h)){render_failed=true;return;}
    int left=x-s->hx,top=y-s->hy;
    for(int py=top<0?-top:0;py<s->h&&top+py<200;py++){const uint8_t *row=wf_pixels_row(&pixels,s->offset,s->w,s->h,py);for(int px=left<0?-left:0;px<s->w&&left+px<320;px++)paint_pixel_opacity(left+px,top+py,row+px*4,opacity);}
}
static void draw_map(void){
    memset(frame,0,sizeof(frame));int cx,cy;
    if(!render_map||!wf_map_camera(render_map,&cx,&cy))return;
    draw_map_image(2293,-cx,-cy,255);
    for(size_t i=0;i<render_map->vm.count;i++){
        int image;bool local;unsigned char opacity;
        if(!wf_map_render_slot(render_map,i,&image,&local,&opacity))continue;
        const WfVmEntity *e=render_map->entities+i;
        draw_map_image(image,(int)e->x-(local?0:cx),(int)e->y-(local?0:cy),opacity);
    }
}
static void draw_frontend_image(int image,int x,int y,bool hotspot){
    const WfGrassSprite *s=wf_frontend_sprite(image);if(!s||!frontend_pixels)return;
    WfPixels pixels;if(!wf_pixels_view(frontend_pixels,wf_frontend_bytes(),&pixels)||!wf_pixels_sprite(&pixels,s->offset,s->w,s->h)){render_failed=true;return;}
    int left=x-(hotspot?s->hx:0),top=y-(hotspot?s->hy:0);
    for(int py=top<0?-top:0;py<s->h&&top+py<200;py++){const uint8_t *row=wf_pixels_row(&pixels,s->offset,s->w,s->h,py);for(int px=left<0?-left:0;px<s->w&&left+px<320;px++)paint_pixel(left+px,top+py,row+px*4);}
}
static void draw_frontend(void){
    memset(frame,0,sizeof(frame));int cx,cy;size_t slots[WF_VM_MAX_ENTITIES],ordered;
    if(!wf_frontend_camera(render_frontend,&cx,&cy)||!wf_frontend_draw_order(render_frontend,slots,WF_VM_MAX_ENTITIES,&ordered)){render_failed=true;return;}
    for(size_t i=0;i<wf_frontend_backdrop_count();i++){const WfFrontBackdrop *b=wf_frontend_backdrop(i);if(b&&b->scene==render_frontend->scene)draw_frontend_image(b->image,b->x-cx,b->y-cy,false);}
    for(size_t j=0;j<ordered;j++){
        size_t i=slots[j];int image;if(wf_frontend_render_slot(render_frontend,i,&image))draw_frontend_image(image,(int)render_frontend->entities[i].x-cx,(int)render_frontend->entities[i].y-cy,true);
        WfFrontGlyph glyphs[11];size_t count;if(wf_frontend_counter_glyphs(render_frontend,i,glyphs,11,&count))for(size_t k=0;k<count;k++)draw_frontend_image(glyphs[k].image,glyphs[k].x-cx,glyphs[k].y-cy,false);
    }
}
static void present_frame(void){
    unsigned char *fb=gfxGetFramebuffer(GFX_TOP,GFX_LEFT,NULL,NULL);
    // Composed at 400x240; only BGR channel order and hardware rotation remain.
    /*8x8 tiles keep both the row-major source and rotated framebuffer local. */
    for(int by=0;by<240;by+=8)for(int bx=0;bx<400;bx+=8)
    for(int y=by;y<by+8;y++)for(int x=bx;x<bx+8;x++){
        const unsigned char *s=frame+(y*WF_SCREEN_WIDTH+x)*3;
        unsigned char *d=fb+(x*240+(239-y))*3;
        d[0]=s[2];d[1]=s[1];d[2]=s[0];
    }
}
static void draw_player_death(int cx,int cy){
    if(!render_player_death||!render_player_death_vm||!player_death_pixels||!render_player_death_vm->entities||render_player_death_vm->count>WF_VM_MAX_ENTITIES)return;
    uint64_t after=0;
    /* Creation order survives narrow particle-slot reuse; 1194 brings 172
     * above the later-created semitransparent, scroll-independent 254. */
    for(size_t n=0;n<render_player_death_vm->count;n++){
        size_t slot=render_player_death_vm->count;uint64_t next=UINT64_MAX;
        for(size_t i=0;i<render_player_death_vm->count;i++)
            if(render_player_death->active[i]&&render_player_death_vm->entities[i].alive&&render_player_death->visible[i]&&render_player_death->birth[i]>after&&(slot==render_player_death_vm->count||render_player_death->birth[i]<next)){slot=i;next=render_player_death->birth[i];}
        if(slot==render_player_death_vm->count)break;
        after=next;const WfVmEntity *e=render_player_death_vm->entities+slot;
        const WfPlayerDeathSprite *data=wf_player_death_sprite(render_player_death->parts[slot].image);if(!data)continue;
        const WfGrassSprite *s=&data->sprite;
        int x=(int)e->x-(e->object==254?0:cx),y=(int)e->y-(e->object==254?0:cy);
        uint8_t opacity=255;if(e->object==254&&!wf_ink_alpha(1,30,&opacity))continue;
        for(int py=0;py<s->h;py++)for(int px=0;px<s->w;px++)
            paint_pixel_opacity(x+px-s->hx,y+py-s->hy,player_death_pixels+s->offset+(py*s->w+px)*4,opacity);
    }
}
static void draw_sprite(int id,int x,int y) {
    const Sprite *s=NULL;
    for(unsigned i=0;i<sizeof(sprites)/sizeof(sprites[0]);i++) if(sprites[i].id==id) {s=&sprites[i];break;}
    if(!s) return;
    for(int py=0;py<s->h;py++) for(int px=0;px<s->w;px++)
        paint_pixel(x+px-s->hx,y+py-s->hy,hero+s->offset+(py*s->w+px)*4);
}
static int pick(const int *a,size_t n,int ticks) {return a[(ticks/6)%n];}
#define PICK(part,state,dir) pick(a_##part##_##state##_##dir,sizeof(a_##part##_##state##_##dir)/sizeof(int),ticks)
static void render(Player *p,int cx,int cy,int ticks,bool moving) {
    render_failed=false;
    if(render_tutorial&&render_tutorial->scene.loaded){const FullProfile *profile=full_profile(render_tutorial->scene.scene);render_failed=!profile||!profile->render(render_tutorial,tutorial_pixels,profile->bytes(),frame,sizeof(frame));present_frame();return;}
    if(render_frontend&&render_frontend->loaded){draw_frontend();present_frame();return;}
    if(render_map&&render_map->loaded){draw_map();present_frame();return;}
    if(render_menu&&render_menu->loaded){draw_continue_menu();present_frame();return;}
    for(int y=0;y<WF_SCREEN_HEIGHT;y++) for(int x=0;x<WF_SCREEN_WIDTH;x++) {
        int gx=wf_game_x(x),gy=wf_game_y(y);
        const unsigned char *s=sky+(gy*WF_GAME_WIDTH+gx)*4;
        unsigned char *d=frame+(y*WF_SCREEN_WIDTH+x)*3;
        memcpy(d,s,3);
        paint_screen_pixel(x,y,world+((cy+gy)*WORLD_W+cx+gx)*4);
    }
    if(render_body) {
        for(int i=0;i<WF_BODY_RENDER_PARTS;i++) {
            if(render_player_death&&render_player_death->started)continue;
            if(render_hurt&&render_hurt->enabled&&!render_hurt->visible[i])continue;
            const WfBodyPart *part=render_body->parts+i;
            const BodySprite *s=wf_body_sprite(part->image);
            if(!s)continue;
            for(int y=0;y<s->h;y++)for(int x=0;x<s->w;x++)
                paint_pixel((int)part->x-cx+x-s->hx,(int)part->y-cy+y-s->hy,
                    body_pixels+s->offset+(y*s->w+x)*4);
        }
    } else {
    int legs,torso;
    if(!p->grounded) {legs=p->facing?PICK(76,jump,16):PICK(76,jump,0);torso=p->facing?PICK(77,jump,16):PICK(77,jump,0);}
    else if(moving) {legs=p->facing?PICK(76,walk,16):PICK(76,walk,0);torso=p->facing?PICK(77,walk,16):PICK(77,walk,0);}
    else {legs=p->facing?PICK(76,idle,16):PICK(76,idle,0);torso=p->facing?PICK(77,idle,16):PICK(77,idle,0);}
    draw_sprite(legs,(int)p->x-cx,(int)p->y-cy);
    // Body offsets recovered from original Area 1 events 299-306.
    draw_sprite(torso,(int)p->x-cx+(p->grounded?(p->facing?-1:1):0),(int)p->y-cy-(p->grounded?28:25));
    }
    /* Original scene slots for 246 follow the four visible hero parts. */
    if(render_grass&&render_grass_vm&&grass_pixels&&render_grass_vm->entities&&render_grass_vm->count<=WF_VM_MAX_ENTITIES){
        for(size_t i=0;i<render_grass_vm->count;i++){
            const WfVmEntity *e=render_grass_vm->entities+i;
            if(!e->alive||e->object!=246)continue;
            const WfGrassSprite *s=wf_grass_sprite(render_grass->parts[i].image);
            if(!s)continue;
            for(int y=0;y<s->h;y++)for(int x=0;x<s->w;x++)
                paint_pixel((int)e->x-cx+x-s->hx,(int)e->y-cy+y-s->hy,
                    grass_pixels+s->offset+(y*s->w+x)*4);
        }
    }
    if(render_deaths&&render_deaths_vm&&death_pixels&&render_deaths_vm->entities&&render_deaths_vm->count<=WF_VM_MAX_ENTITIES){
        for(size_t i=0;i<render_deaths_vm->count;i++){
            const WfVmEntity *e=render_deaths_vm->entities+i;
            if(!e->alive||!render_deaths->active[i]||!render_deaths->visible[i])continue;
            if(e->object==129&&render_gold&&render_gold_vm==render_deaths_vm&&(render_gold->hidden&(UINT64_C(1)<<i)))continue;
            const WfGrassSprite *s=wf_grass_death_sprite(render_deaths->parts[i].image);
            if(!s)continue;
            for(int y=0;y<s->h;y++)for(int x=0;x<s->w;x++)
                paint_pixel((int)e->x-cx+x-s->hx,(int)e->y-cy+y-s->hy,
                    death_pixels+s->offset+(y*s->w+x)*4);
        }
    }
    if(render_gold&&render_gold_vm&&gold_pixels&&render_gold_vm->entities&&render_gold_vm->count<=WF_VM_MAX_ENTITIES){
        for(size_t i=0;i<render_gold_vm->count;i++){
            const WfVmEntity *e=render_gold_vm->entities+i;
            if(!e->alive||!render_gold->active[i])continue;
            WfGoldGlyph glyphs[4];size_t count=0;
            if(e->object==127){
                if(!wf_gold_layout(e->counter,(int)e->x,(int)e->y,glyphs,4,&count))continue;
            }else if(e->object==128){
                const WfGrassSprite *s=wf_gold_sprite(wf_gold_symbol());
                if(!s)continue;
                glyphs[0]=(WfGoldGlyph){s->id,(int)e->x-s->hx,(int)e->y-s->hy};count=1;
            }
            for(size_t g=0;g<count;g++){
                const WfGrassSprite *s=wf_gold_sprite(glyphs[g].image);
                if(!s)continue;
                for(int y=0;y<s->h;y++)for(int x=0;x<s->w;x++)
                    paint_pixel(glyphs[g].x-cx+x,glyphs[g].y-cy+y,gold_pixels+s->offset+(y*s->w+x)*4);
            }
        }
    }
    if(render_revival&&render_revival_vm&&revival_pixels&&render_revival_vm->entities&&render_revival_vm->count<=WF_VM_MAX_ENTITIES){
        const WfGrassSprite *s=wf_revival_sprite();
        for(size_t i=0;i<render_revival_vm->count;i++){
            const WfVmEntity *e=render_revival_vm->entities+i;
            if(!e->alive||e->object!=126||!render_revival->active[i])continue;
            for(int y=0;y<s->h;y++)for(int x=0;x<s->w;x++)
                paint_pixel((int)e->x-cx+x-s->hx,(int)e->y-cy+y-s->hy,revival_pixels+s->offset+(y*s->w+x)*4);
        }
    }
    draw_player_death(cx,cy);
    present_frame();
}
#ifndef WF_HOST_TEST
static void bottom_menu_draw(WfBottomUi*u,WfResumeDisk*d,const WfTutorial*t){
    (void)t;
    if(!u->dirty||u->mode==WF_UI_HIDDEN)return;
    /* consoleInit owns the lower screen in RGB565 with double buffering off.
     * Keep that format and its console pointer valid for emergency diagnostics. */
    static uint8_t menu_rgb[320*240*3];
    wf_bottom_ui_render(u,d?wf_disk_result_name(d->status):"disabled",menu_rgb);
    wf_bottom_ui_rgb565(menu_rgb,(uint16_t*)gfxGetFramebuffer(GFX_BOTTOM,GFX_LEFT,NULL,NULL));
    u->dirty=false;
}
static void bottom_backlight(bool visible,WfPlatform*platform){
    if(!wf_platform_bottom(platform,visible)&&!visible){
        /* Console owns this RGB565 framebuffer. Do not force global LCD
         * black, which would affect HOME and the upper display as well. */
        void*fb=gfxGetFramebuffer(GFX_BOTTOM,GFX_LEFT,NULL,NULL);
        if(fb)memset(fb,0,320*240*sizeof(uint16_t));
    }
}
static void resume_music(WfAudioDevice*audio,const WfTutorial*t,const WfMap*map,const WfFrontEnd*front){
    if(!audio)return;
    WfAudioCommands commands={0};int music=t->scene.loaded?t->music_handle:map->loaded?map->music_handle:front->loaded?front->music_handle:-1;
    if(t->scene.loaded&&t->music_repeat==1&&t->scene.vm.time_ms>=t->music_end_ms)music=-1;
    if(music>=0&&music<20&&wf_audio_command(&commands,WF_AUDIO_MUSIC,music,0,t->scene.loaded?t->music_repeat:0))wf_audio_device_submit(audio,&commands);
}
static bool sd_directory(void){
    struct stat info;
    if(stat("sdmc:/",&info)&&R_FAILED(archiveMountSdmc()))return false;
    const char *directories[]={"sdmc:/3ds","sdmc:/3ds/wandering-fighter"};
    for(size_t i=0;i<2;i++)if(stat(directories[i],&info)){if(errno!=ENOENT||mkdir(directories[i],0777))return false;}else if(!S_ISDIR(info.st_mode))return false;
    return true;
}
int main(void) {
    gfxInitDefault();
    osSetSpeedupEnable(true);
    consoleInit(GFX_BOTTOM,NULL);
    WfPlatform platform;wf_platform_init(&platform);
    Result rc=romfsInit();
    WfSoundResult sound_status=WF_SOUND_DISABLED;
    WfAudioDevice *audio=R_SUCCEEDED(rc)?wf_audio_device_open("romfs:/audio",&sound_status):NULL;
    WfMovementGame movement={.hero=-1,.mode=-1};
    WfGrassEncounter *encounter=calloc(1,sizeof(*encounter));
    WfContinueMenu *menu=calloc(1,sizeof(*menu));
    WfMap *map=calloc(1,sizeof(*map));
    WfSceneGlobals *globals=calloc(1,sizeof(*globals));
    WfFrontEnd *front=calloc(1,sizeof(*front));
    WfTutorial *tutorial=calloc(1,sizeof(*tutorial));
    WfSaveEntry *checkpoint_entries=calloc(64,sizeof(*checkpoint_entries));
    WfSaveStore checkpoint={.entries=checkpoint_entries,.capacity=64};
    WfPersistence *persistence=calloc(1,sizeof(*persistence));
    WfDiskResult disk_status=WF_DISK_DISABLED;
    if(persistence&&checkpoint_entries&&sd_directory())disk_status=wf_persistence_open(persistence,"sdmc:/3ds/wandering-fighter",&checkpoint);
    WfResumeDisk*resume_disk=calloc(1,sizeof(*resume_disk));WfResumeState*startup_save=calloc(1,sizeof(*startup_save));
    if(resume_disk){resume_disk->active=-1;resume_disk->status=WF_DISK_DISABLED;}
    if(resume_disk&&startup_save&&sd_directory())wf_resume_disk_open(resume_disk,"sdmc:/3ds/wandering-fighter",startup_save);
    WfBottomUi bottom;wf_bottom_ui_init(&bottom,startup_save&&startup_save->kind!=WF_RESUME_EMPTY);
    WfBody body;wf_body_init(&body);
    printf("Wandering Fighter 0.2.12 test\nStartup / game menu\n\n");
    bool ok=encounter && menu && map && globals && front && tutorial && checkpoint_entries && R_SUCCEEDED(rc) && load("romfs:/area1-grass-background.rgba",&world,WORLD_W*WORLD_H*4)
        && load("romfs:/sky.rgba",&sky,320*200*4) && load("romfs:/hero.rgba",&hero,HERO_BYTES);
    ok=ok && load("romfs:/body.rgba",&body_pixels,wf_body_bytes())
        && load("romfs:/grass.rgba",&grass_pixels,wf_grass_bytes())
        && load("romfs:/grass-death.rgba",&death_pixels,wf_grass_death_bytes())
        && load("romfs:/gold.rgba",&gold_pixels,wf_gold_bytes())
        && load("romfs:/revival.rgba",&revival_pixels,wf_revival_bytes())
        && load("romfs:/player-death.rgba",&player_death_pixels,wf_player_death_bytes())
        && load("romfs:/continue-menu.rgba",&continue_menu_pixels,wf_continue_menu_bytes())
        && load("romfs:/frontend.rgba",&frontend_pixels,wf_frontend_bytes())
        && wf_movement_load(&movement,"romfs:/player-death-scene.bin")
        && wf_grass_init(&encounter->grass,&movement.vm) && wf_body_prime(&body)
        && wf_gold_init(&encounter->gold,&movement.vm)
        && wf_gold_playfield(&encounter->gold,WORLD_W,WORLD_H)
        && wf_player_hurt_init(&encounter->hurt,&movement.vm)
        && wf_revival_init(&encounter->revival,&movement.vm)
        && wf_player_death_init(&encounter->player_death,&movement.vm)
        && wf_scene_boot_area1(globals,&movement.vm)
        && wf_frontend_enter(front,0,globals,&(WfInput){.direction=8,.attached=true},-1);
    if(!ok) {
        printf("Asset load failed.\nSTART: exit\n");
        while(aptMainLoop()) {hidScanInput();if(hidKeysDown()&KEY_START) break;gspWaitForVBlank();}
    } else {
        printf("D-pad / Circle Pad: move\nAreas: A jump, B attack\nY: weapon, X: inventory\nSELECT: restart at original startup\nSTART: exit\n\nAll24 areas + ending source contexts.\nOriginal checkpoint/map scene handoffs.\nSD checkpoint: %s\nSound: %s\n",wf_disk_result_name(disk_status),wf_sound_result_name(sound_status));
        Player player;reset_player(&player);
        movement_player(&player,&movement);
        render_body=&body;
        render_hurt=&encounter->hurt;
        render_grass=&encounter->grass;render_grass_vm=&movement.vm;
        render_deaths=&encounter->deaths;render_deaths_vm=&movement.vm;
        render_gold=&encounter->gold;render_gold_vm=&movement.vm;
        render_revival=&encounter->revival;render_revival_vm=&movement.vm;
        render_player_death=&encounter->player_death;render_player_death_vm=&movement.vm;
        render_menu=menu;
        render_map=map;
        render_frontend=front;
        render_tutorial=tutorial;
        int cx=0,cy=200,ticks=0;bool camera=false;
        WfInput input={.direction=8,.attached=true};
        WfCardinal cardinal={0};int last_menu_vertical=0,resume_scene=0;bool release_controls=false;uint64_t resume_retry=0;
        bool rules_failed=false,scene_pending=false,application_ended=false;
        u64 prev=osGetTime(),nextStats=prev,fps_since=prev;float accumulator=0;unsigned drawn=0;
        while(aptMainLoop()&&!application_ended) {
            if(wf_platform_take_restore(&platform)){
                /* aptMainLoop completed GSP/DSP restoration. Do not feed
                 * suspended wall time or HOME's held confirmation key to VM. */
                prev=osGetTime();fps_since=nextStats=prev;drawn=0;accumulator=0;
                wf_input_clear_edges(&input);cardinal=(WfCardinal){0};last_menu_vertical=0;bottom.dirty=true;
                wf_audio_device_pause(audio,true);
                release_controls=true;
                bottom_backlight(bottom.mode!=WF_UI_HIDDEN,&platform);
            }
            hidScanInput();u32 down=hidKeysDown(),held=hidKeysHeld();circlePosition cp;hidCircleRead(&cp);
            if(down&KEY_START) break;
            wf_input_cardinal(&cardinal,cp.dx,cp.dy,((held&KEY_DRIGHT)!=0)-((held&KEY_DLEFT)!=0),((held&KEY_DUP)!=0)-((held&KEY_DDOWN)!=0));
            int direction=cardinal.x,vertical=cardinal.y;u64 ui_now=osGetTime();
            if(release_controls){if(!(held&(KEY_A|KEY_B|KEY_X|KEY_Y|KEY_TOUCH|KEY_SELECT))){release_controls=false;wf_audio_device_pause(audio,bottom.mode!=WF_UI_HIDDEN);}else{prev=ui_now;accumulator=0;gspWaitForVBlank();continue;}}
            touchPosition touch={0};if(down&KEY_TOUCH)hidTouchRead(&touch);
            int old_ui=bottom.mode;
            int command=wf_bottom_ui_event(&bottom,vertical&&vertical!=last_menu_vertical?-vertical:0,(down&KEY_A)!=0,(down&KEY_B)!=0,(down&KEY_TOUCH)!=0,touch.px,touch.py);last_menu_vertical=vertical;
            if(old_ui==WF_UI_HIDDEN&&bottom.mode!=WF_UI_HIDDEN){
                if(!rules_failed)application_save_run(resume_disk,tutorial,map,globals,&checkpoint,ui_now);
                wf_audio_device_pause(audio,true);accumulator=0;bottom.dirty=true;
            }
            if(command==WF_UI_EXIT){application_ended=true;break;}
            if(command==WF_UI_NEW){
                if(application_new_run(tutorial,map,front,menu,globals,&checkpoint,&input,resume_disk,"romfs:",ui_now)){
                    if(startup_save)wf_resume_free(startup_save);
                    bottom.in_game=true;bottom.has_save=false;bottom.error=false;bottom.mode=WF_UI_HIDDEN;bottom.dirty=true;rules_failed=scene_pending=false;resume_scene=0;wf_audio_device_reset(audio);wf_audio_device_pause(audio,true);release_controls=true;
                }else{bottom.error=true;bottom.error_scene=-1;bottom.mode=WF_UI_MENU;bottom.dirty=true;}
            }else if(command==WF_UI_CONTINUE){
                bool live=bottom.in_game,continued=live;
                if(!continued&&startup_save){if(startup_save->kind==0&&resume_disk)wf_resume_disk_open(resume_disk,"sdmc:/3ds/wandering-fighter",startup_save);continued=application_resume_run(startup_save,tutorial,map,front,menu,globals,&checkpoint,&input,"romfs:");}
                if(continued){bottom.in_game=true;bottom.error=false;bottom.mode=WF_UI_HIDDEN;bottom.dirty=true;rules_failed=scene_pending=false;release_controls=true;if(!live){wf_audio_device_reset(audio);resume_music(audio,tutorial,map,front);}wf_audio_device_pause(audio,true);}else{bottom.error=true;bottom.error_scene=-1;bottom.mode=WF_UI_MENU;bottom.dirty=true;}
            }
            bottom_backlight(bottom.mode!=WF_UI_HIDDEN,&platform);
            if(release_controls){prev=ui_now;accumulator=0;gspWaitForVBlank();continue;}
            if(bottom.mode!=WF_UI_HIDDEN){bottom_menu_draw(&bottom,resume_disk,tutorial);prev=ui_now;accumulator=0;gfxFlushBuffers();gfxSwapBuffers();gspWaitForVBlank();continue;}
            if(down&KEY_SELECT) {
                if(!rules_failed)application_save_run(resume_disk,tutorial,map,globals,&checkpoint,ui_now);
                wf_audio_device_reset(audio);
                rules_failed=!wf_movement_load(&movement,"romfs:/player-death-scene.bin");
                scene_pending=false;
                memset(menu,0,sizeof(*menu));
                memset(map,0,sizeof(*map));
                memset(front,0,sizeof(*front)); /* SELECT is not an erase-save action. */
                wf_tutorial_free(tutorial);wf_pixels_free(tutorial_pixels);tutorial_pixels=NULL;wf_pixels_free(map_pixels);map_pixels=NULL;camera=false;
                reset_player(&player);wf_input_clear_edges(&input);accumulator=0;
                wf_body_init(&body);
                if(!rules_failed){
                    memset(encounter,0,sizeof(*encounter));
                    rules_failed=!wf_grass_init(&encounter->grass,&movement.vm)||!wf_body_prime(&body)||!wf_gold_init(&encounter->gold,&movement.vm)||!wf_gold_playfield(&encounter->gold,WORLD_W,WORLD_H)||!wf_player_hurt_init(&encounter->hurt,&movement.vm)||!wf_revival_init(&encounter->revival,&movement.vm)||!wf_player_death_init(&encounter->player_death,&movement.vm);
                    if(!rules_failed)rules_failed=!wf_scene_boot_area1(globals,&movement.vm);
                    if(!rules_failed)rules_failed=(!frontend_pixels&&!load("romfs:/frontend.rgba",&frontend_pixels,wf_frontend_bytes()))||!wf_frontend_enter(front,0,globals,&input,-1);
                }
                if(!rules_failed)movement_player(&player,&movement);
            }
            if((down&KEY_X)&&!menu->loaded&&!map->loaded&&!front->loaded&&!tutorial->scene.loaded) camera=!camera;
            uint32_t buttons=((held&KEY_A)?1u:0u)|((held&KEY_B)?2u:0u)|((held&KEY_Y)?4u:0u)|(((menu->loaded||map->loaded||front->loaded||tutorial->scene.loaded)&&(held&KEY_X))?8u:0u);
            wf_input_latch_axes(&input,buttons,direction,vertical);
            u64 now=osGetTime();float dt=(now-prev)*0.001f;prev=now;
            accumulator=(rules_failed||scene_pending)?0:accumulator+fminf(dt,0.08f);
            int previous_front=front->loaded?front->scene:-1;
            application_audio_service(&audio,&sound_status);u64 step_begin=osGetTime();unsigned vm_ticks=0,vm_ms=0,vm_max_ms=0;
            while(accumulator>=0.02f) {
                if(tutorial->scene.loaded){
                    u64 vm_begin=osGetTime();bool advanced=tutorial_application_step(&movement,&body,encounter,menu,map,front,tutorial,globals,&input,direction,vertical,&checkpoint);
                    unsigned elapsed=(unsigned)(osGetTime()-vm_begin);vm_ticks++;vm_ms+=elapsed;if(elapsed>vm_max_ms)vm_max_ms=elapsed;
                    if(!advanced){
                        printf("\x1b[22;1HScene %d rule %d failed; stopped.\n",tutorial->scene.scene,tutorial->error_rule);rules_failed=true;accumulator=0;break;
                    }
                    if(!application_audio_commit(audio,&tutorial->scene.vm,false)){sound_status=WF_SOUND_COMMAND_ERROR;wf_audio_device_close(audio);audio=NULL;}
                    if(tutorial->pending_frame_index>=0||tutorial->ended){
                        if(application_save_run(resume_disk,tutorial,NULL,globals,&checkpoint,now)==WF_DISK_SAVED)bottom.has_save=true;
                        if(tutorial->scene.scene==28&&tutorial->pending_frame_index==34){
                            if(!application_leave_tutorial(globals,front,tutorial,&input,"romfs:/frontend.rgba")){printf("\x1b[22;1HTutorial exit failed; previous kept.\n");rules_failed=true;}
                            else camera=false;
                        }else if(tutorial->scene.scene==4&&tutorial->pending_frame_index==2){
                            if(!application_area1_to_between(globals,front,tutorial,&input,"romfs:/frontend.rgba")){printf("\x1b[22;1HArea completion failed; previous kept.\n");rules_failed=true;}
                        }else if(tutorial->scene.scene==5&&tutorial->pending_frame_index==6){
                            if(!application_area2a_to_area2b(globals,tutorial,&input,"romfs:/area2b-initial.bin","romfs:/area2b.rgba")){printf("\x1b[22;1HAREA2-B load failed; previous kept.\n");rules_failed=true;}
                            else printf("\x1b[22;1HFull AREA2-B loaded; globals retained.\n");
                        }else if(tutorial->scene.scene==6&&tutorial->pending_frame_index==2){
                            if(!application_area2b_to_between(globals,front,tutorial,&input,"romfs:/frontend.rgba")){printf("\x1b[22;1HAREA2-B completion failed; kept.\n");rules_failed=true;}
                        }else if(tutorial->scene.scene==7&&tutorial->pending_frame_index==2){
                            if(!application_area3_to_between(globals,front,tutorial,&input,"romfs:/frontend.rgba")){printf("\x1b[22;1HAREA3 completion failed; kept.\n");rules_failed=true;}
                        }else if(tutorial->scene.scene==8&&tutorial->pending_frame_index==9){
                            if(!application_area4a_to_area4b(globals,tutorial,&input,"romfs:/area4b-initial.bin","romfs:/area4b.rgba")){printf("\x1b[22;1HAREA4-B load failed; previous kept.\n");rules_failed=true;}
                        }else if(tutorial->scene.scene==9&&tutorial->pending_frame_index==10){
                            if(!application_area4b_to_area4c(globals,tutorial,&input,"romfs:/area4c-initial.bin","romfs:/area4c.rgba")){printf("\x1b[22;1HAREA4-C load failed; previous kept.\n");rules_failed=true;}
                        }else if(tutorial->scene.scene==10&&tutorial->pending_frame_index==2){
                            if(!application_area4c_to_between(globals,front,tutorial,&input,"romfs:/frontend.rgba")){printf("\x1b[22;1HAREA4 completion failed; previous kept.\n");rules_failed=true;}
                        }else if((tutorial->scene.scene==8||tutorial->scene.scene==9)&&tutorial->pending_frame_index==29){
                            if(!application_area4_to_title(globals,front,tutorial,&input,"romfs:/frontend.rgba")){printf("\x1b[22;1HAREA4 title failed; kept.\n");rules_failed=true;}
                        }else if(tutorial->scene.scene==5&&tutorial->pending_frame_index==29){
                            if(!application_area2a_to_title(globals,front,tutorial,&input,"romfs:/frontend.rgba")){printf("\x1b[22;1HAREA2 title entry failed; previous kept.\n");rules_failed=true;}
                        }else if(wf_stage_profile(tutorial->scene.scene)&&(tutorial->pending_frame_index==2||tutorial->pending_frame_index==29||tutorial->pending_frame_index==31)){
                            if(!application_batch_front(globals,front,tutorial,&input,"romfs:/frontend.rgba")){printf("\x1b[22;1HStage front handoff failed; kept.\n");rules_failed=true;}
                        }else if(wf_stage_profile(tutorial->scene.scene)&&wf_stage_profile(tutorial->pending_frame_index)){
                            char data_path[96],art_path[96];
                            if(!stage_paths(wf_stage_profile(tutorial->pending_frame_index),data_path,sizeof(data_path),art_path,sizeof(art_path))||!application_batch_next(globals,tutorial,&input,data_path,art_path)){printf("\x1b[22;1HStage handoff failed; kept.\n");rules_failed=true;}
                        }else if(tutorial->pending_frame_index==1){
                            if(!application_tutorial_game_over(globals,menu,tutorial,&input)){printf("\x1b[22;1HTutorial menu entry failed; kept.\n");rules_failed=true;}else camera=false;
                        }else{printf("\x1b[22;1HScene %d destination %d pending.\n",tutorial->scene.scene,tutorial->pending_frame_index);scene_pending=true;}
                        accumulator=0;break;
                    }
                }else if(front->loaded){
                    if(!application_scene_step(&movement,&body,encounter,menu,map,front,globals,&input,direction,vertical,&checkpoint)){
                        printf("\x1b[22;1HFrontend scene %d rule %d failed.\n",front->scene,front->error_rule);rules_failed=true;accumulator=0;break;
                    }
                    if(!application_audio_commit(audio,&front->vm,false)){sound_status=WF_SOUND_COMMAND_ERROR;wf_audio_device_close(audio);audio=NULL;}
                    if(front->pending_frame_index>=0||front->ended){
                        if(front->ended){application_ended=true;}
                        else if(front->pending_frame_index==32||front->pending_frame_index==33||front->pending_frame_index==35||front->pending_frame_index==29||front->pending_frame_index==30||front->pending_frame_index==34||(front->scene==31&&front->pending_frame_index==0)){
                            if(!wf_scene_frontend_next(globals,front,&input)){printf("\x1b[22;1HFrontend entry failed; previous kept.\n");rules_failed=true;}
                        }else if(front->scene==29&&front->pending_frame_index==28){
                            if(!application_enter_tutorial(globals,tutorial,front,&input,"romfs:/tutorial-initial.bin","romfs:/tutorial.rgba")){printf("\x1b[22;1HTutorial entry failed; previous kept.\n");rules_failed=true;}else camera=false;
                        }else if((front->scene==34||front->scene==2)&&front->pending_frame_index==3){
                            if((!map_pixels&&!load("romfs:/map.rgba",&map_pixels,wf_map_bytes()))||!wf_scene_frontend_to_map(globals,map,front,&input)){printf("\x1b[22;1HNew-game map entry failed; kept.\n");rules_failed=true;}else{camera=false;wf_pixels_free(frontend_pixels);frontend_pixels=NULL;}
                        }else{printf("\x1b[22;1HScene %d pending. SELECT: reset.\n",front->pending_frame_index);scene_pending=true;}
                        accumulator=0;break;
                    }
                }else if(map->loaded){
                    if(!active_scene_step(&movement,&body,encounter,menu,map,&input,direction,vertical,&checkpoint)){
                        printf("\x1b[22;1HMap rule %d failed; stopped.\n",map->error_rule);rules_failed=true;accumulator=0;break;
                    }
                    if(!application_audio_commit(audio,&map->vm,false)){sound_status=WF_SOUND_COMMAND_ERROR;wf_audio_device_close(audio);audio=NULL;}
                    if(map->pending_frame_index>=0||map->ended){
                        if(map->pending_frame_index==4){
                            if(!application_map_to_full_area1(globals,tutorial,map,&input,"romfs:/area1-initial.bin","romfs:/area1.rgba")){
                                printf("\x1b[22;1HAREA1 load failed; previous scene kept.\n");rules_failed=true;
                            }else{camera=false;printf("\x1b[22;1HFull AREA1 loaded; globals retained.    \n");}
                        }else if(map->pending_frame_index==5){
                            if(!application_map_to_full_area2a(globals,tutorial,map,&input,"romfs:/area2a-initial.bin","romfs:/area2a.rgba")){
                                printf("\x1b[22;1HAREA2-A load failed; previous kept.\n");rules_failed=true;
                            }else{camera=false;printf("\x1b[22;1HFull AREA2-A loaded; globals retained.\n");}
                        }else if(map->pending_frame_index==7){
                            if(!application_map_to_full_area3(globals,tutorial,map,&input,"romfs:/area3-initial.bin","romfs:/area3.rgba")){
                                printf("\x1b[22;1HAREA3 load failed; previous kept.\n");rules_failed=true;
                            }else{camera=false;printf("\x1b[22;1HFull AREA3 loaded; globals retained.\n");}
                        }else if(map->pending_frame_index==8){
                            if(!application_map_to_full_area4a(globals,tutorial,map,&input,"romfs:/area4a-initial.bin","romfs:/area4a.rgba")){
                                printf("\x1b[22;1HAREA4-A load failed; map kept.\n");rules_failed=true;
                            }else{camera=false;printf("\x1b[22;1HFull AREA4-A loaded; globals retained.\n");}
                        }else if(wf_stage_profile(map->pending_frame_index)){
                            char data_path[96],art_path[96];
                            if(!stage_paths(wf_stage_profile(map->pending_frame_index),data_path,sizeof(data_path),art_path,sizeof(art_path))||!application_map_to_batch(globals,tutorial,map,&input,data_path,art_path)){printf("\x1b[22;1HStage map handoff failed; kept.\n");rules_failed=true;}else camera=false;
                        }else{printf("\x1b[22;1HArea scene %d pending. SELECT: reset.\n",map->pending_frame_index);scene_pending=true;}
                        accumulator=0;break;
                    }
                }else if(menu->loaded){
                    if(!active_scene_step(&movement,&body,encounter,menu,map,&input,direction,vertical,&checkpoint)){
                        printf("\x1b[22;1HMenu rule %d failed; stopped.\n",menu->error_rule);rules_failed=true;accumulator=0;break;
                    }
                    if(!application_audio_commit(audio,&menu->vm,false)){sound_status=WF_SOUND_COMMAND_ERROR;wf_audio_device_close(audio);audio=NULL;}
                    if(menu->pending_frame_index>=0||menu->ended){
                        if(menu->pending_frame_index==3){
                            if((!map_pixels&&!load("romfs:/map.rgba",&map_pixels,wf_map_bytes()))||!wf_scene_menu_to_map(globals,map,menu,&input,0)){
                                printf("\x1b[22;1HMap entry failed; previous menu kept.\n");rules_failed=true;
                            }else{camera=false;printf("\x1b[22;1HOriginal map loaded.                    \n");}
                        }else if(menu->pending_frame_index==0){
                            if((!frontend_pixels&&!load("romfs:/frontend.rgba",&frontend_pixels,wf_frontend_bytes()))||!wf_scene_menu_to_frontend(globals,front,menu,&input,0)){printf("\x1b[22;1HStartup entry failed; previous kept.\n");rules_failed=true;}
                            else{camera=false;printf("\x1b[22;1HOriginal startup loaded.                \n");}
                        }else{printf("\x1b[22;1HNext scene %d pending. SELECT: reset.\n",menu->pending_frame_index);scene_pending=true;}
                        accumulator=0;break;
                    }
                }else if(camera) {
                    cx+=direction*4;
                    cy-=vertical*4;
                } else {
                    if(!wf_gold_window(&encounter->gold,clamp(cx,0,WORLD_W-320),clamp(cy,100,WORLD_H-200),320,200)||!wf_revival_window(&encounter->revival,clamp(cx,0,WORLD_W-320),clamp(cy,100,WORLD_H-200),320,200)||!wf_player_death_camera(&encounter->player_death,clamp(cx,0,WORLD_W-320),clamp(cy,100,WORLD_H-200))){
                        rules_failed=true;accumulator=0;break;
                    }
                    if(!active_scene_step(&movement,&body,encounter,menu,map,&input,direction,vertical,&checkpoint)) {
                        printf("\x1b[22;1HRule %d failed; simulation stopped.\n",movement.error_rule);
                        rules_failed=true;accumulator=0;break;
                    }
                    if(!application_audio_commit(audio,&movement.vm,true)){sound_status=WF_SOUND_COMMAND_ERROR;wf_audio_device_close(audio);audio=NULL;}
                    movement_player(&player,&movement);
                    cx=(int)player.x-160;cy=(int)player.y-145;
                    if(encounter->player_death.pending_frame_handle>=0){
                        if(!wf_scene_death_to_menu(globals,menu,&movement,&encounter->player_death,&input)){
                            printf("\x1b[22;1HMenu entry failed; stopped.\n");rules_failed=true;
                        }else{camera=false;printf("\x1b[22;1HContinue menu loaded.                \n");}
                        accumulator=0;break;
                    }
                }
                wf_input_clear_edges(&input);ticks++;accumulator-=0.02f;
                application_audio_service(&audio,&sound_status); /* Between catch-up ticks, not after the whole batch. */
            }
            unsigned step_ms=(unsigned)(osGetTime()-step_begin);
            application_audio_service(&audio,&sound_status);
            if(persistence&&persistence->ready){
                WfDiskResult saved=wf_persistence_poll(persistence,&checkpoint,now,previous_front!=(front->loaded?front->scene:-1)||application_ended);
                if(saved!=WF_DISK_CLEAN&&saved!=WF_DISK_WAITING)disk_status=saved;
            }
            int current_resume_scene=tutorial->scene.loaded?tutorial->scene.scene:map->loaded?3:0;
            if(!rules_failed&&resume_disk&&resume_disk->ready&&now>=resume_retry&&current_resume_scene&&(current_resume_scene!=resume_scene||now-resume_disk->last_save>=30000)){
                WfDiskResult saved=application_save_run(resume_disk,tutorial,map,globals,&checkpoint,now);
                if(saved==WF_DISK_SAVED){resume_scene=current_resume_scene;bottom.has_save=true;}
                else if(saved!=WF_DISK_CLEAN)resume_retry=now+5000;
            }
            cx=clamp(cx,0,WORLD_W-320);cy=clamp(cy,100,WORLD_H-200);
            u64 draw_begin=osGetTime();
            render(&player,cx,cy,ticks,!camera && direction!=0);
            unsigned draw_ms=(unsigned)(osGetTime()-draw_begin);drawn++;application_audio_service(&audio,&sound_status);
            if(render_failed){if(!rules_failed){int scene=tutorial->scene.loaded?tutorial->scene.scene:front->loaded?front->scene:map->loaded?3:menu->loaded?1:-1;printf("\x1b[22;1H\x1b[KScene %d render failed; stopped.\n",scene);}rules_failed=true;accumulator=0;}
            if(now>=nextStats&&bottom.mode!=WF_UI_HIDDEN) {
                u64 measured=osGetTime(),window=measured-fps_since;
                printf("\x1b[15;1HFPS:%2u step:%3ums draw:%3ums    ",window?(unsigned)(drawn*1000u/window):0,step_ms,draw_ms);
                printf("\x1b[16;1HVM avg:%3ums max:%3ums ticks:%u       ",vm_ticks?vm_ms/vm_ticks:0,vm_max_ms,vm_ticks);
                fps_since=measured;drawn=0;
                printf("\x1b[17;1HMode: %-12s\n",tutorial->scene.loaded?(tutorial->scene.scene==28?"TUTORIAL":"GAMEPLAY"):front->loaded?"STARTUP":map->loaded?"MAP":menu->loaded?"CONTINUE MENU":camera?"FREE CAMERA":"PLAY");
                if(tutorial->scene.loaded){printf("Scene: %3d  time:%5u ms\nNext scene: %3d\n                        \n",tutorial->scene.scene,(unsigned)tutorial->scene.vm.time_ms,tutorial->pending_frame_index);}
                else if(front->loaded){printf("Scene: %3d  time:%5u ms\nNext scene: %3d\n                        \n",front->scene,(unsigned)front->vm.time_ms,front->pending_frame_index);}
                else if(map->loaded){
                    int mx=0,my=0;wf_map_camera(map,&mx,&my);printf("Map camera: %3d,%3d\nNext scene: %3d    \n                          \n",mx,my,map->pending_frame_index);
                }else if(!menu->loaded){
                    printf("X:%4d Y:%4d    \nGround: %-3s\n",(int)player.x,(int)player.y,player.grounded?"yes":"no");
                    for(size_t i=0;i<movement.vm.count;i++)if(movement.vm.entities[i].object==12)
                        printf("Life: %2d %-15s\n",(int)movement.vm.entities[i].counter,encounter->player_death.game_over?"GAME OVER":encounter->player_death.started?"DEATH":"");
                }else{
                    printf("Menu time: %5u ms\nNext scene: %3d    \n",(unsigned)menu->vm.time_ms,menu->pending_frame_index);
                    for(size_t i=0;i<menu->vm.count;i++)if(menu->entities[i].object==36)
                        printf("Continues: %2d                \n",(int)menu->entities[i].counter);
                }
                nextStats=now+1000;
                printf("\x1b[23;1HSD: %-32s",wf_disk_result_name(disk_status));
                printf("\x1b[24;1HSound: %-30s",wf_sound_result_name(sound_status));
            }
            if(rules_failed){wf_audio_device_reset(audio);bottom.mode=WF_UI_MENU;bottom.in_game=false;bottom.error=true;bottom.error_scene=tutorial->scene.loaded?tutorial->scene.scene:front->loaded?front->scene:map->loaded?3:menu->loaded?1:-1;bottom.error_rule=tutorial->scene.loaded?tutorial->error_rule:front->loaded?front->error_rule:map->loaded?map->error_rule:menu->loaded?menu->error_rule:movement.error_rule;bottom.dirty=true;bottom_backlight(true,&platform);bottom_menu_draw(&bottom,resume_disk,tutorial);}
            gfxFlushBuffers();gfxSwapBuffers();gspWaitForVBlank();
        }
        if(bottom.in_game&&!rules_failed&&resume_disk&&resume_disk->ready){
            WfDiskResult saved=application_save_run(resume_disk,tutorial,map,globals,&checkpoint,osGetTime());
            while(saved!=WF_DISK_SAVED&&saved!=WF_DISK_CLEAN&&aptMainLoop()){
                bottom_backlight(true,&platform);consoleClear();printf("Save failed: %s\nA: retry\nB: exit without saving\n",wf_disk_result_name(saved));gfxFlushBuffers();gfxSwapBuffers();hidScanInput();u32 keys=hidKeysDown();if(keys&KEY_B)break;if(keys&KEY_A)saved=application_save_run(resume_disk,tutorial,map,globals,&checkpoint,osGetTime());gspWaitForVBlank();
            }
        }
    }
    if(persistence&&persistence->ready&&checkpoint.entries&&checkpoint.dirty){
        WfDiskResult saved=wf_persistence_poll(persistence,&checkpoint,osGetTime(),true);
        if(saved!=WF_DISK_SAVED&&saved!=WF_DISK_UNCHANGED&&saved!=WF_DISK_CLEAN)printf("\nSD exit write failed: %s\n",wf_disk_result_name(saved));
    }
    free(persistence);
    if(startup_save){wf_resume_free(startup_save);free(startup_save);}free(resume_disk);
    wf_platform_exit(&platform);
    wf_audio_device_close(audio);
    free(world);free(sky);free(hero);free(body_pixels);free(grass_pixels);free(death_pixels);free(gold_pixels);free(revival_pixels);free(player_death_pixels);wf_pixels_free(continue_menu_pixels);
    wf_movement_free(&movement);
    free(encounter);
    free(menu);
    free(map);free(globals);wf_pixels_free(map_pixels);
    free(front);wf_pixels_free(frontend_pixels);free(checkpoint_entries);
    if(tutorial)wf_tutorial_free(tutorial);
    free(tutorial);wf_pixels_free(tutorial_pixels);
    if(R_SUCCEEDED(rc)) romfsExit();
    gfxExit();return 0;
}
#endif
