"""Export explicit visual projection of AREA 1 events 219..815.

Legs/torso/sword/shield actions are projected; this is not damage logic.
Every projected condition/action is checked, never silently approximated.
"""
import json
import sys
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from prepare_preview import objects,metadata,DATA,scenes
from compile_native_rules import postfix

def generate():
    original=json.loads((DATA/'ir-04.json').read_text())['events']
    events=original[219:816]+original[946:953]
    parts=(76,77,78,79,113)
    lines=['/* Generated visual projection of original events 219..815. */']
    positions=[]
    for part in parts:
        instances=[i for i in scenes[4]['instances'] if i['ObjectInfo']==part]
        assert len(instances)==1
        positions.append('{%d,%d}'%(instances[0]['PositionX'],instances[0]['PositionY']))
    lines.append('static const int body_initial_positions[][2]={'+','.join(positions)+'};')
    rows=[]
    for e in events:
        conditions=[]
        edge=False
        for c in e['conditions']:
            if (c['type'],c['code'])==(-1,-7):
                assert not c['otherFlags']&1
                edge=True;continue
            assert c['type']==2 and c['code'] in (-27,-1) and c['objectId'] in (1,77,80,82)
            p=c['parameters'];data=p[1 if c['code']==-27 else 0]['data'];value=postfix(data)
            assert len(value)==1 and value[0][0]=='WF_E_NUMBER'
            index=p[0]['data']['Value'] if c['code']==-27 else -1
            conditions.append('{%d,%d,%d,%d,%.17g}'%(c['objectId'],index,data['Comparison'],c['otherFlags']&1,value[0][3]))
        actions=[]
        for a in e['actions']:
            assert a['type']==2 and a['code'] in (1,17,23)
            if a['objectId'] not in parts:
                assert e['index'] in (297,298) # Explicit direction projection only.
                continue
            p=a['parameters'][0]['data'];code=a['code']
            if code==1:
                assert (p['PositionFlags']['Value'],p['ObjectInfoParent']) in ((8,80),(10,77),(8,78),(8,65535))
                x,y=p['X'],p['Y'];value=p['ObjectInfoParent']
            else:
                v=postfix(p);assert len(v)==1 and v[0][0]=='WF_E_NUMBER'
                value=v[0][3];x=y=0
                if code==23 and a['parameters'][0]['code']!=22:
                    assert int(value)>0 and int(value)&(int(value)-1)==0
                    value=int(value).bit_length()-1
            actions.append('{%d,%d,%d,%d,%d}'%(parts.index(a['objectId']),code,value,x,y))
        k=e['index']
        lines += [f'static const BodyCondition bc{k}[]={{'+','.join(conditions)+'};',
                  f'static const BodyAction ba{k}[]={{'+','.join(actions)+'};']
        rows.append('{bc%d,%d,ba%d,%d,%s,%d}'%(k,len(conditions),k,len(actions),'true' if edge else 'false',k))
    lines.append('static const BodyRule body_rules[]={'+','.join(rows)+'};')
    handles=set()
    for part in parts:
        bank=[]
        for aid,a in objects[str(part)]['Properties']['ObjectAnimations']['Animations'].items():
            directions=[]
            for d in a['Directions']:
                if not d['Frames']:continue
                name=f'bi{part}_{aid}_{d["Index"]}'
                lines.append(f'static const int {name}[]={{'+','.join(map(str,d['Frames']))+'};')
                handles.update(d['Frames'])
                directions.append('{%d,%d,%d,%d,%s,%d}'%(d['Index'],d['MaximumSpeed'],d['Repeat'],d['RepeatFrame'],name,len(d['Frames'])))
            if not directions:continue
            name=f'bd{part}_{aid}'
            lines.append(f'static const WfAnimationDirection {name}[]={{'+','.join(directions)+'};')
            bank.append('{%s,%s,%d}'%(aid,name,len(directions)))
        lines.append(f'static const WfAnimation body_bank_{part}[]={{'+','.join(bank)+'};')
    sprites=[];blob=bytearray();masks=bytearray()
    for h in sorted(handles):
        m=metadata[h];im=Image.open(DATA/'images'/f'{h}.png').convert('RGBA')
        sprites.append('{%d,%d,%d,%d,%d,%d,%d,%d,%d}'%(h,im.width,im.height,m['HotspotX'],m['HotspotY'],len(blob),m['ActionPointX'],m['ActionPointY'],len(masks)))
        stride=(im.width+7)//8;bits=bytearray(stride*im.height);alpha=im.getchannel('A')
        for y in range(im.height):
            for x in range(im.width):
                if alpha.getpixel((x,y))>=128:bits[y*stride+x//8]|=1<<(x%8)
        masks.extend(bits)
        blob.extend(im.tobytes())
    lines.append('static const BodySprite body_sprites[]={'+','.join(sprites)+'};')
    lines.append('static const uint8_t body_masks[]={'+','.join(map(str,masks))+'};')
    lines.append(f'#define BODY_BYTES {len(blob)}')
    (ROOT/'native/source/body_data.h').write_text('\n'.join(lines)+'\n')
    (ROOT/'native/romfs/body.rgba').write_bytes(blob)
    print(len(events),'projected visual rules;',len(handles),'original images;',len(blob),'RGBA bytes')
if __name__=='__main__':generate()
