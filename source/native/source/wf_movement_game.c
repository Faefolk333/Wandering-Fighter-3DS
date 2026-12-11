#include "wf_movement_game.h"
#include "movement_rules.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static bool read_bytes(FILE *f,void *p,size_t n){return fread(p,1,n,f)==n;}
static bool u32(FILE *f,uint32_t *value) {
    unsigned char b[4];if(!read_bytes(f,b,4))return false;
    *value=(uint32_t)b[0]|((uint32_t)b[1]<<8)|((uint32_t)b[2]<<16)|((uint32_t)b[3]<<24);return true;
}
static bool i32(FILE *f,int *value){uint32_t v;if(!u32(f,&v))return false;*value=(int32_t)v;return true;}
static bool real(FILE *f,double *value) {
    unsigned char bytes[8];uint64_t bits=0;
    if(sizeof(double)!=8 || !read_bytes(f,bytes,8))return false;
    for(unsigned i=0;i<8;i++)bits|=(uint64_t)bytes[i]<<(i*8);
    memcpy(value,&bits,8);return isfinite(*value);
}
static bool read_mask(FILE *f,WfMask *mask) {
    uint32_t bytes;
    if(!i32(f,&mask->x) || !i32(f,&mask->y) || !i32(f,&mask->width) || !i32(f,&mask->height) || !u32(f,&bytes))return false;
    if(mask->width<0 || mask->height<0 || mask->width>32768 || mask->height>32768 || bytes>16*1024*1024)return false;
    mask->stride=((size_t)mask->width+7)/8;
    if(mask->stride*(size_t)mask->height!=bytes)return false;
    unsigned char *pixels=malloc(bytes?bytes:1);if(!pixels)return false;
    mask->pixels=pixels;return read_bytes(f,pixels,bytes);
}
void wf_movement_free(WfMovementGame *game) {
    if(!game)return;
    if(game->owned_masks)for(size_t i=0;i<game->vm.count;i++)free((void *)game->owned_masks[i]);
    if(game->vm.background)for(size_t i=0;i<game->vm.background_count;i++)free((void *)game->vm.background[i].pixels);
    free(game->owned_masks);free(game->vm.entities);free((void *)game->vm.background);free(game->bindings);
    memset(game,0,sizeof(*game));game->hero=-1;game->mode=-1;
}
bool wf_movement_load(WfMovementGame *game,const char *path) {
    if(!game || !path)return false;
    FILE *f=fopen(path,"rb");if(!f)return false;
    WfMovementGame next={.hero=-1,.mode=-1};unsigned char magic[4];uint32_t count,backgrounds,bindings;
    bool ok=read_bytes(f,magic,4) && (memcmp(magic,"WFM1",4)==0 || memcmp(magic,"WFM2",4)==0) && u32(f,&count) && u32(f,&backgrounds) && u32(f,&bindings);
    bool extended=ok&&memcmp(magic,"WFM2",4)==0;
    if(!ok || !count || count>WF_VM_MAX_ENTITIES || backgrounds>4096 || bindings>count)goto fail;
    next.vm.count=count;next.vm.background_count=backgrounds;next.binding_count=bindings;
    next.vm.capacity=WF_VM_MAX_ENTITIES;
    next.vm.entities=calloc(next.vm.capacity,sizeof(WfVmEntity));next.vm.background=calloc(backgrounds?backgrounds:1,sizeof(WfMask));
    next.bindings=calloc(bindings?bindings:1,sizeof(WfMovementBinding));
    next.owned_masks=calloc(next.vm.capacity,sizeof(*next.owned_masks));
    if(!next.vm.entities || !next.vm.background || !next.bindings || !next.owned_masks)goto fail;
    for(size_t i=0;i<count;i++) {
        WfVmEntity *e=&next.vm.entities[i];uint32_t qualifiers;
        if(!i32(f,&e->object) || e->object<0 || e->object>=32768 || !real(f,&e->x) || !real(f,&e->y))goto fail;
        for(unsigned j=0;j<32;j++)if(!real(f,&e->values[j]))goto fail;
        if(!u32(f,&qualifiers) || qualifiers>8)goto fail;
        e->qualifier_count=qualifiers;
        for(unsigned j=0;j<qualifiers;j++) {
            uint32_t qualifier;if(!u32(f,&qualifier) || qualifier>=32768)goto fail;
            e->qualifiers[j]=(unsigned)qualifier;
        }
        bool mask_ok=read_mask(f,&e->mask);
        next.owned_masks[i]=e->mask.pixels;
        if(!mask_ok)goto fail;
        if(extended){
            uint32_t bounded;
            if(!u32(f,&bounded)||bounded>1||!real(f,&e->counter)||
               !real(f,&e->counter_min)||!real(f,&e->counter_max)||
               !i32(f,&e->paragraph)||e->paragraph<0)goto fail;
            e->counter_bounded=bounded!=0;
            if(e->counter_bounded&&(e->counter_min>e->counter_max||
               e->counter<e->counter_min||e->counter>e->counter_max))goto fail;
        }
        e->mask_offset_x=e->mask.x;e->mask_offset_y=e->mask.y;e->alive=true;
        if(e->object==80){if(next.hero!=-1)goto fail;next.hero=(int)i;}
        if(e->object==82)next.mode=(int)i;
    }
    for(size_t i=0;i<backgrounds;i++)if(!read_mask(f,&((WfMask *)next.vm.background)[i]))goto fail;
    for(size_t i=0;i<bindings;i++) {
        WfMovementBinding *b=&next.bindings[i];
        if(!i32(f,&b->entity) || b->entity<0 || (size_t)b->entity>=count || !i32(f,&b->dx) || !i32(f,&b->dy))goto fail;
    }
    if(next.hero<0 || next.mode<0 || fgetc(f)!=EOF || ferror(f))goto fail;
    fclose(f);wf_movement_free(game);*game=next;return true;
fail:
    fclose(f);wf_movement_free(&next);return false;
}
bool wf_movement_step(WfMovementGame *game,int direction,bool jump_pressed) {
    return wf_movement_step_input(game,direction,0,jump_pressed,false,false);
}
bool wf_movement_step_input(WfMovementGame *game,int direction,int vertical,bool jump_pressed,bool attack_pressed,bool guard_pressed) {
    if(!wf_movement_begin(game,direction,vertical,jump_pressed,attack_pressed,guard_pressed)||!wf_movement_rules(game,0,2047))return false;
    game->vm.time_ms+=20;return true;
}
bool wf_movement_begin(WfMovementGame *game,int direction,int vertical,bool jump_pressed,bool attack_pressed,bool guard_pressed) {
    if(!game || game->hero<0 || direction < -1 || direction > 1 || vertical < -1 || vertical > 1)return false;
    WfVm *vm=&game->vm;WfVmEntity *hero=&vm->entities[game->hero];
    for(size_t i=0;i<game->binding_count;i++) {
        WfMovementBinding b=game->bindings[i];
        vm->entities[b.entity].x=hero->x+b.dx;vm->entities[b.entity].y=hero->y+b.dy;
    }
    memset(vm->keys,0,sizeof(vm->keys));memset(vm->pressed_keys,0,sizeof(vm->pressed_keys));
    unsigned key=direction>0?39:37;
    if(direction)vm->keys[key/32]|=UINT32_C(1)<<(key%32);
    key=vertical>0?38:40;
    if(vertical)vm->keys[key/32]|=UINT32_C(1)<<(key%32);
    if(jump_pressed)vm->pressed_keys[0]|=UINT32_C(1)<<16;
    if(attack_pressed)vm->pressed_keys[0]|=UINT32_C(1)<<17;
    if(guard_pressed)vm->pressed_keys[0]|=UINT32_C(1)<<13;
    vm->input=(WfInput){.direction=8,.attached=true};
    return true;
}
bool wf_movement_rules(WfMovementGame *game,int first,int last){
    WfVm *vm=&game->vm;
    for(size_t i=0;i<sizeof(original_rules)/sizeof(original_rules[0]);i++)if(original_rules[i].original_index>=first&&original_rules[i].original_index<=last&&wf_rule_execute(vm,&original_rules[i])<0) {
        game->error_rule=original_rules[i].original_index;return false;
    }
    return true;
}
