#ifndef WF_ENEMY_HITS_H
#define WF_ENEMY_HITS_H
#include "wf_movement_game.h"
#include "wf_body.h"
#include "wf_contacts.h"
typedef struct {WfContactState grass;} WfEnemyHits;
/* Explicit AREA 1 weapon/grass-enemy slice. Call after helper positioning,
 * before animation advancement. No AI, death/spawn or HUD rendering yet.
 * Use enemy-hit-scene.bin, not the movement-only export. Reload must also
 * zero WfEnemyHits, since contact flags address stable entity slots. */
bool wf_enemy_hits_step(WfMovementGame *game,const WfBody *body,WfEnemyHits *hits);
#endif
