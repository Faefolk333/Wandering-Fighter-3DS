#include "wf_presentation.h"
#include <stddef.h>
typedef struct {int object,effect,value;uint8_t opacity;} ObjectInk;
#include "object_ink_data.h"

bool wf_near_border(WfRect o,WfRect w,int margin) {
    return (int64_t)o.x<=(int64_t)w.x+margin ||
           (int64_t)o.x+o.width>=(int64_t)w.x+w.width-margin ||
           (int64_t)o.y<=(int64_t)w.y+margin ||
           (int64_t)o.y+o.height>=(int64_t)w.y+w.height-margin;
}
bool wf_ink_alpha(int effect,int value,uint8_t *alpha) {
    if(!alpha)return false;
    if(effect==0){*alpha=255;return true;}
    if(effect!=1)return false;
    int64_t result=(128-(int64_t)value)*2;
    *alpha=(uint8_t)(result<0?0:result>255?255:result);return true;
}
bool wf_object_ink_alpha(int object,int effect,int value,uint8_t *alpha){
    if(!alpha)return false;
    if(effect!=4096)return wf_ink_alpha(effect,value,alpha);
    for(size_t i=0;i<sizeof(object_inks)/sizeof(*object_inks);i++){
        const ObjectInk *ink=object_inks+i;
        if(ink->object==object&&ink->effect==effect&&ink->value==value){*alpha=ink->opacity;return true;}
    }
    return false;
}
void wf_flash_tick(WfDisplayState *state,int elapsed_ms) {
    if(!state || !state->alive || state->flash_interval<=0 || elapsed_ms<0)return;
    int64_t time=(int64_t)state->flash_clock+elapsed_ms;
    if(time>=state->flash_interval){state->flash_clock=0;state->visible=!state->visible;}
    else state->flash_clock=(int)time;
}
void wf_blend_rgb(uint8_t *destination,const uint8_t *rgba,uint8_t opacity) {
    if(!destination || !rgba)return;
    unsigned alpha=opacity==255?rgba[3]:(unsigned)rgba[3]*opacity/255;
    if(alpha==0)return;
    if(alpha==255){destination[0]=rgba[0];destination[1]=rgba[1];destination[2]=rgba[2];return;}
    for(int c=0;c<3;c++)destination[c]=(uint8_t)((rgba[c]*alpha+destination[c]*(255-alpha))/255);
}
