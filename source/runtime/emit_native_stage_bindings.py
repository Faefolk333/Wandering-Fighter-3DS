"""Mechanical compile-time adapters from the shared stage manifest.

Only data/names/shape constants differ; gameplay stays in wf_tutorial.c.
Existing AREA4-A adapters provide the exact established implementation template.
"""
from stage_runner import ROOT
def write(path,text):
    path=ROOT/path;text=text.rstrip()+'\n'
    if not path.exists()or path.read_text()!=text:path.write_text(text)
def emit(descriptors):
    source=(ROOT/'native/source/wf_area4a.c').read_text().split('bool wf_area4a_from_map')[0]
    display=(ROOT/'native/source/wf_area4a_display.c').read_text()
    trace=(ROOT/'native/tests/area4a_trace.c').read_text()
    render=(ROOT/'native/tests/area4a_render_trace.c').read_text()
    header=['#ifndef WF_STAGE_BATCH_H','#define WF_STAGE_BATCH_H','#include "wf_area4.h"','#include "wf_scene_flow.h"'];dispatch=[];shapes=[];exits=[]
    for d in descriptors:
        name=d['name'];index=d['index']
        def convert(template):
            return template.replace('wf_area4.h','wf_stage_batch.h').replace('area4a',name).replace('WF_SCENE_INDEX 8',f'WF_SCENE_INDEX {index}').replace('WF_SCENE_WIDTH 1920',f'WF_SCENE_WIDTH {d["width"]}').replace('WF_SCENE_HEIGHT 800',f'WF_SCENE_HEIGHT {d["height"]}').replace('WF_SCENE_INITIAL_COUNT 270',f'WF_SCENE_INITIAL_COUNT {d["initial"]}').replace('WF_SCENE_GROUP_COUNT 22',f'WF_SCENE_GROUP_COUNT {d["groups"]}').replace('TRACE_GROUP_COUNT 22',f'TRACE_GROUP_COUNT {d["groups"]}').replace('TRACE_MAP_LOCATION 4',f'TRACE_MAP_LOCATION {d["progress"]}').replace('location.values[0]=4',f'location.values[0]={d["progress"]}')
        menu=f'bool wf_{name}_to_menu(WfSceneGlobals *g,WfContinueMenu *menu,WfTutorial *a,WfInput *input){{return wf_scene_full_to_menu(g,menu,a,input,{index},{d["initial"]},512);}}\n'
        write(f'native/source/wf_{name}.c',convert(source)+menu)
        write(f'native/source/wf_{name}_display.c',convert(display))
        write(f'native/tests/{name}_trace.c',convert(trace));write(f'native/tests/{name}_render_trace.c',convert(render))
        for suffix,args in (
            ('enter','WfTutorial*,const char*,const WfSceneGlobals*,const WfInput*,int'),
            ('play_tick','WfTutorial*,WfSceneGlobals*,const WfInput*'),
            ('full_camera','WfTutorial*,double,double'),('camera','const WfTutorial*,int*,int*'),
            ('display_bounds','const WfVmEntity*,int,WfRect*'),
            ('render','const WfTutorial*,const uint8_t*,size_t,uint8_t*,size_t'),
            ('to_menu','WfSceneGlobals*,WfContinueMenu*,WfTutorial*,WfInput*')):
            header.append(f'bool wf_{name}_{suffix}({args});')
        header.extend((f'void wf_{name}_free(WfTutorial*);',f'size_t wf_{name}_display_bytes(void);'))
        dispatch.append(f'    {{{index},wf_{name}_play_tick,wf_{name}_display_bytes,wf_{name}_render,wf_{name}_to_menu}},')
        shapes.append(f'    {{{index},{d["raw"]},{d["initial"]},{d["width"]},{d["height"]},"{name}",wf_{name}_enter,wf_{name}_full_camera,wf_{name}_camera}},')
        exits.extend(f'    {{{index},{e["raw"]},{e["destination"]}}},'for e in d['exits'])
        if d['restarts']:exits.append(f'    {{{index},{d["raw"]},{index}}}, /* Original RestartFrame; dormant debug group stays dormant. */')
    header.extend(('typedef struct {','    int scene,raw;size_t initial;int width,height;const char *name;',
                   '    bool (*enter)(WfTutorial*,const char*,const WfSceneGlobals*,const WfInput*,int);',
                   '    bool (*camera)(WfTutorial*,double,double);','    bool (*position)(const WfTutorial*,int*,int*);',
                   '} WfStageProfile;','const WfStageProfile *wf_stage_profile(int scene);',
                   'bool wf_stage_exit(int scene,int raw,int destination);','#endif'))
    write('native/source/wf_stage_batch.h','\n'.join(header));write('native/source/stage_batch_profiles.h','\n'.join(dispatch));write('native/source/stage_batch_shapes.h','\n'.join(shapes))
    write('native/source/stage_batch_exits.h','\n'.join(exits))
    make=['# Generated from stage_batch.PROFILES; explicit object targets only.',
          'main.o: source/wf_stage_batch.h source/stage_batch_profiles.h',
          'wf_stage_batch.o: source/wf_stage_batch.c source/wf_stage_batch.h source/stage_batch_shapes.h source/stage_batch_exits.h',
          '\t$(CC) $(CFLAGS) -c source/wf_stage_batch.c -o $@','$(TARGET).elf: wf_stage_batch.o']
    for d in descriptors:
        name=d['name']
        for suffix in ('','_display'):
            make.extend((f'wf_{name}{suffix}.o: source/wf_{name}{suffix}.c source/wf_stage_batch.h source/wf_tutorial{suffix}.c source/{name}_{"display"if suffix else"script"}_data.h',
                         f'\t$(CC) $(CFLAGS) -c source/wf_{name}{suffix}.c -o $@'))
        make.append(f'$(TARGET).elf: wf_{name}.o wf_{name}_display.o')
    write('native/stage_batch_objects.mk','\n'.join(make))
