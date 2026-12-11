"""Reconstruct static backdrop layers from extracted MMF2 instances (not game logic)."""
import json
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent
DATA = ROOT / 'extracted'
OUT = ROOT / 'preview'
OUT.mkdir(exist_ok=True)

def read(name):
    doc = json.loads((DATA / name).read_text(encoding='utf-8'))
    refs = {}
    def collect(x):
        if isinstance(x, dict):
            if '$id' in x: refs[x['$id']] = x
            for v in x.values(): collect(v)
        elif isinstance(x, list):
            for v in x: collect(v)
    collect(doc)
    def resolve(x):
        if isinstance(x, dict):
            if '$ref' in x: return resolve(refs[x['$ref']])
            return {k: resolve(v) for k,v in x.items() if k != '$id'}
        if isinstance(x, list): return [resolve(v) for v in x]
        return x
    return resolve(doc)

objects = read('objects.json')['Items']
scenes = read('scenes.json')
metadata = {i['Handle']:i for i in read('images.json')}
if (DATA/'sprite-points.json').exists():
    for point in read('sprite-points.json'):metadata[point['Handle']].update(point)
def render_all(indices=None):
 report = []
 for scene in scenes:
    if indices is not None and scene['index'] not in indices:continue
    if not scene['name'].startswith('AREA '): continue
    canvas = Image.new('RGBA', (scene['width'],scene['height']), (0,0,0,255))
    drawn, missing = 0, []
    for inst in sorted(scene['instances'],key=lambda i:i['Layer']):
        obj = objects[str(inst['ObjectInfo'])]
        props = obj['Properties']
        kind = obj['Header']['Type']
        ox, oy = 0, 0
        if kind == 1:
            handle = props['Image']
        elif kind == 2:
            if not (props['NewObjectFlags']['Value'] & 8): continue
            if props['ObjectFlags']['Value'] & (1<<17): continue
            anims = props['ObjectAnimations']['Animations']
            if not anims: continue
            anim = anims.get('0', next(iter(anims.values())))
            dirs = anim['Directions']
            if not dirs or not dirs[0]['Frames']: continue
            handle = dirs[0]['Frames'][0]
            ox,oy = metadata[handle]['HotspotX'],metadata[handle]['HotspotY']
        else: continue
        path = DATA / 'images' / f"{handle}.png"
        if not path.exists():
            missing.append(handle); continue
        sprite = Image.open(path).convert('RGBA')
        canvas.alpha_composite(sprite,(inst['PositionX']-ox, inst['PositionY']-oy))
        drawn += 1
    canvas.convert('RGB').save(OUT / f"scene-{scene['index']:02}.png")
    report.append(dict(index=scene['index'],name=scene['name'],width=scene['width'],height=scene['height'],drawn=drawn,missing=missing,events=scene['events']))
 (OUT/'report.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
 print(json.dumps(report[:2]))

if __name__ == '__main__': render_all()
