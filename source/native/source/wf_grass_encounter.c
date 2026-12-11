#include "wf_grass_encounter.h"
#include <stdlib.h>
#include <string.h>
bool wf_grass_encounter_step(WfMovementGame *game,const WfBody *body,WfGrassEncounter *encounter){
    if(!game||!body||!encounter||!game->vm.entities||!game->vm.capacity||
       game->vm.capacity>WF_VM_MAX_ENTITIES||game->vm.count>game->vm.capacity)return false;
    WfVm before=game->vm;
    WfVmEntity *entities=malloc(before.capacity*sizeof(*entities));
    WfGrassEncounter *saved=malloc(sizeof(*saved));
    if(!entities||!saved){free(entities);free(saved);return false;}
    memcpy(entities,before.entities,before.capacity*sizeof(*entities));*saved=*encounter;
    bool ok=true;
    bool living=!(encounter->player_death.enabled&&encounter->player_death.started);
    if(living&&encounter->hurt.enabled)ok=wf_player_hurt_before(game,&encounter->hurt);
    if(ok&&living&&encounter->gold.enabled&&!wf_gold_step(&game->vm,&encounter->gold)){
        game->error_rule=encounter->gold.error_rule;ok=false;
    }
    if(ok&&living&&encounter->revival.enabled)ok=wf_revival_step(game,&encounter->revival);
    if(ok&&encounter->player_death.enabled)ok=wf_player_death_step(game,&encounter->player_death);
    living=!(encounter->player_death.enabled&&encounter->player_death.started);
    if(ok&&living&&encounter->hurt.enabled)ok=wf_player_hurt_grass(game,&encounter->hurt);
    if(ok&&!wf_grass_rules(&encounter->grass,&game->vm)){game->error_rule=1292;ok=false;}
    if(ok&&living)ok=wf_enemy_hits_step(game,body,&encounter->hits);
    if(ok&&wf_grass_death_step(&game->vm,&encounter->deaths)<0){game->error_rule=1301;ok=false;}
    if(ok&&!wf_grass_advance(&encounter->grass,&game->vm)){game->error_rule=1292;ok=false;}
    if(ok&&!wf_grass_spawn_advance(&game->vm,&encounter->deaths)){game->error_rule=1301;ok=false;}
    if(ok&&encounter->gold.enabled&&!wf_gold_advance(&game->vm,&encounter->gold)){game->error_rule=1094;ok=false;}
    if(ok&&encounter->revival.enabled)ok=wf_revival_advance(game,&encounter->revival);
    if(ok&&encounter->player_death.enabled)ok=wf_player_death_advance(game,&encounter->player_death);
    if(!ok){
        memcpy(before.entities,entities,before.capacity*sizeof(*entities));
        game->vm=before;*encounter=*saved;
    }
    free(entities);free(saved);return ok;
}
