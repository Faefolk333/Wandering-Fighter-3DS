#include "wf_tutorial_display.h"
#include "wf_pixels.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
typedef struct {int object,kind;bool local;int effect,value,w,h,display,paragraphs;const int *frames;size_t count;} TutorialDisplayObject;
typedef struct {int object,paragraph,image;} TutorialParagraph;
typedef struct {int image,x,y;} TutorialBackdrop;
typedef struct {const TutorialDisplaySprite *sprite;int x,y;uint8_t opacity;} DrawCommand;
#ifndef WF_SCENE_DISPLAY_DATA
#define WF_SCENE_DISPLAY_DATA "tutorial_display_data.h"
#define WF_SCENE_INDEX 28
#define WF_SCENE_WIDTH 640
#define WF_SCENE_HEIGHT 800
#define WF_SCENE_INITIAL_COUNT 189
#endif
#ifndef WF_SCENE_CAPACITY
#define WF_SCENE_CAPACITY WF_VM_LARGE_MAX_ENTITIES
#endif
#include WF_SCENE_DISPLAY_DATA
static const TutorialDisplayObject *object(int id){
#ifdef WF_RENDER_REFERENCE
    for(size_t i=0;i<sizeof(td_objects)/sizeof(td_objects[0]);i++)if(td_objects[i].object==id)return td_objects+i;
    return NULL;
#else
    size_t low=0,high=sizeof(td_objects)/sizeof(*td_objects);while(low<high){size_t middle=low+(high-low)/2;int found=td_objects[middle].object;if(found<id)low=middle+1;else if(found>id)high=middle;else return td_objects+middle;}return NULL;
#endif
}
#ifndef WF_RENDER_REFERENCE
/* Constant sprite descriptors only; collisions evict rather than alias.
 *512 ARM bytes per profile, including arbitrary paragraph/backdrop handles. */
