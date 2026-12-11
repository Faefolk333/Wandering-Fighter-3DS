"""Checked projection of all seven original death actions in rule 1301.

Audio flag 1 is preserved as command metadata, not implemented playback.
"""
import json
from PIL import Image
from stage_runner import ROOT,DATA,objects,metadata,make_entity
from compile_native_rules import postfix
from prepare_native_movement import prepare

def generate():
    event=json.loads((DATA/'ir-04.json').read_text())['events'][1301]
    c,a=event['conditions'],event['actions']
    if len(c)!=2 or len(a)!=7 or event['flags']&(1<<14):raise ValueError('death rule shape')
    for condition,index,comparison in zip(c,(0,3),(2,0)):
        if (condition['type'],condition['code'],condition['objectId'],condition['otherFlags']&1)!=(2,-27,246,0) or condition['parameters'][0]['data']['Value']!=index or condition['parameters'][1]['data']['Comparison']!=comparison or postfix(condition['parameters'][1]['data'])!=[('WF_E_NUMBER',0,0,0)]:raise ValueError('death predicate')
    if [(x['type'],x['code'],x['objectId']) for x in a]!=[(2,24,246),(-5,0,0),(2,26,120),(2,31,120),(-5,0,0),(-2,0,0),(7,81,4)]:raise ValueError('death action order')
    creates=[]
    for action,oid,xy in ((a[1],120,(-2,-26)),(a[4],129,(0,-33))):
        p=action['parameters'][0]['data']
        if (p['CreateFlags']['Value'],p['ObjectInfoParent'],p['ObjectInfo'],p['X'],p['Y'],p['Direction'],p['Slope'],p['Angle'])!=(8,246,oid,*xy,0,0,0):raise ValueError('death creation flags/position')
        creates.append(xy)
    if a[3]['parameters'][0]['data']['Value']!=0 or postfix(a[3]['parameters'][1]['data'])!=[('WF_E_NUMBER',0,0,2)]:raise ValueError('hidden exploder life')
    sample=a[5]['parameters'][0]['data']
    if (sample['Handle'],sample['SampleFlags']['Value'])!=(21,1) or postfix(a[6]['parameters'][0]['data'])!=[('WF_E_NUMBER',0,0,30)]:raise ValueError('death sound/reward')
    lines=['/* Original rule 1301, templates 120/129. Do not edit. */',
           '#define DEATH_SAMPLE 21','#define DEATH_SAMPLE_FLAGS 1','#define DEATH_REWARD 30',
           'static const int death_offsets[][2]={{-2,-26},{0,-33}};']
    handles=set()
    for oid in (120,129):
        bank=[]
        for aid,anim in objects[str(oid)]['Properties']['ObjectAnimations']['Animations'].items():
            dirs=[]
            for d in anim['Directions']:
                if not d['Frames']:continue
                name=f'death_images_{oid}_{aid}_{d["Index"]}'
                lines.append(f'static const int {name}[]={{'+','.join(map(str,d['Frames']))+'};');handles.update(d['Frames'])
                dirs.append('{%d,%d,%d,%d,%s,%d}'%(d['Index'],d['MaximumSpeed'],d['Repeat'],d['RepeatFrame'],name,len(d['Frames'])))
            name=f'death_dirs_{oid}_{aid}'
            lines.append(f'static const WfAnimationDirection {name}[]={{'+','.join(dirs)+'};');bank.append('{%s,%s,%d}'%(aid,name,len(dirs)))
        lines.append(f'static const WfAnimation death_bank_{oid}[]={{'+','.join(bank)+'};')
    pixels=bytearray();masks=bytearray();sprites=[];offsets={}
    for h in sorted(handles):
        m=metadata[h]
        with Image.open(DATA/'images'/f'{h}.png') as source:im=source.convert('RGBA')
        offsets[h]=len(masks)
        sprites.append('{%d,%d,%d,%d,%d,%d,%d}'%(h,im.width,im.height,m['HotspotX'],m['HotspotY'],len(pixels),len(masks)))
        stride=(im.width+7)//8;bits=bytearray(stride*im.height);alpha=im.getchannel('A')
        for y in range(im.height):
            for x in range(im.width):
                if alpha.getpixel((x,y))>=128:bits[y*stride+x//8]|=1<<(x%8)
        masks.extend(bits);pixels.extend(im.tobytes())
    lines.append('static const WfGrassSprite death_sprites[]={'+','.join(sprites)+'};')
    lines.append('static const uint8_t death_masks[]={'+','.join(map(str,masks))+'};')
    for oid in (120,129):
        e=make_entity(oid);d=e.movement_data;h=objects[str(oid)]['Properties']['ObjectAnimations']['Animations'][str(e.animation)]['Directions'][0]['Frames'][0];m=metadata[h]
        if e.movement_type not in (0,5):raise ValueError('unsupported spawn movement')
        nodes=d.get('PathNodes',[])
        if any(n['Pause'] for n in nodes):raise ValueError('unsupported path pause')
        if nodes:
            lines.append(f'static const WfPathNode death_nodes_{oid}[]={{'+','.join('{%d,%d,%d,%d,%d,%d,%d}'%(n['Speed'],n['Direction'],n['Dx'],n['Dy'],n['Cos'],n['Sin'],n['Length']) for n in nodes)+'};')
        motion='{.type=%d,.node=%d,.path_direction=1,.moving=true,.loop=%s,.reverse=%s,.reposition=%s,%s}'%(e.movement_type,-1,'true' if d.get('Loop') else 'false','true' if d.get('Reverse') else 'false','true' if d.get('Reposition') else 'false',f'.nodes=death_nodes_{oid},.node_count={len(nodes)}' if nodes else '.node_count=0')
        entity='{.object=%d,.alive=true,.values={%s},.qualifiers={%s},.qualifier_count=%d,.mask={0,0,%d,%d,death_masks+%d,%d},.mask_offset_x=%d,.mask_offset_y=%d,.animation=%d}'%(oid,','.join(map(str,e.values)),','.join(map(str,e.qualifiers)),len(e.qualifiers),m['Width'],m['Height'],offsets[h],(m['Width']+7)//8,-m['HotspotX'],-m['HotspotY'],e.animation)
        lines.append(f'static const WfDeathTemplate death_template_{oid}={{.entity={entity},.motion={motion},.direction={e.direction}}};')
    lines.append(f'#define DEATH_BYTES {len(pixels)}')
    (ROOT/'native/source/grass_death_data.h').write_text('\n'.join(lines)+'\n')
    (ROOT/'native/romfs/grass-death.rgba').write_bytes(pixels)
    prepare(death=True)
    report_path=ROOT/'analysis/native-grass-death-data.json'
    report=json.loads(report_path.read_text())
    report.update(death_rule=1301,spawn_templates=[120,129],spawn_rgba_bytes=len(pixels),
                  sound_command={'handle':21,'flags':1,'hardware_playback':False},
                  spawn_motion_animation='Implemented in wf_grass_spawn_advance; explicit created-object phase only.',
                  limitations='Explicit grass hit/death fixture. Explosion expansion, pickup, forced restoration and main-loop scheduling remain pending.')
    report_path.write_text(json.dumps(report,indent=2))
    print('Complete death action projection; original spawn templates and',len(pixels),'RGBA bytes; flag 1 command only')
if __name__=='__main__':generate()
