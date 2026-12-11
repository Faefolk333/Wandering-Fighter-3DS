"""Explicit sprite sleep policy from original flags and vendored layer bounds."""
def manual_sleep(definition):
    if definition['Header']['Type']!=2:return False
    flags=definition['Properties']['ObjectFlags']['Value']
    return bool(flags&32768)and not bool(flags&16384)

def outside_activation_bounds(shape,window):
    x,y=window
    return shape.x>x+384 or shape.y>y+216 or shape.x+shape.width<x-64 or shape.y+shape.height<y-16

def inactive(core,entity,definitions):
    if not manual_sleep(definitions[str(entity.definition)]):return False
    from presentation import window_bounds
    return outside_activation_bounds(core.collision.shape(entity),window_bounds(core)[:2])

def auto_kill(definition):
    return definition['Header']['Type']==2 and not definition['Properties']['ObjectFlags']['Value']&(8192|32768)

def far_projectile(core,entity,definitions):
    if not entity.projectile or not auto_kill(definitions[str(entity.definition)]):return False
    shape=core.collision.shape(entity);width,height=core.world_size
    # World-space, dimension-extended inspected480/300 margins, not camera/TTL.
    return (shape.x < -480-shape.width or shape.y < -300-shape.height or
            shape.x+shape.width > width+480+shape.width or shape.y+shape.height > height+300+shape.height)
