"""Use local Windows fonts without requiring optional font installations."""
import os
from functools import lru_cache
from pathlib import Path
from PIL import ImageFont

@lru_cache(maxsize=32)
def load_font(name,size):
    folder=Path(os.environ.get('WINDIR','C:/Windows'))/'Fonts'
    fallback='cour.ttf' if name.lower().startswith('cour') else 'arialbd.ttf' if name.lower() in ('framd.ttf','fram dcn.ttf','framdcn.ttf','arialbd.ttf') else 'arial.ttf'
    for candidate in dict.fromkeys((name,fallback,'segoeui.ttf')):
        path=folder/candidate
        if path.is_file():
            if candidate!=name:print('FONT FALLBACK:',name,'->',candidate,flush=True)
            return ImageFont.truetype(str(path),size)
    print('FONT FALLBACK:',name,'-> Pillow built-in font',flush=True)
    return ImageFont.load_default(size=size)
