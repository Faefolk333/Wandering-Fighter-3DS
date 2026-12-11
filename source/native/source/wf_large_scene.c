#include "wf_large_scene.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static bool bytes(FILE *f,void *p,size_t count){return fread(p,1,count,f)==count;}
static bool u32(FILE *f,uint32_t *value){unsigned char b[4];if(!bytes(f,b,4))return false;*value=(uint32_t)b[0]|((uint32_t)b[1]<<8)|((uint32_t)b[2]<<16)|((uint32_t)b[3]<<24);return true;}
static bool i32(FILE *f,int *value){uint32_t v;if(!u32(f,&v))return false;*value=(int32_t)v;return true;}
static bool real(FILE *f,double *value){unsigned char b[8];uint64_t bits=0;if(sizeof(double)!=8||!bytes(f,b,8))return false;for(unsigned i=0;i<8;i++)bits|=(uint64_t)b[i]<<(8*i);memcpy(value,&bits,8);return isfinite(*value);}
static bool mask(FILE *f,WfMask *m,size_t *budget){
    uint32_t n;if(!i32(f,&m->x)||!i32(f,&m->y)||!i32(f,&m->width)||!i32(f,&m->height)||!u32(f,&n))return false;
    if(m->x < -100000||m->x>100000||m->y < -100000||m->y>100000||m->width<0||m->width>32768||m->height<0||m->height>32768||n>*budget)return false;
    m->stride=((size_t)m->width+7)/8;if(m->stride*(size_t)m->height!=n)return false;
    *budget-=n;unsigned char *p=malloc(n?n:1);if(!p)return false;m->pixels=p;return bytes(f,p,n);
}
void wf_large_scene_free(WfLargeScene *s){
    if(!s)return;
    if(s->owned_masks)for(size_t i=0;i<s->vm.capacity;i++)free((void *)s->owned_masks[i]);
    if(s->vm.background)for(size_t i=0;i<s->vm.background_count;i++)free((void *)s->vm.background[i].pixels);
    free(s->owned_masks);free(s->vm.entities);free((void *)s->vm.background);free(s->kinds);free(s->visible);free(s->resume_paths);memset(s,0,sizeof(*s));
}
bool wf_large_scene_load_capacity(WfLargeScene *s,const char *path,const WfSceneGlobals *globals,const WfInput *held,int index,int width,int height,size_t capacity){
    if(!s||!path||!held||held->direction>8||index<0||index>=36||width<320||width>32768||height<200||height>32768||(capacity!=WF_VM_LARGE_MAX_ENTITIES&&capacity!=WF_VM_SCENE_MAX_ENTITIES)||!wf_scene_globals_valid(globals))return false;
    FILE *f=fopen(path,"rb");if(!f)return false;WfLargeScene n={0};unsigned char magic[4];uint32_t count,backgrounds;size_t budget=16*1024*1024;
    if(!bytes(f,magic,4)||memcmp(magic,"WFL1",4)||!i32(f,&n.scene)||n.scene!=index||!i32(f,&n.width)||n.width!=width||!i32(f,&n.height)||n.height!=height||!u32(f,&count)||!count||count>capacity||!u32(f,&backgrounds)||backgrounds>4096)goto fail;
    n.vm.count=count;n.vm.capacity=capacity;n.vm.background_count=backgrounds;
    n.vm.entities=calloc(n.vm.capacity,sizeof(*n.vm.entities));n.vm.background=calloc(backgrounds?backgrounds:1,sizeof(*n.vm.background));
    n.owned_masks=calloc(n.vm.capacity,sizeof(*n.owned_masks));n.kinds=calloc(n.vm.capacity,1);n.visible=calloc(n.vm.capacity,1);
    if(!n.vm.entities||!n.vm.background||!n.owned_masks||!n.kinds||!n.visible)goto fail;
    for(size_t i=0;i<count;i++){
        WfVmEntity *e=n.vm.entities+i;uint32_t kind,visible,qualifiers,bounded;
        if(!i32(f,&e->object)||e->object<0||e->object>=32768||!u32(f,&kind)||(kind!=2&&kind!=3&&kind!=7&&kind!=32)||!u32(f,&visible)||visible>1||!real(f,&e->x)||!real(f,&e->y)||e->x < -100000||e->x>100000||e->y < -100000||e->y>100000)goto fail;
        n.kinds[i]=(uint8_t)kind;n.visible[i]=(uint8_t)visible;
        for(int j=0;j<32;j++)if(!real(f,&e->values[j]))goto fail;
        if(!u32(f,&qualifiers)||qualifiers>8)goto fail;
        e->qualifier_count=qualifiers;for(unsigned j=0;j<qualifiers;j++){uint32_t q;if(!u32(f,&q)||q>=32768)goto fail;e->qualifiers[j]=q;}
        if(!u32(f,&bounded)||bounded>1||bounded!=(kind==7)||!real(f,&e->counter)||!real(f,&e->counter_min)||!real(f,&e->counter_max)||!i32(f,&e->paragraph)||e->paragraph<0||!i32(f,&e->animation)||e->animation<0||!i32(f,&e->frame)||e->frame<0)goto fail;
        e->counter_bounded=bounded!=0;if(bounded&&(e->counter_min>e->counter_max||e->counter<e->counter_min||e->counter>e->counter_max))goto fail;
        bool ok=mask(f,&e->mask,&budget);n.owned_masks[i]=e->mask.pixels;if(!ok)goto fail;
        e->mask_offset_x=e->mask.x;e->mask_offset_y=e->mask.y;e->alive=true;
    }
    for(size_t i=0;i<backgrounds;i++)if(!mask(f,&((WfMask *)n.vm.background)[i],&budget))goto fail;
    if(fgetc(f)!=EOF||ferror(f)||!wf_scene_globals_restore_extended(globals,&n.vm))goto fail;
    fclose(f);n.vm.input=*held;wf_input_clear_edges(&n.vm.input);n.loaded=true;wf_large_scene_free(s);*s=n;return true;
fail:
    fclose(f);wf_large_scene_free(&n);return false;
}
bool wf_large_scene_load_for(WfLargeScene *s,const char *path,const WfSceneGlobals *globals,const WfInput *held,int index,int width,int height){return wf_large_scene_load_capacity(s,path,globals,held,index,width,height,WF_VM_LARGE_MAX_ENTITIES);}
bool wf_large_scene_load(WfLargeScene *s,const char *path,const WfSceneGlobals *globals,const WfInput *held){return wf_large_scene_load_for(s,path,globals,held,28,640,800);}
