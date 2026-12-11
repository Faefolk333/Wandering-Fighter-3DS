#include "wf_area4.h"
#include "wf_frontend.h"
#include "wf_scene_flow.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
int main(void){
#ifdef _WIN32
    assert(_setmode(_fileno(stdout),_O_BINARY)!=-1);
#endif
    double cx,cy;int ticks,ink;assert(scanf("%lf %lf %d %d",&cx,&cy,&ticks,&ink)==4&&ticks>=1&&ticks<=1000&&ink==0);
    WfTutorial *area=calloc(1,sizeof(*area));WfFrontEnd *front=calloc(1,sizeof(*front));WfSceneGlobals g={0};WfInput input={.direction=8,.attached=true};WfSaveEntry entries[64]={0};WfSaveStore save={.entries=entries,.capacity=64};
    assert(area&&front&&wf_frontend_enter(front,0,&g,&input,3)&&wf_frontend_step(front,&g,&input,&save)&&wf_scene_frontend_next(&g,front,&input)&&wf_frontend_step(front,&g,&input,&save));
    assert(wf_frontend_enter(front,34,&g,&input,3)&&wf_frontend_step(front,&g,&input,&save));
    WfVmEntity location={.object=0,.alive=true};WfVm prior={.entities=&location,.count=1,.capacity=1};assert(wf_scene_globals_restore(&g,&prior));location.values[0]=4;assert(wf_scene_globals_capture(&g,&prior));
    assert(wf_area4a_enter(area,"romfs/area4a-initial.bin",&g,&input,3));
    for(int i=0;i<ticks;i++)assert(wf_area4a_play_tick(area,&g,&input));
    assert(wf_area4a_full_camera(area,cx,cy));size_t bytes=wf_area4a_display_bytes();uint8_t *rgba=malloc(bytes),*rgb=malloc(400*240*3);assert(rgba&&rgb);FILE *f=fopen("romfs/area4a.rgba","rb");assert(f&&fread(rgba,1,bytes,f)==bytes&&fgetc(f)==EOF);fclose(f);
    assert(wf_area4a_render(area,rgba,bytes,rgb,400*240*3)&&fwrite(rgb,1,400*240*3,stdout)==400*240*3);
    wf_area4a_free(area);free(area);free(front);free(rgba);free(rgb);
}
