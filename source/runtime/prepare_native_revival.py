"""Checked original 1187 revival and its own 126 notification projection.

Other object-name animations, potion acquisition and no-potion death/game-over
are separate. No debug potion or new console package is produced.
"""
import json
from PIL import Image
from stage_runner import ROOT,DATA,objects,metadata,make_entity
from compile_native_rules import postfix
from prepare_native_movement import prepare

def generate():
    events=json.loads((DATA/'ir-04.json').read_text())['events']
    e=events[1187];c,a=e['conditions'],e['actions']
    if e['flags']&(1<<14) or len(c)!=3 or len(a)!=5:raise ValueError('revival rule shape')
    if (c[0]['type'],c[0]['code'],c[0]['objectId'],c[0]['otherFlags']&1)!=(7,-81,12,0) or c[0]['parameters'][0]['data']['Comparison']!=0 or postfix(c[0]['parameters'][0]['data'])!=[('WF_E_NUMBER',0,0,0)]:raise ValueError('life exactly zero')
    for condition,oid,index,comparison,value in ((c[1],7,0,0,1),(c[2],80,1,1,7)):
        if (condition['type'],condition['code'],condition['objectId'],condition['otherFlags']&1)!=(2,-27,oid,0) or condition['parameters'][0]['data']['Value']!=index or condition['parameters'][1]['data']['Comparison']!=comparison or postfix(condition['parameters'][1]['data'])!=[('WF_E_NUMBER',0,0,value)]:raise ValueError('revival gate')
    if [(x['type'],x['code'],x['objectId']) for x in a]!=[(-5,0,0),(2,31,7),(7,80,12),(2,17,126),(-2,0,0)]:raise ValueError('revival action order')
    p=a[0]['parameters'][0]['data']
    if (p['CreateFlags']['Value'],p['ObjectInfoParent'],p['ObjectInfo'],p['X'],p['Y'],p['Direction'],p['Slope'],p['Angle'])!=(8,77,126,0,-24,0,0,0):raise ValueError('revival notification origin')
    if a[1]['parameters'][0]['data']['Value']!=0 or postfix(a[1]['parameters'][1]['data'])!=[('WF_E_NUMBER',0,0,0)]:raise ValueError('potion consumption')
    if postfix(a[2]['parameters'][0]['data'])!=[('WF_E_COUNTER',11,0,0),('WF_E_NUMBER',0,0,2),('WF_E_DIV',0,0,0)]:raise ValueError('half maximum life')
    if a[3]['parameters'][0]['data']['Value']!=37:raise ValueError('revival notification animation')
    sample=a[4]['parameters'][0]['data']
    if (sample['Handle'],sample['SampleFlags']['Value'])!=(3,1):raise ValueError('revival sample')
    c,a=events[1092]['conditions'],events[1092]['actions']
    if events[1092]['flags']&(1<<14) or len(c)!=1 or len(a)!=1 or (c[0]['type'],c[0]['code'],c[0]['otherFlags']&1,c[0]['parameters'][0]['data']['Delay'])!=(-4,-4,0,1000) or (a[0]['type'],a[0]['code'],a[0]['objectId'],a[0]['parameters'][0]['data']['Value'])!=(2,32,126,0) or postfix(a[0]['parameters'][1]['data'])!=[('WF_E_NUMBER',0,0,1)]:raise ValueError('unconditional name timer')
    c,a=events[1210]['conditions'],events[1210]['actions']
    if events[1210]['flags']&(1<<14) or len(c)!=1 or len(a)!=1 or (c[0]['type'],c[0]['code'],c[0]['objectId'],c[0]['otherFlags']&1)!=(2,-22,126,0) or postfix(c[0]['parameters'][0]['data'])!=[('WF_E_NUMBER',0,0,0)] or (a[0]['type'],a[0]['code'],a[0]['objectId'],len(a[0]['parameters']))!=(2,24,126,0):raise ValueError('name window cleanup')
    d=objects['126']['Properties']['ObjectAnimations']['Animations']['37']['Directions']
    if len(d)!=1 or (d[0]['Index'],d[0]['MaximumSpeed'],d[0]['Repeat'],d[0]['RepeatFrame'],d[0]['Frames'])!=(0,50,0,0,[2333]):raise ValueError('revival image animation')
    entity=make_entity(126);movement=entity.movement_data;nodes=movement.get('PathNodes',[])
    if entity.movement_type!=5 or len(nodes)!=1 or nodes[0]['Pause'] or not movement['Loop'] or movement['Reverse'] or movement['Reposition']:raise ValueError('notification path')
    n=nodes[0]
    h=2333;m=metadata[h]
    with Image.open(DATA/'images'/f'{h}.png') as src:im=src.convert('RGBA')
    if im.size!=(m['Width'],m['Height']):raise ValueError('notification dimensions')
    stride=(im.width+7)//8;bits=bytearray(stride*im.height);alpha=im.getchannel('A')
    for y in range(im.height):
        for x in range(im.width):
            if alpha.getpixel((x,y))>=128:bits[y*stride+x//8]|=1<<(x%8)
    lines=['/* Checked original 1187, 1092/1210 revival-owned notification. */',
           '#define REVIVAL_SAMPLE 3','#define REVIVAL_SAMPLE_FLAGS 1','#define REVIVAL_NAME_DELAY 1000',
           'static const int revival_images[]={2333};',
           'static const WfAnimationDirection revival_dirs[]={{0,50,0,0,revival_images,1}};',
           'static const WfAnimation revival_bank[]={{37,revival_dirs,1}};',
           'static const WfPathNode revival_nodes[]={{%d,%d,%d,%d,%d,%d,%d}};'%(n['Speed'],n['Direction'],n['Dx'],n['Dy'],n['Cos'],n['Sin'],n['Length']),
           'static const WfMotion revival_motion={.type=5,.node=-1,.path_direction=1,.moving=true,.loop=true,.nodes=revival_nodes,.node_count=1};',
           'static const WfGrassSprite revival_sprite_data={2333,%d,%d,%d,%d,0,0};'%(im.width,im.height,m['HotspotX'],m['HotspotY']),
           'static const uint8_t revival_masks[]={'+','.join(map(str,bits))+'};',
           'static const WfVmEntity revival_template={.object=126,.alive=true,.values={'+','.join(map(str,entity.values))+'},.qualifiers={'+','.join(map(str,entity.qualifiers))+'},.qualifier_count=%d,.mask={0,0,%d,%d,revival_masks,%d},.mask_offset_x=%d,.mask_offset_y=%d,.animation=37};'%(len(entity.qualifiers),im.width,im.height,stride,-m['HotspotX'],-m['HotspotY']),
           '#define REVIVAL_DIRECTION %d'%entity.direction,
           '#define REVIVAL_BYTES %d'%len(im.tobytes())]
    (ROOT/'native/source/revival_data.h').write_text('\n'.join(lines)+'\n')
    (ROOT/'native/romfs/revival.rgba').write_bytes(im.tobytes())
    prepare(revival=True)
    print('Checked original half-life/potion revival, name path/image/timer/window;',len(im.tobytes()),'RGBA bytes; no potion grant, death/game-over or package')

if __name__=='__main__':generate()
