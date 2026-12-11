"""Display state in original game coordinates; independent from screen scaling."""
def window_bounds(core):
    width,height=core.view_size;world_width,world_height=core.world_size
    left=max(0,min(int(core.camera[0]-width/2),max(0,world_width-width)))
    top=max(0,min(int(core.camera[1]-height/2),max(0,world_height-height)))
    return left,top,left+width,top+height

def scroll_camera(core,x,y,definitions):
    """Declared full-scene coordinate policy: local objects follow the window.

    This is the same metadata policy used by full-area reference comparisons,
    not a claim of a captured Windows-runtime scroll trace.
    """
    before=window_bounds(core);core.camera[:]=[x,y];after=window_bounds(core)
    for entity in core.entities:
        if entity.alive and definitions[str(entity.definition)]['Properties'].get('ObjectFlags',{}).get('Value',0)&2048:
            entity.x+=after[0]-before[0];entity.y+=after[1]-before[1]

def near_border(bounds,window,margin):
    x,y,width,height=bounds;left,top,right,bottom=window
    return x<=left+margin or x+width>=right-margin or y<=top+margin or y+height>=bottom-margin

def ink_alpha(effect,value):
    if effect==0:return 255
    if effect==1:return max(0,min(255,(128-value)*2))
    raise ValueError('unsupported ink effect')

def object_ink_alpha(definition):
    header=definition['Header'];effect,value=header['InkEffect'],header['InkEffectParam']
    if effect!=4096:return ink_alpha(effect,value)
    # 0x1000 is RGBA filtering, not a new blend mode. The extracted metadata
    # has a separate inverse BlendCoeff. Only neutral RGB is supported here.
    if value!=0 or header.get('RGBCoeff')!='0, 255, 255, 255':raise ValueError('unsupported RGBA filter color/parameter')
    coefficient=header.get('BlendCoeff')
    if type(coefficient)is not int or not 0<=coefficient<=255:raise ValueError('invalid RGBA blend coefficient')
    return 255-coefficient

def advance_effects(entity,elapsed_ms=20):
    if not entity.alive or entity.flash_interval==0:return
    entity.flash_clock+=elapsed_ms
    if entity.flash_clock>=entity.flash_interval:
        entity.flash_clock=0;entity.visible=not entity.visible
