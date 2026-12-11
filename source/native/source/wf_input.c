#include "wf_input.h"
#include <stdlib.h>

bool wf_input_cardinal(WfCardinal *p,int x,int y,int dx,int dy){
    if(!p||x < -32768||x>32767||y < -32768||y>32767||dx < -1||dx>1||dy < -1||dy>1||p->x < -1||p->x>1||p->y < -1||p->y>1||(p->x&&p->y))return false;
    int ax=abs(x),ay=abs(y);
    if(dx||dy){if(dx&&dy){if(p->y==dy){p->x=0;p->y=dy;}else{p->x=dx;p->y=0;}}else{p->x=dx;p->y=dy;}return true;}
    int threshold=p->x||p->y?22:32;
    if(ax<threshold&&ay<threshold){p->x=p->y=0;return true;}
    bool horizontal=p->x?ay*4<=ax*5:p->y?ax*4>ay*5:ax>=ay;
    if(horizontal&&ax>=threshold){p->x=x>0?1:-1;p->y=0;}
    else if(ay>=threshold){p->x=0;p->y=y>0?1:-1;}
    else{p->x=x>0?1:-1;p->y=0;}return true;
}

bool wf_input_update(WfInput *input,uint32_t buttons,unsigned direction,bool attached) {
    if(!input || direction>8)return false;
    if(!attached)buttons=0;
    input->pressed=buttons&~input->held;
    input->released=input->held&~buttons;
    input->held=buttons;input->direction=attached?direction:8;input->attached=attached;
    return true;
}
static uint32_t button_bit(unsigned button) {
    return button>=1 && button<=32?UINT32_C(1)<<(button-1):0;
}
bool wf_input_pressed(const WfInput *input,unsigned player,unsigned button) {
    return input && input->attached && player==1 && (input->pressed&button_bit(button))!=0;
}
bool wf_input_released(const WfInput *input,unsigned player,unsigned button) {
    return input && input->attached && player==1 && (input->released&button_bit(button))!=0;
}
bool wf_input_direction(const WfInput *input,unsigned player,unsigned direction) {
    return input && input->attached && player==1 && direction<=8 && input->direction==direction;
}
void wf_input_clear_edges(WfInput *input) {
    if(input){input->pressed=0;input->released=0;}
}
bool wf_input_latch_axes(WfInput *input,uint32_t buttons,int x,int y) {
    if(!input || x < -1 || x > 1 || y < -1 || y > 1)return false;
    static const unsigned directions[3][3]={{5,6,7},{4,8,0},{3,2,1}};
    uint32_t pressed=input->pressed,released=input->released;
    if(!wf_input_update(input,buttons,directions[y+1][x+1],true))return false;
    input->pressed|=pressed;input->released|=released;
    return true;
}
