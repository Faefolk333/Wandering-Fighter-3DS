#ifndef WF_GRASS_ENCOUNTER_H
#define WF_GRASS_ENCOUNTER_H
#include "wf_enemy_hits.h"
#include "wf_grass_death.h"
#include "wf_gold.h"
#include "wf_player_hurt.h"
#include "wf_revival.h"
#include "wf_player_death.h"
typedef struct {WfGrass grass;WfEnemyHits hits;WfGrassDeaths deaths;WfGold gold;WfPlayerHurt hurt;WfRevival revival;WfPlayerDeath player_death;} WfGrassEncounter;
/* AREA 1 phase after body helper placement/input rules, before animation end.
 * Gold pickup and hero injury are optional explicit projections, not full
 * original event ordering. Immediate grass death actions are included.
 * Optional no-potion death bypasses destroyed hero helpers; survivors continue
 * their existing animation slices. Scene-handle resolution/loading, other
 * enemies, automatic animation restoration and hardware audio remain separate. */
bool wf_grass_encounter_step(WfMovementGame *game,const WfBody *body,WfGrassEncounter *encounter);
#endif
