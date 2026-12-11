#ifndef WF_SCENE_FLOW_H
#define WF_SCENE_FLOW_H
#include "wf_scene_globals.h"
#include "wf_map.h"
#include "wf_continue_menu.h"
#include "wf_grass_encounter.h"
#include "wf_frontend.h"
#include "wf_tutorial.h"
/* Explicit shape guards for manifest-driven full-scene adapters. */
bool wf_scene_full_to_menu(WfSceneGlobals *g,WfContinueMenu *menu,WfTutorial *area,WfInput *input,int scene,size_t initial,size_t capacity);
bool wf_scene_full_to_title(WfSceneGlobals *g,WfFrontEnd *front,WfTutorial *area,WfInput *input,int scene,size_t initial,size_t capacity);
bool wf_scene_full_to_between(WfSceneGlobals *g,WfFrontEnd *front,WfTutorial *area,WfInput *input,int scene,size_t initial,size_t capacity);
bool wf_scene_area12_to_ending(WfSceneGlobals *g,WfFrontEnd *front,WfTutorial *area,WfInput *input);
bool wf_scene_area4a_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,WfTutorial *area,WfInput *input);
bool wf_scene_area4b_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,WfTutorial *area,WfInput *input);
bool wf_scene_area4c_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,WfTutorial *area,WfInput *input);
bool wf_scene_area4a_to_title(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input);
bool wf_scene_area4b_to_title(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input);
bool wf_scene_area4c_to_between(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input);
bool wf_scene_area1_to_between(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input);
bool wf_scene_area2a_to_title(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input);
bool wf_scene_area2a_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,WfTutorial *area,WfInput *input);
bool wf_scene_area2b_to_between(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input);
bool wf_scene_area2b_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,WfTutorial *area,WfInput *input);
bool wf_scene_area3_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,WfTutorial *area,WfInput *input);
bool wf_scene_area3_to_between(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *area,WfInput *input);
/* Fresh AREA1-slice association is derived from original map branch29.
 * Original missing credit36 default stays zero; this is NOT a startup loader. */
bool wf_scene_boot_area1(WfSceneGlobals *globals,WfVm *vm);
bool wf_scene_death_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,const WfMovementGame *game,const WfPlayerDeath *death,WfInput *input);
bool wf_scene_menu_to_map(WfSceneGlobals *globals,WfMap *map,WfContinueMenu *menu,WfInput *input,int music_handle);
bool wf_scene_menu_to_frontend(WfSceneGlobals *globals,WfFrontEnd *front,WfContinueMenu *menu,WfInput *input,int music_handle);
bool wf_scene_frontend_next(WfSceneGlobals *globals,WfFrontEnd *front,WfInput *input);
/* Title -> tutorial and tutorial -> original new-game. Unreleased main uses
 * the full1562-event profile, with shared named alterables and coherent capture.
 * Older profiles keep strict duplicate rejection. Scene/asset handoff, natural
 * demonstration, skip, 400x240/BGR and subsequent map entry are host-tested. */
bool wf_scene_frontend_to_tutorial(WfSceneGlobals *globals,WfTutorial *tutorial,WfFrontEnd *front,WfInput *input,const char *path);
bool wf_scene_tutorial_to_frontend(WfSceneGlobals *globals,WfFrontEnd *front,WfTutorial *tutorial,WfInput *input);
/* Actual full tutorial GameOver request raw28 -> original continue menu1.
 * Capture the complete large-scene store; no credit or respawn is granted. */
bool wf_scene_tutorial_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,WfTutorial *tutorial,WfInput *input);
/* Full AREA1 source context, same complete-store original GameOver handoff. */
bool wf_scene_area1_to_menu(WfSceneGlobals *globals,WfContinueMenu *menu,WfTutorial *area,WfInput *input);
/* Only original completed initialization34 -> raw4/map3; never skips tutorial28. */
bool wf_scene_frontend_to_map(WfSceneGlobals *globals,WfMap *map,WfFrontEnd *front,WfInput *input);
/* Only real map -> AREA1 is loaded. Other original destinations stay pending.
 * Every allocation/load/restore/prime succeeds BEFORE replacing any old state. */
bool wf_scene_map_to_area1(WfSceneGlobals *globals,WfMovementGame *game,WfBody *body,WfGrassEncounter *encounter,WfMap *map,WfInput *input,const char *path);
#endif
