#include "wf_combat.h"
#include "combat_rules.h"
#include <string.h>
static void mirror(WfVm *vm,const WfBody *body){
    for(size_t i=0;i<vm->count;i++)if(vm->entities[i].object>=76&&vm->entities[i].object<=79){
        WfVmEntity *e=vm->entities+i;const WfBodyPart *p=body->parts+(e->object-76);
        e->x=p->x;e->y=p->y;e->animation=p->animation.animation;
        e->frame=p->animation.frame;e->animation_finished=p->animation.finished;
    }
}
static bool rules(WfMovementGame *game,int first,int last){
    for(size_t i=0;i<sizeof(original_rules)/sizeof(original_rules[0]);i++){
        const WfRule *rule=original_rules+i;
        if(rule->original_index<first||rule->original_index>last)continue;
        if(wf_rule_execute(&game->vm,rule)<0){game->error_rule=rule->original_index;return false;}
    }
    return true;
}
bool wf_combat_step_with_phase(WfMovementGame *game,WfBody *body,int horizontal,int vertical,
                    bool jump_pressed,bool attack_pressed,bool guard_pressed,
                    bool jump_held,bool attack_held,bool guard_held,WfCombatPhase phase,void *context){
    if(!body||!game||!game->vm.entities||game->hero<0||(size_t)game->hero>=game->vm.count||horizontal < -1||horizontal > 1||vertical < -1||vertical > 1)return false;
    /* 1188 destroys the parent and visible body helpers. Do not ask the body
     * scheduler to resolve a dead parent, or run completion/input rules on it. */
    if(!game->vm.entities[game->hero].alive){
        if(!phase)return false;
        game->vm.sample_count=0;
        memset(game->vm.keys,0,sizeof(game->vm.keys));memset(game->vm.pressed_keys,0,sizeof(game->vm.pressed_keys));
        if(!phase(game,body,context))return false;
        game->vm.time_ms+=20;return true;
    }
    if(!wf_movement_begin(game,horizontal,vertical,jump_pressed,attack_pressed,guard_pressed))return false;
    WfVm *vm=&game->vm;vm->sample_count=0;
    if(jump_held)vm->keys[0]|=UINT32_C(1)<<16;
    if(attack_held)vm->keys[0]|=UINT32_C(1)<<17;
    if(guard_held)vm->keys[0]|=UINT32_C(1)<<13;
    if(!wf_movement_rules(game,68,218)||!wf_body_rules(body,vm))return false;
    mirror(vm,body);
    if(!rules(game,866,875)||!wf_body_hitbox(body,vm)||!wf_movement_rules(game,1218,1241))return false;
    if(phase&&!phase(game,body,context))return false;
    if(!vm->entities[game->hero].alive){vm->time_ms+=20;return true;}
    if(!rules(game,1543,1567)||!wf_movement_rules(game,1595,1595))return false;
    if(!wf_body_advance(body))return false;
    mirror(vm,body);vm->time_ms+=20;return true;
}
bool wf_combat_step(WfMovementGame *game,WfBody *body,int horizontal,int vertical,
                    bool jump_pressed,bool attack_pressed,bool guard_pressed,
                    bool jump_held,bool attack_held,bool guard_held){
    return wf_combat_step_with_phase(game,body,horizontal,vertical,jump_pressed,attack_pressed,guard_pressed,
                                    jump_held,attack_held,guard_held,NULL,NULL);
}
