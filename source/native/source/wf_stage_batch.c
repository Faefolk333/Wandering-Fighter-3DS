#include "wf_stage_batch.h"
static const WfStageProfile profiles[]={
    {9,11,257,1280,800,"area4b",wf_area4b_enter,wf_area4b_full_camera,wf_area4b_camera},
#include "stage_batch_shapes.h"
};
static const struct {int scene,raw,destination;} exits[]={
#include "stage_batch_exits.h"
};
const WfStageProfile *wf_stage_profile(int scene){for(size_t i=0;i<sizeof(profiles)/sizeof(profiles[0]);i++)if(profiles[i].scene==scene)return profiles+i;return NULL;}
bool wf_stage_exit(int scene,int raw,int destination){for(size_t i=0;i<sizeof(exits)/sizeof(exits[0]);i++)if(exits[i].scene==scene&&exits[i].raw==raw&&exits[i].destination==destination)return true;return false;}
