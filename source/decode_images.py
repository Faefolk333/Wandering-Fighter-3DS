"""Decode the game's MMF2 build-257 BGR24 images, including pixel RLE row padding.

The generic Nebula decoder skips encoded bytes at odd-width row boundaries.
This game instead RLE-encodes the padding pixel as part of the pixel stream.
"""
import json
import numpy as np
from pathlib import Path
from PIL import Image

ROOT=Path(__file__).resolve().parent
DATA=ROOT/'extracted'
meta=json.loads((DATA/'raw-images.json').read_text())
report=[]
for m in meta:
    assert m['GraphicMode']==4 and m['Flags'] in (0,4),m
    w,h=m['Width'],m['Height']
    stride=w+(w%2)
    target=stride*h*3
    raw=(DATA/'raw-images'/f"{m['Handle']}.bin").read_bytes()
    if m['Flags']==0:
        assert len(raw)==target,(m,len(raw),target)
        bgr=raw
    else:
        bgr=bytearray();pos=0
        while len(bgr)<target:
            count=raw[pos];pos+=1
            assert count!=0,(m['Handle'],len(bgr),target)
            if count>128:
                n=count-128
                bgr.extend(raw[pos:pos+n*3]);pos+=n*3
            else:
                bgr.extend(raw[pos:pos+3]*count);pos+=3
        assert len(bgr)==target,(m['Handle'],len(bgr),target)
        assert all(b==0 for b in raw[pos:]),(m['Handle'],pos,len(raw))
    transparent=m['Transparent'] & 0xffffff
    # Keep odd-width padding in the decoded BGR stream, then crop it as
    # before. Vectorization changes no pixels or transparency decisions.
    rgb=np.frombuffer(bgr,dtype=np.uint8).reshape(h,stride,3)[:,:w,::-1]
    rgba=np.empty((h,w,4),dtype=np.uint8);rgba[:,:,:3]=rgb
    key=np.array([(transparent>>16)&255,(transparent>>8)&255,transparent&255],dtype=np.uint8)
    rgba[:,:,3]=np.where(np.all(rgb==key,axis=2),0,255)
    Image.fromarray(rgba).save(DATA/'images'/f"{m['Handle']}.png",compress_level=1)
    report.append(m['Handle'])
(DATA/'decoder-validation.json').write_text(json.dumps(dict(decoded=len(report),errors=0,checks='Exact decoded pixel length, supported format, RLE terminator, odd-width row padding'),indent=2),encoding='utf-8')
print('Decoded and validated',len(report),'images')
