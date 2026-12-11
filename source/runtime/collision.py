"""Original sprite alpha collision, independent from rendering and screen scaling."""
from dataclasses import dataclass
from pathlib import Path
from functools import lru_cache
from PIL import Image
import numpy as np
from event_core import UnsupportedRule
from animation import direction_data

@lru_cache(maxsize=4096)
def _image_rows(path,modified,size,box):
    # Immutable pixel masks can be shared by freshly created scene cores.
    # Include file identity so regenerated inputs never reuse stale masks.
    with Image.open(path) as source:
        w,h=source.size
        if box:return w,h,((1<<w)-1,)*h
        alpha=np.asarray(source.convert('RGBA').getchannel('A'))
    packed=np.packbits(alpha>=128,axis=1,bitorder='little')
    return w,h,tuple(int.from_bytes(row.tobytes(),'little') for row in packed)

@dataclass
class Shape:
    x:int
    y:int
    width:int
    height:int
    rows:tuple

    def intersects(self,other):
        left=max(self.x,other.x);right=min(self.x+self.width,other.x+other.width)
        top=max(self.y,other.y);bottom=min(self.y+self.height,other.y+other.height)
        if left>=right or top>=bottom:return False
        bits=(1<<(right-left))-1
        for y in range(top,bottom):
            a=(self.rows[y-self.y]>>(left-self.x))&bits
            b=(other.rows[y-other.y]>>(left-other.x))&bits
            if a&b:return True
        return False

class SpriteCollision:
    def __init__(self,definitions,metadata,image_directory):
        self.definitions=definitions;self.metadata=metadata
        self.directory=Path(image_directory);self.cache={}
        self.background=[]

    def pixels(self,handle,box=False):
        key=(handle,box)
        if key not in self.cache:
            path=(self.directory/f'{handle}.png').resolve();stat=path.stat()
            self.cache[key]=_image_rows(str(path),stat.st_mtime_ns,stat.st_size,box)
        return self.cache[key]

    def sprite(self,entity):
        definition=self.definitions[str(entity.definition)]
        p=definition['Properties']
        if definition['Header']['Type']==1:
            handle=p['Image'];hx=hy=0;box=p.get('CollisionType',0)!=0
        elif definition['Header']['Type']==2:
            direction=direction_data(definition,entity)
            frames=direction['Frames']
            if not frames or not 0<=entity.frame<len(frames):raise UnsupportedRule('invalid animation frame')
            handle=frames[entity.frame];m=self.metadata[handle]
            hx,hy=m['HotspotX'],m['HotspotY']
            box=bool(p['NewObjectFlags']['Value']&4)
        else:raise UnsupportedRule('non-sprite collision shape')
        return handle,hx,hy,box

    def action_point(self,entity):
        handle,hx,hy,_=self.sprite(entity)
        m=self.metadata[handle]
        if 'ActionPointX' not in m:raise UnsupportedRule('original action point metadata missing')
        return entity.x-hx+m['ActionPointX'],entity.y-hy+m['ActionPointY']

    def shape(self,entity):
        if entity.kind==0:
            p=self.definitions[str(entity.definition)]['Properties']
            if p['Shape']['ShapeType']!=2 or p['CollisionType']!=1:
                raise UnsupportedRule('unsupported quick backdrop collision shape')
            w,h=p['Width'],p['Height']
            if w<0 or h<0:raise UnsupportedRule('negative quick backdrop dimensions')
            if p.get('ObstacleType')==2:h=min(h,6)
            return Shape(int(entity.x),int(entity.y),w,h,((1<<w)-1,)*h)
        if entity.kind in (3,7):
            x,y,w,h=self.bounds(entity)
            return Shape(x,y,w,h,((1<<w)-1,)*h)
        handle,hx,hy,box=self.sprite(entity)
        w,h,rows=self.pixels(handle,box)
        # Platform backdrops have a shallow top collision surface, not a
        # solid decorative underside. Keep fine alpha / transparent edges.
        if entity.kind==1 and self.definitions[str(entity.definition)]['Properties'].get('ObstacleType')==2:
            h=min(h,6);rows=rows[:h]
        return Shape(int(entity.x)-hx,int(entity.y)-hy,w,h,rows)

    def bounds(self,entity):
        p=self.definitions[str(entity.definition)]['Properties']
        if entity.kind==3:
            text=p['ObjectParagraphs']
            return int(entity.x),int(entity.y),text['Width'],text['Height']
        if entity.kind==7:
            counter=p['ObjectCounter'];kind=counter['DisplayType']
            if kind==0:return int(entity.x),int(entity.y),0,0
            if kind==1:
                if entity.counter!=int(entity.counter):raise UnsupportedRule('fractional counter formatting not implemented')
                text=str(int(entity.counter))
                if counter['IntDigitPadding']:text=text.zfill(counter['IntDigitCount'])
                sizes=[self.metadata[counter['Frames'][int(c) if c.isdigit() else 10]] for c in text]
                width=sum(m['Width'] for m in sizes);height=max(m['Height'] for m in sizes)
                return int(entity.x)-width,int(entity.y)-height,width,height
            if kind==3:
                frames=counter['Frames'];minimum,maximum=entity.counter_min,entity.counter_max
                index=0 if maximum<=minimum else int((entity.counter-minimum)*(len(frames)-1)/(maximum-minimum))
                m=self.metadata[frames[max(0,min(len(frames)-1,index))]]
                return int(entity.x),int(entity.y),m['Width'],m['Height']
            if kind in (2,4):return int(entity.x),int(entity.y),counter['Width'],counter['Height']
            raise UnsupportedRule('unknown counter display bounds')
        shape=self.shape(entity)
        return shape.x,shape.y,shape.width,shape.height

    def overlaps(self,a,b):return self.shape(a).intersects(self.shape(b))
    def overlaps_background(self,entity):
        shape=self.shape(entity)
        return any(shape.intersects(b) for b in self.background)
