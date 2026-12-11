"""MMF's 32-direction convention: right=0, up=8, left=16, down=24."""
import math

def direction_vector(direction):
    direction&=31
    cardinal={0:(1,0),8:(0,-1),16:(-1,0),24:(0,1)}
    if direction in cardinal:return cardinal[direction]
    angle=direction*math.tau/32
    return math.cos(angle),-math.sin(angle)

def aim_direction(x,y,target_x,target_y):
    angle=math.atan2(y-target_y,target_x-x)%math.tau
    return int(angle*32/math.tau)&31

def rotated_offset(x,y,direction):
    cosine,sine=direction_vector(direction)
    return int(x*cosine-y*sine),int(x*sine+y*cosine)
