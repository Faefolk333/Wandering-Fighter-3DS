"""Validate AREA1 association and scoped original restart initialization."""
from stage_runner import ROOT,load_stage,make_entity
from compile_native_rules import postfix
from frame_handles import resolve

def generate():
    map_,_=load_stage(3);area,_=load_stage(4)
    branch=map_['events'][29]
    if resolve(branch['actions'][0]['parameters'][0]['data']['Value'])!=4 or postfix(branch['conditions'][0]['parameters'][1]['data'])!=[('WF_E_NUMBER',0,0,1)]:raise ValueError('AREA1 map association')
    startup=area['events'][18]
    if [(c['type'],c['code']) for c in startup['conditions']]!=[(-3,-1)]:raise ValueError('AREA1 startup gate')
    expected=[(2,31,82),(2,31,1),(2,31,1),(-6,0,0),(7,80,12),(2,17,176),(2,31,0)]
    if [(a['type'],a['code'],a['objectId']) for a in startup['actions']]!=expected:raise ValueError('AREA1 initialization')
    rows=[]
    for a in startup['actions']:
        if (a['type'],a['code'])==(-6,0):continue # host Windows pointer; not 3DS
        if (a['type'],a['code'])==(2,17):continue # shop176 absent in this slice
        p=a['parameters'];index=0 if a['type']==7 else p[0]['data']['Value'];v=postfix(p[0 if a['type']==7 else 1]['data'])
        if len(v)!=1 or v[0][:3]!=('WF_E_NUMBER',0,0):raise ValueError('restart expression')
        rows.append('{%d,%d,%.17g,%s}'%(a['objectId'],index,v[0][3],'true' if a['type']==7 else 'false'))
    location=make_entity(0);credit=make_entity(36)
    if any(location.values) or credit.counter!=0 or (credit.counter_min,credit.counter_max)!=(0,99):raise ValueError('fresh global defaults')
    text='/* Checked scene3 branch29/AREA1 event18; pointer/shop art excluded. */\nstatic const RestartAction restart_actions[]={'+','.join(rows)+'};\n'
    text+='static const WfVmEntity area1_association[]={{.object=0,.alive=true,.values={1}},{.object=36,.alive=true,.counter_bounded=true,.counter_min=0,.counter_max=99}};\n'
    (ROOT/'native/source/scene_flow_data.h').write_text(text);print('Checked AREA1 location1, original zero credits, restart18 scoped numeric actions; no package')

if __name__=='__main__':generate()
