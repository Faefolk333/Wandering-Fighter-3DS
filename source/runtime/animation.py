"""MMF sprite direction resolution and frame timing for reference validation."""
from event_core import UnsupportedRule

# Numeric IDs from the inspected runtime's AnimationIndex and alias table.
ALIASES=((3,1,2),(2,0,-1),(1,0,-1),(0,1,2),(0,-1,-1),
         (0,1,2),(0,1,2),(1,2,0),(0,1,2),(1,2,0),
         (0,1,2),(0,1,2),(-1,-1,-1),(-1,-1,-1),(-1,-1,-1),(-1,-1,-1))

def resolve_animation(definition,requested):
    animations=definition['Properties']['ObjectAnimations']['Animations']
    available={int(k) for k,a in animations.items() if any(d['Frames'] for d in a['Directions'])}
    if not available:raise UnsupportedRule('object has no usable animations')
    # MMF arrays are sparse, with count equal to highest index plus one.
    requested=min(int(requested),max(int(k) for k in animations))
    if requested in available:return requested
    requested=max(0,requested)
    if requested<len(ALIASES):
        for alias in ALIASES[requested]:
            # Preserve the inspected runtime's early break on absent alias.
            if alias==-1 or alias not in available:break
            return alias
    return min(available)

def direction_data(definition,entity):
    animations=definition['Properties']['ObjectAnimations']['Animations']
    animation=animations[str(resolve_animation(definition,entity.animation))]
    directions={d['Index']:d for d in animation['Directions'] if d['Frames']}
    if not directions:raise UnsupportedRule('animation has no image directions')
    requested=entity.direction&31
    if requested in directions:
        return directions[requested]
    # The generated Chowdren dirs[32] table resolves a UNIQUE nearest image
    # first; only a distance tie is NULL and reaches the runtime history walk.
    # Do not apply that walk directly to the raw sparse animation directions.
    distances={index:min((index-requested)&31,(requested-index)&31)for index in directions}
    nearest=min(distances.values())
    closest=[index for index,distance in distances.items()if distance==nearest]
    if len(closest)==1:return directions[closest[0]]
    step=-1 if entity.last_image_direction!=-1 and ((requested-entity.last_image_direction)&31)<=15 else 1
    for offset in range(1,33):
        candidate=(requested+offset*step)&31
        if candidate in closest:return directions[candidate]
    raise UnsupportedRule('no usable image direction')

def advance_animation(definition,entity):
    if entity.kind!=2 or not entity.alive:return
    entity.animation=resolve_animation(definition,entity.animation)
    data=direction_data(definition,entity)
    if data['Index']==entity.direction&31:entity.last_image_direction=data['Index']
    key=(entity.animation,data['Index'])
    if entity.animation_key!=key:
        entity.animation_key=key
        entity.animation_loops=data['Repeat'] if data['Repeat'] else -1
        if entity.frame>=len(data['Frames']):entity.frame=0
    if not entity.animating or entity.animation_loops==0:return
    entity.animation_clock+=int(data['MaximumSpeed'])
    while entity.animation_clock>100:
        entity.animation_clock-=100;entity.frame+=1
        if entity.frame<len(data['Frames']):continue
        if entity.animation_loops>0:entity.animation_loops-=1
        if entity.animation_loops==0:
            entity.frame=len(data['Frames'])-1;entity.finished=True
            return
        entity.frame=data['RepeatFrame']
        if not 0<=entity.frame<len(data['Frames']):raise UnsupportedRule('invalid repeat frame')
