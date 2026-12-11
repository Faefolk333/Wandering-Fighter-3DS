"""Checked 1188..1194 and raw frame-handle request 1648; no console package.

The isolated 171 pool may reuse only its own dead, qualifier-free particles.
Original RNG draw order and raw frame-handle mapping remain separate.
"""
import json
from PIL import Image
from stage_runner import ROOT,DATA,objects,metadata,make_entity
from compile_native_rules import postfix
from prepare_native_movement import prepare

DESTROY=(81,84,85,86,87,88,89,95,96,100,134,79,78,77,76)

def generate():
    events=json.loads((DATA/'ir-04.json').read_text())['events']
    def shape(index,conditions,actions):
        e=events[index]
        if e['flags']&(1<<14) or [(x['type'],x['code'],x['objectId']) for x in e['conditions']]!=conditions or [(x['type'],x['code'],x['objectId']) for x in e['actions']]!=actions:raise ValueError(('death event shape',index))
        if any(c['otherFlags']&1 for c in e['conditions']):raise ValueError('negated death condition')
        return e['conditions'],e['actions']
    def expression(data,number,comparison=None):
        if comparison is not None and data['Comparison']!=comparison:raise ValueError('death comparison')
        if postfix(data)!=[('WF_E_NUMBER',0,0,number)]:raise ValueError('death expression')
    def alt(c,index,number,comparison=0):
        if c['parameters'][0]['data']['Value']!=index:raise ValueError('death alterable')
        expression(c['parameters'][1]['data'],number,comparison)
    def create(a,parent,oid,x,y):
        p=a['parameters'][0]['data']
        if (p['CreateFlags']['Value'],p['ObjectInfoParent'],p['ObjectInfo'],p['X'],p['Y'],p['Direction'],p['Slope'],p['Angle'])!=(8,parent,oid,x,y,0,0,0):raise ValueError('death create')
    c,a=shape(1188,[(7,-81,12),(2,-27,7),(2,-27,80)],[(2,24,i) for i in DESTROY]+[(2,31,82),(-2,1,0),(-2,0,0),(-2,3,0),(-5,0,0),(2,24,80)])
    expression(c[0]['parameters'][0]['data'],0,0);alt(c[1],0,0);alt(c[2],1,7,1)
    alt(a[15],0,2);create(a[19],80,170,0,0)
    sample=a[17]['parameters'][0]['data']
    if (sample['Handle'],sample['SampleFlags']['Value'])!=(17,1):raise ValueError('death sample')
    c,a=shape(1189,[(-4,-4,0),(2,-32,170)],[(2,29,170)])
    if c[0]['parameters'][0]['data']['Delay']!=200:raise ValueError('death shot timer')
    expression(c[1]['parameters'][0]['data'],0,5)
    p=a[0]['parameters'][0]['data']
    if (p['ShootFlags']['Value'],p['ObjectInfoParent'],p['ObjectInfo'],p['X'],p['Y'],p['Direction'],p['ShootSpeed'],p['Slope'],p['Angle'])!=(2,170,171,0,0,-1,6,0,0):raise ValueError('death particle shot')
    c,a=shape(1190,[(-4,-4,0)],[(2,33,171),(2,33,170),(2,32,172)])
    if c[0]['parameters'][0]['data']['Delay']!=1000:raise ValueError('death lifetime timer')
    for action in a:alt(action,0,1)
    for i,oid,number in ((1191,171,-2),(1194,170,-4),(1648,172,5)):
        actions=[(2,24,171)] if i==1191 else [(2,24,170),(-5,0,0),(-2,2,0),(-5,0,0),(2,81,172)] if i==1194 else [(-3,2,0)]
        c,a=shape(i,[(2,-27,oid)],actions);alt(c[0],0,number)
        if i==1194:
            create(a[1],117,172,0,107);create(a[3],115,254,0,0)
            music=a[2]['parameters'][0]['data']
            if (music['Handle'],music['SampleFlags']['Value'])!=(0,0):raise ValueError('game over music')
        if i==1648 and a[0]['parameters'][0]['data']['Value']!=28:raise ValueError('game over frame handle')
    for i,delay,code in ((1192,20,27),(1193,50,26)):
        c,a=shape(i,[(-4,-4,0)],[(2,code,170)])
        if c[0]['parameters'][0]['data']['Delay']!=delay:raise ValueError('death visibility timer')
    # Proof of the narrow pool reuse boundary. No generic VM slot is recycled.
    refs={e['index'] for e in events if any(x['objectId']==171 for x in e['conditions']+e['actions'])}
    if refs!={1190,1191}:raise ValueError('particle has external event references')
    for oid in (170,171,172,254):
        entity=make_entity(oid)
        if entity.qualifiers or any(entity.values) or not entity.visible:raise ValueError('death object template')
    path=make_entity(170).movement_data;n=path['PathNodes'][0]
    if make_entity(170).movement_type!=5 or len(path['PathNodes'])!=1 or path['Loop'] or path['Reverse'] or path['Reposition'] or n['Pause'] or (n['Speed'],n['Direction'],n['Dx'],n['Dy'],n['Length'])!=(1,8,0,-60,60):raise ValueError('death path')
    if make_entity(171).movement_type!=0 or any(make_entity(i).movement_type!=0 for i in (172,254)):raise ValueError('death static defaults')
    if not objects['254']['Properties']['ObjectFlags']['Value']&(1<<11) or any(objects[str(i)]['Properties']['ObjectFlags']['Value']&(1<<11) for i in (170,171,172)):raise ValueError('death scrolling flags')
    for oid in (115,117):
        if not objects[str(oid)]['Properties']['ObjectFlags']['Value']&(1<<11):raise ValueError('game over parent scrolling')
    rgba=bytearray();bits=bytearray();sprites=[];lines=['/* Checked original 1188..1194/1648. Generated, no debug death. */']
    for oid in (170,171,172,254):
        banks=[]
        animations=objects[str(oid)]['Properties']['ObjectAnimations']['Animations']
        for key,bank in animations.items():
            dirs=[]
            for d in bank['Directions']:
                if d['MinimumSpeed']!=d['MaximumSpeed'] or d['RepeatFrame'] or d['Repeat']!=1:raise ValueError('death animation semantics')
                name=f'pd_images_{oid}_{key}_{d["Index"]}'
                lines.append(f'static const int {name}[]={{'+','.join(map(str,d['Frames']))+'};')
                dirs.append('{%d,%d,%d,%d,%s,%d}'%(d['Index'],d['MaximumSpeed'],d['Repeat'],d['RepeatFrame'],name,len(d['Frames'])))
                for h in d['Frames']:
                    if any(s[0]==h for s in sprites):continue
                    m=metadata[h]
                    with Image.open(DATA/'images'/f'{h}.png') as image:im=image.convert('RGBA')
                    if im.size!=(m['Width'],m['Height']):raise ValueError('death image dimensions')
                    stride=(im.width+7)//8;mask=bytearray(stride*im.height);alpha=im.getchannel('A')
                    for y in range(im.height):
                        for x in range(im.width):
                            if alpha.getpixel((x,y))>=128:mask[y*stride+x//8]|=1<<(x%8)
                    sprites.append((h,im.width,im.height,m['HotspotX'],m['HotspotY'],len(rgba),len(bits),m['ActionPointX'],m['ActionPointY']))
                    rgba+=im.tobytes();bits+=mask
            name=f'pd_dirs_{oid}_{key}'
            lines.append(f'static const WfAnimationDirection {name}[]={{'+','.join(dirs)+'};')
            banks.append('{%s,%s,%d}'%(key,name,len(dirs)))
        lines.append(f'static const WfAnimation pd_bank_{oid}[]={{'+','.join(banks)+'};')
        entity=make_entity(oid)
        lines.append(f'static const WfVmEntity pd_template_{oid}={{.object={oid},.alive=true,.animation={entity.animation}}};')
    # Header ink effect 1, value30 => (128-30)*2=196 (existing presentation model).
    h=objects['254']['Header']
    if (h['InkEffect'],h['InkEffectParam'])!=(1,30):raise ValueError('game over overlay ink')
    lines.extend(['static const int pd_destroy[]={'+','.join(map(str,DESTROY))+'};',
                  'static const WfPathNode pd_nodes[]={{%d,%d,%d,%d,%d,%d,%d}};'%(n['Speed'],n['Direction'],n['Dx'],n['Dy'],n['Cos'],n['Sin'],n['Length']),
                  'static const WfMotion pd_motion={.type=5,.node=-1,.path_direction=1,.moving=true,.nodes=pd_nodes,.node_count=1};',
                  'static const WfPlayerDeathSprite pd_sprites[]={'+','.join('{{%d,%d,%d,%d,%d,%d,%d},%d,%d}'%s for s in sprites)+'};',
                  'static const uint8_t pd_masks[]={'+','.join(map(str,bits))+'};',
                  '#define PD_BYTES %d'%len(rgba)])
    (ROOT/'native/source/player_death_data.h').write_text('\n'.join(lines)+'\n')
    (ROOT/'native/romfs/player-death.rgba').write_bytes(rgba)
    prepare(player_death=True)
    print('Checked death/game-over rules,',len(sprites),'original images,',len(rgba),'RGBA bytes; raw frame handle 28 only, no scene loading/audio playback/package')

if __name__=='__main__':generate()
