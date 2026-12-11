"""Fixed 50-Hz reference motion. Unsupported movement stays explicit."""
import math
from event_core import UnsupportedRule
from geometry import direction_vector

def move(entity,dx,dy):
    entity.move_fraction_x+=dx;entity.move_fraction_y+=dy
    ix=math.floor(entity.move_fraction_x+1e-12);iy=math.floor(entity.move_fraction_y+1e-12)
    entity.move_fraction_x-=ix;entity.move_fraction_y-=iy
    entity.x+=ix;entity.y+=iy
    return ix,iy

def enter_node(entity,index):
    node=entity.movement_data['PathNodes'][index]
    if node['Pause']:raise UnsupportedRule('path pauses not implemented')
    entity.path_node=index;entity.path_remaining=node['Length']
    entity.path_travel_x=entity.path_travel_y=0
    entity.direction=(node['Direction']+(16 if entity.path_direction<0 else 0))%32;entity.speed=node['Speed']
    entity.max_speed=node['Speed']

def advance_path(entity):
    data=entity.movement_data;nodes=data['PathNodes']
    if not nodes:raise UnsupportedRule('empty path')
    if entity.path_node==-2 or not entity.moving:return
    if entity.path_node==-1:enter_node(entity,0)
    if entity.speed==0:return
    node=nodes[entity.path_node]
    distance=min(entity.speed/8,entity.path_remaining)
    dx,dy=move(entity,node['Cos']/16384*distance*entity.path_direction,
               node['Sin']/16384*distance*entity.path_direction)
    entity.path_travel_x+=dx;entity.path_travel_y+=dy
    entity.path_remaining-=distance
    if entity.path_remaining>0:return
    entity.x+=node['Dx']*entity.path_direction-entity.path_travel_x
    entity.y+=node['Dy']*entity.path_direction-entity.path_travel_y
    entity.move_fraction_x=entity.move_fraction_y=0
    next_node=entity.path_node+entity.path_direction
    if 0<=next_node<len(nodes):enter_node(entity,next_node);return
    if data['Reverse'] and entity.path_direction==1:
        entity.path_direction=-1;enter_node(entity,entity.path_node);return
    if not data['Reverse'] and entity.path_direction==1 and data['Reposition']:
        entity.x-=sum(n['Dx'] for n in nodes);entity.y-=sum(n['Dy'] for n in nodes)
    if not data['Loop']:
        entity.path_node=-2;entity.path_finished_pulse=True;return
    if data['Reverse'] or entity.path_direction==-1:entity.path_direction=-entity.path_direction
    enter_node(entity,(entity.path_node+entity.path_direction)%len(nodes))

def advance_motion(entity):
    entity.path_finished_pulse=False
    if not entity.alive or entity.movement_type==0:return
    if entity.movement_type==5:advance_path(entity);return
    if entity.movement_type!=4:raise UnsupportedRule(f'movement type {entity.movement_type} not implemented')
    if entity.movement_data.get('Decelerate',0):raise UnsupportedRule('ball deceleration not implemented')
    if not entity.moving or entity.speed==0:return
    vx,vy=direction_vector(entity.direction)
    dx=vx*entity.speed/8
    dy=vy*entity.speed/8
    # Original movement carries fractions separately and floors displacement,
    # including negative movement, instead of truncating the object position.
    move(entity,dx,dy)