static struct {int image;const TutorialDisplaySprite *sprite;} display_cache[64];
#endif
const TutorialDisplaySprite *wf_tutorial_display_sprite(int image){
#ifndef WF_RENDER_REFERENCE
    unsigned bucket=((uint32_t)image*UINT32_C(2654435761))>>26;
    if(display_cache[bucket].sprite&&display_cache[bucket].image==image)return display_cache[bucket].sprite;
#endif
    for(size_t i=0;i<sizeof(td_sprites)/sizeof(td_sprites[0]);i++)if(td_sprites[i].image==image){
#ifndef WF_RENDER_REFERENCE
        display_cache[bucket].image=image;display_cache[bucket].sprite=td_sprites+i;
#endif
        return td_sprites+i;
    }return NULL;
}
size_t wf_tutorial_display_bytes(void){return TUTORIAL_RGBA_BYTES;}
static bool coordinates(const WfVmEntity *e){return e&&isfinite(e->x)&&isfinite(e->y)&&e->x>=-100000&&e->x<=100000&&e->y>=-100000&&e->y<=100000;}
bool wf_tutorial_camera(const WfTutorial *t,int *x,int *y){
    if(!t||!x||!y||!t->scene.loaded||t->scene.scene!=WF_SCENE_INDEX||t->scene.width!=WF_SCENE_WIDTH||t->scene.height!=WF_SCENE_HEIGHT||!isfinite(t->camera_x)||!isfinite(t->camera_y)||t->camera_x < -100000||t->camera_x>100000||t->camera_y < -100000||t->camera_y>100000)return false;
    int left=(int)(t->camera_x-160),top=(int)(t->camera_y-100);*x=left<0?0:left>WF_SCENE_WIDTH-320?WF_SCENE_WIDTH-320:left;*y=top<0?0:top>WF_SCENE_HEIGHT-200?WF_SCENE_HEIGHT-200:top;return true;
}
bool wf_tutorial_counter_glyphs(const WfVmEntity *e,WfTutorialGlyph *out,size_t capacity,size_t *count){
    if(!coordinates(e)||!out||!count||!isfinite(e->counter)||!e->counter_bounded||!isfinite(e->counter_min)||!isfinite(e->counter_max)||e->counter_min>e->counter_max||e->counter<e->counter_min||e->counter>e->counter_max)return false;
    const TutorialDisplayObject *d=object(e->object);if(!d||d->kind!=7)return false;
    WfTutorialGlyph next[11];size_t used=0;
    if(d->display==1){
        if(e->counter < -999999999||e->counter>999999999||floor(e->counter)!=e->counter)return false;
        char text[12];int length=snprintf(text,sizeof(text),"%d",(int)e->counter);if(length<=0||length>=12)return false;
        int right=(int)e->x;
        for(int i=length-1;i>=0;i--){int digit=text[i]=='-'?10:text[i]-'0';const TutorialDisplaySprite *s=wf_tutorial_display_sprite(d->frames[digit]);if(!s)return false;right-=s->w;next[used++]=(WfTutorialGlyph){s->image,right,(int)e->y-s->h};}
    }else if(d->display==4){
        double range=e->counter_max-e->counter_min,scaled=range<=0?0:(e->counter-e->counter_min)*(d->count-1)/range;
        if(!isfinite(range)||!isfinite(scaled)||scaled<0||scaled>=(double)d->count)return false;
        size_t index=(size_t)scaled;
        const TutorialDisplaySprite *s=wf_tutorial_display_sprite(d->frames[index]);if(!s)return false;next[used++]=(WfTutorialGlyph){s->image,(int)e->x-s->hx,(int)e->y-s->hy};
    }else return false;
    if(used>capacity)return false;
    memcpy(out,next,used*sizeof(*out));*count=used;return true;
}
bool wf_tutorial_display_bounds(const WfVmEntity *e,int image,WfRect *out){
    if(!coordinates(e)||!out)return false;
    const TutorialDisplayObject *d=object(e->object);if(!d)return false;WfRect bounds={(int)e->x,(int)e->y,d->w,d->h};
    if(d->kind==2){const TutorialDisplaySprite *s=wf_tutorial_display_sprite(image);if(!s)return false;bounds=(WfRect){(int)e->x-s->hx,(int)e->y-s->hy,s->w,s->h};}
    else if(d->kind==7&&d->display==1){WfTutorialGlyph glyphs[11];size_t count;if(!wf_tutorial_counter_glyphs(e,glyphs,11,&count))return false;bounds.width=bounds.height=0;for(size_t i=0;i<count;i++){const TutorialDisplaySprite *s=wf_tutorial_display_sprite(glyphs[i].image);bounds.width+=s->w;if(s->h>bounds.height)bounds.height=s->h;}bounds.x-=bounds.width;bounds.y-=bounds.height;}
    *out=bounds;return true;
}
static bool command(DrawCommand *commands,size_t *count,int image,int x,int y,uint8_t opacity){
    const TutorialDisplaySprite *s=wf_tutorial_display_sprite(image);if(!s||s->w<=0||s->h<=0||s->w>4096||s->h>4096||s->offset>TUTORIAL_RGBA_BYTES||(size_t)s->w*s->h*4>TUTORIAL_RGBA_BYTES-s->offset)return false;
    if(x>=320||y>=200||x+s->w<=0||y+s->h<=0)return true;
    if(*count>=4096)return false;
    commands[(*count)++]=(DrawCommand){s,x,y,opacity};return true;
}
bool wf_tutorial_render(const WfTutorial *t,const uint8_t *rgba,size_t rgba_bytes,uint8_t *rgb,size_t rgb_bytes){
    int cx,cy;if(!rgba||rgba_bytes!=TUTORIAL_RGBA_BYTES||!rgb||rgb_bytes!=(size_t)400*240*3||!wf_tutorial_camera(t,&cx,&cy)||!t->scene.vm.entities||!t->scene.kinds||!t->scene.visible||t->scene.vm.count<WF_SCENE_INITIAL_COUNT||t->scene.vm.count>WF_SCENE_CAPACITY||t->scene.vm.capacity!=WF_SCENE_CAPACITY)return false;
    WfPixels pixels;if(!wf_pixels_view(rgba,rgba_bytes,&pixels)||wf_pixels_alias(&pixels,rgb,rgb_bytes))return false;
    DrawCommand *commands=malloc(4096*sizeof(*commands)+320*200*3);if(!commands)return false;
    uint8_t *canvas=(uint8_t*)(commands+4096);size_t count=0;bool ok=true;
    for(size_t i=0;i<sizeof(td_backdrops)/sizeof(td_backdrops[0])&&ok;i++){const TutorialBackdrop *b=td_backdrops+i;ok=command(commands,&count,b->image,b->x-cx,b->y-cy,255);}
    size_t slots[WF_SCENE_CAPACITY];size_t used=0;
    for(size_t i=0;i<t->scene.vm.count&&ok;i++){
        const WfVmEntity *e=t->scene.vm.entities+i;const TutorialDisplayObject *d=object(e->object);
        if(!coordinates(e)||!d||t->scene.kinds[i]!=d->kind||t->scene.visible[i]>1){ok=false;break;}
        if(!e->alive||!t->scene.visible[i]||d->kind==32)continue;
        size_t at=used;while(at&&t->order[slots[at-1]]>t->order[i]){slots[at]=slots[at-1];at--;}slots[at]=i;used++;
    }
    for(size_t i=0;i<used&&ok;i++){
        size_t slot=slots[i];const WfVmEntity *e=t->scene.vm.entities+slot;const TutorialDisplayObject *d=object(e->object);bool local=d->local&&!t->full;int x=(int)e->x-(local?0:cx),y=(int)e->y-(local?0:cy);uint8_t opacity;
        /* Unsupported ink is never silently rendered as normal. Offscreen
         * templates may remain dormant; the original bounds decide visibility. */
        if(t->ink_override[slot])opacity=t->ink_opacity[slot];
        else if(!wf_object_ink_alpha(e->object,d->effect,d->value,&opacity)){WfRect b;if(!wf_tutorial_display_bounds(e,t->images[slot],&b)){ok=false;break;}b.x-=local?0:cx;b.y-=local?0:cy;if(b.x<320&&b.y<200&&b.x+b.width>0&&b.y+b.height>0)ok=false;continue;}
        if(d->kind==2){const TutorialDisplaySprite *s=wf_tutorial_display_sprite(t->images[slot]);if(!s){ok=false;break;}ok=command(commands,&count,s->image,x-s->hx,y-s->hy,opacity);}
        else if(d->kind==3){int image=-1;for(size_t p=0;p<sizeof(td_paragraphs)/sizeof(td_paragraphs[0]);p++)if(td_paragraphs[p].object==e->object&&td_paragraphs[p].paragraph==e->paragraph){image=td_paragraphs[p].image;break;}ok=command(commands,&count,image,x,y,opacity);}
        else if(d->kind==7){WfTutorialGlyph glyphs[11];size_t n=0;ok=wf_tutorial_counter_glyphs(e,glyphs,11,&n);for(size_t g=0;g<n&&ok;g++)ok=command(commands,&count,glyphs[g].image,glyphs[g].x-(local?0:cx),glyphs[g].y-(local?0:cy),opacity);}
        else ok=false;
    }
    for(size_t c=0;c<count&&ok;c++)ok=wf_pixels_sprite(&pixels,commands[c].sprite->offset,commands[c].sprite->w,commands[c].sprite->h);
    if(ok){
        /* Compose each original pixel once, then scale the final image. Each
         * nearest-neighbor output cell has identical alpha history, so this
         * preserves exact400x240 bytes while avoiding per-layer scaling. */
        memset(canvas,0,320*200*3);
        for(size_t c=0;c<count;c++){
            const DrawCommand *d=commands+c;const TutorialDisplaySprite *s=d->sprite;
            int left=d->x<0?0:d->x,top=d->y<0?0:d->y,right=d->x+s->w>320?320:d->x+s->w,bottom=d->y+s->h>200?200:d->y+s->h;
            for(int y=top;y<bottom;y++){
                const uint8_t *row=wf_pixels_row_span(&pixels,s->offset,s->w,s->h,y-d->y,left-d->x,right-left);
                for(int x=left;x<right;x++){
                    const uint8_t *pixel=row+(x-left)*4;if(!pixel[3])continue;
                    uint8_t *destination=canvas+(y*320+x)*3;
#ifndef WF_RENDER_REFERENCE
                    if(pixel[3]==255&&d->opacity==255){destination[0]=pixel[0];destination[1]=pixel[1];destination[2]=pixel[2];}
                    else
#endif
                    wf_blend_rgb(destination,pixel,d->opacity);
                }
            }
        }
#ifdef WF_RENDER_REFERENCE
        for(int y=0;y<240;y++){
            const uint8_t *row=canvas+(y*200/240)*320*3;
            for(int x=0;x<400;x++)memcpy(rgb+(y*400+x)*3,row+(x*320/400)*3,3);
        }
#else
        int previous=-1;
        for(int y=0;y<240;y++){
            int source_y=y*200/240;uint8_t *destination=rgb+y*1200;
            if(source_y==previous){memcpy(destination,destination-1200,1200);continue;}
            previous=source_y;const uint8_t *source=canvas+source_y*960;
            /* Exact floor(x*4/5): each four source pixels become five outputs.
             * Same nearest-neighbor mapping; no filtering or pixel changes. */
            for(int block=0;block<80;block++,source+=12,destination+=15){
                memcpy(destination,source,3);memcpy(destination+3,source,3);
                memcpy(destination+6,source+3,3);memcpy(destination+9,source+6,3);memcpy(destination+12,source+9,3);
            }
        }
#endif
    }
    free(commands);return ok;
}
