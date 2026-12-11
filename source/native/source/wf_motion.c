#include "wf_motion.h"
#include <math.h>
#include "object_activation_data.h"
static bool contains(const int *ids,size_t count,int object){size_t low=0,high=count;while(low<high){size_t middle=low+(high-low)/2;int id=ids[middle];if(id<object)low=middle+1;else if(id>object)high=middle;else return true;}return false;}
bool wf_object_manual_sleep(int object){return contains(wf_manual_sleep_objects,sizeof(wf_manual_sleep_objects)/sizeof(*wf_manual_sleep_objects),object);}
bool wf_object_auto_kill(int object){return contains(wf_auto_kill_objects,sizeof(wf_auto_kill_objects)/sizeof(*wf_auto_kill_objects),object);}

void wf_motion_stop(WfMotion *m) {
    if(m->type==4 && !m->projectile && m->stopped_speed==0)m->stopped_speed=m->speed;
    m->speed=0;m->moving=false;
}
void wf_motion_start(WfMotion *m) {
    m->moving=true;
    if(m->type==4 && !m->projectile) {
        if(m->stopped_speed){m->speed=m->stopped_speed;m->stopped_speed=0;}
    } else if(m->speed==0)m->speed=m->max_speed;
}

static void move(WfMotion *m,double x,double y) {
    m->fraction_x+=x;m->fraction_y+=y;
    int dx=(int)floor(m->fraction_x+1e-12),dy=(int)floor(m->fraction_y+1e-12);
    m->fraction_x-=dx;m->fraction_y-=dy;
    m->x+=dx;m->y+=dy;
    if(m->type==5){m->travel_x+=dx;m->travel_y+=dy;}
}
bool wf_path_enter(WfMotion *m,int index) {
    if(index<0 || (size_t)index>=m->node_count || !m->nodes)return false;
    const WfPathNode *n=&m->nodes[index];
    m->node=index;m->remaining=n->length;m->travel_x=m->travel_y=0;
    /* Reverse travel needs the opposite visual heading, not the forward node. */
    m->direction=(n->direction+(m->path_direction<0?16:0))&31;m->speed=m->max_speed=n->speed;
    return true;
}
static bool path_tick(WfMotion *m) {
    if(!m->nodes || !m->node_count)return false;
    if(m->node==-2 || !m->moving)return true;
    if(m->node==-1 && !wf_path_enter(m,0))return false;
    if(m->node<0 || (size_t)m->node>=m->node_count)return false;
    if(m->speed==0)return true;
    const WfPathNode *n=&m->nodes[m->node];
    double distance=fmin(m->speed/8.0,m->remaining);
    move(m,n->cosine/16384.0*distance*m->path_direction,n->sine/16384.0*distance*m->path_direction);
    m->remaining-=distance;
    if(m->remaining>0)return true;
    m->x+=n->dx*m->path_direction-m->travel_x;
    m->y+=n->dy*m->path_direction-m->travel_y;
    m->fraction_x=m->fraction_y=0;
    int next=m->node+m->path_direction;
    if(next>=0 && (size_t)next<m->node_count)return wf_path_enter(m,next);
    if(m->reverse && m->path_direction==1){m->path_direction=-1;return wf_path_enter(m,m->node);}
    if(!m->reverse && m->path_direction==1 && m->reposition) {
        for(size_t i=0;i<m->node_count;i++){m->x-=m->nodes[i].dx;m->y-=m->nodes[i].dy;}
    }
    if(!m->loop){m->node=-2;m->finished_pulse=true;return true;}
    if(m->reverse || m->path_direction==-1)m->path_direction=-m->path_direction;
    next=(m->node+m->path_direction)%(int)m->node_count;
    if(next<0)next+=(int)m->node_count;
    return wf_path_enter(m,next);
}
bool wf_motion_tick(WfMotion *m) {
    m->finished_pulse=false;
    if(m->type==0)return true;
    if(m->type==5)return path_tick(m);
    if(m->type!=4)return false;
    if(!m->moving || m->speed==0)return true;
    double x=0,y=0;
    switch(m->direction&31){
        case 0:x=1;break;case 8:y=-1;break;case 16:x=-1;break;case 24:y=1;break;
        default:{double angle=(m->direction&31)*6.2831853071795864769/32;x=cos(angle);y=-sin(angle);break;}
    }
    move(m,x*m->speed/8.0,y*m->speed/8.0);
    return true;
}
