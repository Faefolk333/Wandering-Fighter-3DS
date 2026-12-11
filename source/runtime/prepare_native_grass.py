"""Export original object 246 and a separate background without its instances.

Never replaces the released prototype's background or packages a game.
"""
import json,sys
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from prepare_preview import objects,scenes,metadata,DATA
from compile_native_rules import postfix

def generate():
    events=json.loads((DATA/'ir-04.json').read_text())['events']
    # This explicit projection must fail if the extracted rule shape changes.
    for index in (1292,1293,1294):
        e=events[index]
        if e['flags']&(1<<14):raise ValueError('inactive grass rule')
    c=events[1292]['conditions'];a=events[1292]['actions']
    if len(c)!=1 or len(a)!=1 or (c[0]['type'],c[0]['code'],c[0]['objectId'])!=(2,-27,246) or (a[0]['type'],a[0]['code'],a[0]['objectId'])!=(2,17,246):raise ValueError('grass reaction shape')
    def alt(condition,index,comparison,value):
        return (condition['type'],condition['code'],condition['objectId'],condition['otherFlags']&1)==(2,-27,246,0) and condition['parameters'][0]['data']['Value']==index and condition['parameters'][1]['data']['Comparison']==comparison and postfix(condition['parameters'][1]['data'])==[('WF_E_NUMBER',0,0,value)]
    if not alt(c[0],1,0,1) or a[0]['parameters'][0]['data']['Value']!=13:raise ValueError('grass reaction values')
    c=events[1293]['conditions'];a=events[1293]['actions']
    if len(c)!=2 or len(a)!=1 or (c[0]['type'],c[0]['code'],c[0]['otherFlags']&1)!=(-4,-4,0) or not alt(c[1],2,5,0):raise ValueError('grass timer shape')
    delay=c[0]['parameters'][0]['data']['Delay']
    def action(instruction,code,index,value):
        return (instruction['type'],instruction['code'],instruction['objectId'])==(2,code,246) and instruction['parameters'][0]['data']['Value']==index and postfix(instruction['parameters'][1]['data'])==[('WF_E_NUMBER',0,0,value)]
    if delay<=0 or not action(a[0],33,2,1):raise ValueError('grass timer action')
    c=events[1294]['conditions'];a=events[1294]['actions']
    if len(c)!=1 or len(a)!=1 or not alt(c[0],2,2,0) or not action(a[0],31,1,0):raise ValueError('grass reset shape')
    animations=objects['246']['Properties']['ObjectAnimations']['Animations']
    initial='0' if '0' in animations else next(iter(animations))
    direction=animations[initial]['Directions'][0]['Index']
    lines=['/* Original object 246 and verified reaction projection 1292..1294. */',f'#define GRASS_REACTION_DELAY {delay}',f'#define GRASS_INITIAL_ANIMATION {initial}',f'#define GRASS_INITIAL_DIRECTION {direction}']
    handles=set();bank=[]
    for aid,animation in objects['246']['Properties']['ObjectAnimations']['Animations'].items():
        dirs=[]
        for d in animation['Directions']:
            if not d['Frames']:continue
            name=f'grass_images_{aid}_{d["Index"]}'
            lines.append(f'static const int {name}[]={{'+','.join(map(str,d['Frames']))+'};')
            handles.update(d['Frames'])
            dirs.append('{%d,%d,%d,%d,%s,%d}'%(d['Index'],d['MaximumSpeed'],d['Repeat'],d['RepeatFrame'],name,len(d['Frames'])))
        if not dirs:continue
        name=f'grass_dirs_{aid}'
        lines.append(f'static const WfAnimationDirection {name}[]={{'+','.join(dirs)+'};')
        bank.append('{%s,%s,%d}'%(aid,name,len(dirs)))
    lines.append('static const WfAnimation grass_bank[]={'+','.join(bank)+'};')
    pixels=bytearray();masks=bytearray();sprites=[]
    for handle in sorted(handles):
        m=metadata[handle]
        with Image.open(DATA/'images'/f'{handle}.png') as source:im=source.convert('RGBA')
        sprites.append('{%d,%d,%d,%d,%d,%d,%d}'%(handle,im.width,im.height,m['HotspotX'],m['HotspotY'],len(pixels),len(masks)))
        bits=bytearray(((im.width+7)//8)*im.height);alpha=im.getchannel('A')
        for y in range(im.height):
            for x in range(im.width):
                if alpha.getpixel((x,y))>=128:bits[y*((im.width+7)//8)+x//8]|=1<<(x%8)
        masks.extend(bits);pixels.extend(im.tobytes())
    lines.append('static const WfGrassSprite grass_sprites[]={'+','.join(sprites)+'};')
    lines.append('static const uint8_t grass_masks[]={'+','.join(map(str,masks))+'};')
    lines.append(f'#define GRASS_BYTES {len(pixels)}')
    (ROOT/'native/source/grass_data.h').write_text('\n'.join(lines)+'\n')
    (ROOT/'native/romfs/grass.rgba').write_bytes(pixels)
    scene=scenes[4];background=Image.new('RGBA',(scene['width'],scene['height']))
    baked=Image.new('RGBA',background.size);instances=0
    for inst in sorted(scene['instances'],key=lambda i:i['Layer']):
        obj=objects[str(inst['ObjectInfo'])];p=obj['Properties']
        if obj['Header']['Type']!=2 or not obj['Name'].startswith(('sol ','porte ','monstre ','animal house','goldie')) or inst['PositionY']<200:continue
        if not(p['NewObjectFlags']['Value']&8) or p['ObjectFlags']['Value']&(1<<17):continue
        animations=p['ObjectAnimations']['Animations'];animation=animations.get('0',next(iter(animations.values()),{}));dirs=animation.get('Directions',[])
        if not dirs or not dirs[0]['Frames']:continue
        handle=dirs[0]['Frames'][0];m=metadata[handle]
        with Image.open(DATA/'images'/f'{handle}.png') as source:im=source.convert('RGBA')
        xy=(inst['PositionX']-m['HotspotX'],inst['PositionY']-m['HotspotY'])
        baked.alpha_composite(im,xy)
        if inst['ObjectInfo']==246:instances+=1
        else:background.alpha_composite(im,xy)
    # Verify the reconstruction before exporting the unbaked variant.
    if baked.tobytes()!=(ROOT/'native/romfs/area1.rgba').read_bytes():raise ValueError('background reconstruction differs from existing art')
    (ROOT/'native/romfs/area1-grass-background.rgba').write_bytes(background.tobytes())
    (ROOT/'analysis/native-grass-assets.json').write_text(json.dumps({'object':246,'instances':instances,'images':sorted(handles),'bytes':len(pixels),'reaction_rules':[1292,1293,1294],'delay_ms':delay,'background_reconstruction':'exact match before exclusion','limitations':'Separate live grass slice; no death/spawn/drop/forced-animation restoration or main-loop integration.'},indent=2))
    print(instances,'grass instances;',len(handles),'original images;',len(pixels),'RGBA bytes; background reconstruction exact')
if __name__=='__main__':generate()
