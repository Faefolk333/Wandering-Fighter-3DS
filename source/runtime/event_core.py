"""Reference executor for extracted MMF2 rules. Unsupported semantics fail closed.

Used on PC to validate original event logic before translating the executor to
the native runtime. It is not currently wired into the 3DS game loop.
"""
from dataclasses import dataclass, field
from collections import defaultdict
import operator, random, math
from geometry import aim_direction,rotated_offset
from input_state import InputState
from save_state import IniCursor,MemorySaveStore
from presentation import window_bounds,near_border,ink_alpha
from audio_state import AudioState

class UnsupportedRule(RuntimeError): pass

def compare(a,b,mode):
    return (operator.eq,operator.ne,operator.le,operator.lt,operator.ge,operator.gt)[mode](a,b)

@dataclass(eq=False)
class Entity:
    definition: int
    x: float=0
    y: float=0
    values: list=field(default_factory=lambda:[0]*32)
    qualifiers: tuple=()
    kind: int=2
    counter: float=0
    counter_min: float=float('-inf')
    counter_max: float=float('inf')
    animation: int=0
    frame: int=0
    direction: int=0
    speed: float=0
    max_speed: float=0
    stopped_speed: float=0
    moving: bool=True
    alive: bool=True
    destroyed_at_ms: int=None
    visible: bool=True
    opacity: int=255
    ink_override: bool=False
    flash_interval: int=0
    flash_clock: int=0
    animating: bool=True
    finished: bool=False
    paragraph: int=0
    layer: int=0
    z_order: int=0
    last_image_direction: int=-1
    animation_clock: int=0
    animation_loops: int=-1
    animation_key: tuple=None
    movement_type: int=0
    projectile: bool=False
    movement_data: dict=field(default_factory=dict)
    move_fraction_x: float=0
    move_fraction_y: float=0
    path_node: int=-1
    path_finished_pulse: bool=False
    path_direction: int=1
    path_remaining: float=0
    path_travel_x: int=0
    path_travel_y: int=0

class EventCore:
    # Explicit supported surface. Counts are not proof of gameplay parity.
    CONDITIONS={(-1,-1),(-1,-6),(-1,-7),(-3,-1),(-6,-1),(-6,-2),(-1,-8),(-4,-1),(-4,-2),(-4,-3),(-4,-4),(32,-85),(32,-87),(32,-98)}
    OBJECT_CONDITIONS={-27,-16,-17,-15,-1,-2,-3,-8,-4,-14,-23,-13,-32,-30,-34,-21,-22}
    ACTIONS={(-1,0),(-1,3),(-1,6),(-1,7),(-3,2),(-3,4),(-3,6),(-3,7),(-3,8),(-3,9),(-6,0),(-5,0),(33,80),(33,81),(33,86),(33,87)}
    OBJECT_ACTIONS={1,2,3,4,5,6,14,15,16,17,23,24,26,27,28,29,30,31,32,33,38,81,82}

    def __init__(self,entities=(),seed=0):
        self.entities=list(entities);self.selected={};self.globals=[0]*64
        self.groups={};self.keys=set();self.pressed=set();self.time_ms=0
        self.frame_index=0;self.pending_frame=None;self.ended=False;self.camera=[160,100]
        self.once=set();self.previous={};self.every={};self.rng=random.Random(seed)
        self.timer_edges=set() # TimerEquals crosses once, before later filters
        self.unsupported=defaultdict(int)
        self.collision=None
        self.contact_dispatch=None # optional explicit first-entry scheduler
        self.factory=None
        self.joystick=InputState()
        self.inis={};self.save_store=MemorySaveStore()
        self.view_size=(320,200);self.world_size=(320,200)
        self.audio=AudioState()
        self.animation_resolver=None
        self.global_object_values={}
        self.global_object_counters={}

    CONDITIONS=CONDITIONS|{(-2,-1),(-2,-2)}
    ACTIONS=ACTIONS|{(-2,0),(-2,1),(-2,2),(-2,3),(-2,5),(32,24)}

    def position(self,data,parent=None):
        flags=data.get('PositionFlags',data.get('CreateFlags',{})).get('Value',0)
        x,y=data['X'],data['Y'];layer=data.get('Layer',0);direction=None
        if parent is not None:
            if flags&1:x,y=rotated_offset(x,y,parent.direction)
            px,py=parent.x,parent.y
            if flags&2:
                if self.collision is None:raise UnsupportedRule('action point service not attached')
                px,py=self.collision.action_point(parent)
            x+=px;y+=py;layer=parent.layer
            if flags&4:direction=parent.direction
        if direction is None and data.get('Direction',0):
            mask=data['Direction'];direction=self.rng.choice([i for i in range(32) if mask&(1<<i)])
        return x,y,layer,direction

    def target_position(self,data,current):
        parent_id=data['ObjectInfoParent']
        parent=None if parent_id==65535 else self.entity(parent_id,current)
        return self.position(data,parent)[:2]

    def shoot(self,ins,current):
        if self.factory is None:raise UnsupportedRule('object factory not attached')
        if self.collision is None:raise UnsupportedRule('action point service not attached')
        data=ins['parameters'][0]['data'];flags=data['ShootFlags']['Value']
        if data['X'] or data['Y']:raise UnsupportedRule('nonzero launch offset needs original trace verification')
        x,y=self.collision.action_point(current)
        if ins['code']==30:
            parent=ins['parameters'][1]['data']['ObjectInfoParent']
            if getattr(self,'empty_position_noop',False)and parent!=65535 and not self.targets(parent):return
            tx,ty=self.target_position(ins['parameters'][1]['data'],current)
            direction=aim_direction(x,y,tx,ty)
        elif flags&4:direction=current.direction
        else:
            choices=[i for i in range(32) if data['Direction']&(1<<i)]
            if not choices:raise UnsupportedRule('empty launch direction mask')
            direction=self.rng.choice(choices)
        oid=data['ObjectInfo'];entity=self.factory(oid,x,y)
        entity.layer=current.layer;entity.direction=direction
        entity.z_order=max((e.z_order for e in self.entities if e.alive and e.layer==entity.layer),default=-1)+1
        # Launching replaces the object's default movement, even a path.
        entity.projectile=True;entity.movement_type=4;entity.movement_data={}
        entity.speed=entity.max_speed=data['ShootSpeed'];entity.moving=True
        entity.move_fraction_x=entity.move_fraction_y=0
        entity.path_node=-1
        self.entities.append(entity);self.selected[oid]=[entity]
        return entity

    def create(self,data):
        if self.factory is None:raise UnsupportedRule('object factory not attached')
        oid=data['ObjectInfo'];parent_id=data['ObjectInfoParent']
        # Destruction is deferred in the inspected runtime. Keep the selected
        # parent's position available for later Create actions in this event,
        # even though it is already absent from live population queries.
        parents=[None] if parent_id==65535 else list(self.selected[parent_id] if parent_id in self.selected else self.instances(parent_id))
        created=[]
        for parent in parents:
            x,y,layer,direction=self.position(data,parent)
            entity=self.factory(oid,x,y)
            entity.layer=layer
            entity.z_order=max((e.z_order for e in self.entities if e.alive and e.layer==layer),default=-1)+1
            if direction is not None:entity.direction=direction
            self.entities.append(entity);created.append(entity)
        self.selected[oid]=created

    def targets(self,oid):
        if oid in self.selected:return [e for e in self.selected[oid] if e.alive]
        return self.instances(oid)

    def condition_targets(self,oid):
        if not getattr(self,'deferred_condition_reads',False):return self.targets(oid)
        population=self.selected[oid] if oid in self.selected else self.entities
        return [e for e in population if (e.definition==oid if not oid&0x8000 else oid&0x7fff in e.qualifiers)
                and(e.alive or e.destroyed_at_ms==self.time_ms)]

    def instances(self,oid):
        """Full live population, independent of event-local selection."""
        if oid&0x8000:
            qualifier=oid&0x7fff
            return [e for e in self.entities if e.alive and qualifier in e.qualifiers]
        return [e for e in self.entities if e.alive and e.definition==oid]

    def collection_condition(self,ins):
        """Collection predicates must still work when there are zero instances."""
        oid=ins['objectId'];code=ins['code'];p=ins['parameters']
        if code==-32:
            return compare(len(self.instances(oid)),self.parameter(ins,0),p[0]['data']['Comparison'])
        if code==-30:
            zone=p[0]['data']
            count=sum(zone['X1']<=e.x<zone['X2'] and zone['Y1']<=e.y<zone['Y2'] for e in self.targets(oid))
            return compare(count,self.parameter(ins,1),p[1]['data']['Comparison'])
        if code==-34:
            if ins.get('otherFlags',0)&1:raise UnsupportedRule('negated random selection')
            candidates=self.targets(oid)
            self.selected[oid]=[self.rng.choice(candidates)] if candidates else []
            return bool(candidates)
        raise UnsupportedRule('unknown collection predicate')

    def entity(self,oid,current=None):
        if current and (current.definition==oid or oid&0x8000 and (oid&0x7fff) in current.qualifiers):return current
        selected=self.condition_targets(oid)if oid in self.selected else self.targets(oid)
        if not selected:raise UnsupportedRule(f'expression has no selected object {oid}')
        return selected[0]

    def expression(self,data,current=None):
        if 'Value' in data:return data['Value']
        tokens=data.get('Expressions')
        if tokens is None:raise UnsupportedRule('unsupported parameter value')
        position=0
        precedence={2:1,4:1,6:2,8:2}
        operations={2:operator.add,4:operator.sub,6:operator.mul,8:operator.truediv}
        def atom():
            nonlocal position
            if position>=len(tokens):raise UnsupportedRule('incomplete expression')
            t=tokens[position];position+=1;kind,code=t['ObjectType'],t['Num']
            if kind==-1 and code in (0,3):return t['Expression']['Value']
            if kind==-1 and code==24:return self.globals[int(t['Expression']['Value'])]
            if kind==33 and code==80:return self.save_store.get(self.inis.get(t['ObjectInfo'],IniCursor()))
            if kind==-1 and code in (-1,1):
                v=parse(0)
                if position>=len(tokens) or (tokens[position]['ObjectType'],tokens[position]['Num'])!=(-1,-2):raise UnsupportedRule('unbalanced expression')
                position+=1
                if code==1:
                    if int(v)<=0:raise UnsupportedRule('invalid random range')
                    return self.rng.randrange(int(v))
                return v
            if kind in (2,3,7):
                # Opt-in Anaconda empty-coordinate semantics. Generic and old
                # native projection oracles remain strict for missing objects.
                if code in(1,9,11)and getattr(self,'empty_coordinates_zero',False):
                    try:e=self.entity(t['ObjectInfo'],current)
                    except UnsupportedRule:return 0
                else:e=self.entity(t['ObjectInfo'],current)
                if code==1:return e.y
                if code==11:return e.x
                if code==9:
                    if self.collision is None:raise UnsupportedRule('sprite bounds service not attached')
                    return self.collision.shape(e).y
                if code==16:return e.values[t['Expression']['Value']]
                if kind==7 and code==80:return e.counter
            raise UnsupportedRule(f'expression {kind}:{code}')
        def parse(minimum):
            nonlocal position
            lhs=atom()
            while position<len(tokens):
                t=tokens[position];kind,code=t['ObjectType'],t['Num']
                if kind!=0 or code not in precedence or precedence[code]<minimum:break
                position+=1;rhs=parse(precedence[code]+1)
                if code==8 and rhs==0:raise UnsupportedRule('division by zero')
                lhs=operations[code](lhs,rhs)
            return lhs
        value=parse(0)
        if position!=len(tokens):raise UnsupportedRule('unsupported expression tail')
        return value

    def parameter(self,ins,n,current=None):return self.expression(ins['parameters'][n]['data'],current)

    def supported(self,ins,condition=False):
        t,c=ins['type'],ins['code']
        if condition:
            return (t,c) in self.CONDITIONS or t==2 and c in self.OBJECT_CONDITIONS or t==7 and c in (-81,-16,-17,-22)
        return (t,c) in self.ACTIONS or t in (2,3,7) and c in self.OBJECT_ACTIONS or t==7 and c in (80,81,82) or t==3 and c==84

    def condition(self,ins,current,event_id):
        t,c=ins['type'],ins['code'];p=ins['parameters']
        if not self.supported(ins,True):raise UnsupportedRule(f'condition {t}:{c}')
        if t==-2:
            handle=p[0]['data']['Handle']
            return not (self.audio.sample_playing(handle,self.time_ms) if c==-1 else self.audio.music_playing(handle,self.time_ms))
        if (t,c)==(-1,-1):return True
        if (t,c)==(-3,-1):return self.time_ms==0
        if (t,c)==(-1,-6):return event_id not in self.once
        if (t,c)==(-1,-7):return True # evaluated as an edge after all filters
        if (t,c)==(-6,-1):return int(self.parameter(ins,0)) in self.pressed
        if (t,c)==(-6,-2):return int(self.parameter(ins,0)) in self.keys
        if (t,c)==(-1,-8):return compare(self.globals[int(self.parameter(ins,0))],self.parameter(ins,1),p[1]['data']['Comparison'])
        if t==32:
            player=int(self.parameter(ins,0));value=int(self.parameter(ins,1))
            if player!=1 or not self.joystick.attached:return False
            if c==-85:return value in self.joystick.pressed
            if c==-87:return value in self.joystick.released
            if c==-98:return value==self.joystick.direction
        if (t,c) in ((-4,-1),(-4,-2)):
            limit=p[0]['data']['Timer'];return self.time_ms>=limit if c==-1 else self.time_ms<=limit
        if (t,c)==(-4,-3):return self.time_ms>=p[0]['data']['Timer']
        if (t,c)==(-4,-4):
            delay=p[0]['data']['Delay']
            return self.time_ms-self.every.get(event_id,0)>=delay
        if current is None:raise UnsupportedRule('missing object context')
        if c==-22:
            if self.collision is None:raise UnsupportedRule('bounds service not attached')
            return near_border(self.collision.bounds(current),window_bounds(self),self.parameter(ins,0,current))
        # Anaconda generates a path_finished handler, not a continuously true
        # level predicate. Pulse lasts one provisional event/update pass.
        if c==-21:return current.movement_type==5 and current.path_finished_pulse
        if c in (-4,-14,-23,-13):
            if self.collision is None:raise UnsupportedRule('collision service not attached')
            if c in (-23,-13):return self.collision.overlaps_background(current)
            other=p[0]['data']['ObjectInfo']
            return any(self.collision.overlaps(current,e) for e in self.targets(other) if e is not current)
        if c==-27:return compare(current.values[int(self.parameter(ins,0,current))],self.parameter(ins,1,current),p[1]['data']['Comparison'])
        if c in (-16,-17,-15,-1,-81):
            actual={-16:current.y,-17:current.x,-15:current.speed,-1:current.frame,-81:current.counter}[c]
            return compare(actual,self.parameter(ins,0,current),p[0]['data']['Comparison'])
        if c==-2:return current.finished and current.animation==self.parameter(ins,0,current)
        if c==-3:return current.animation==self.parameter(ins,0,current)
        if c==-8:
            value=int(self.parameter(ins,0,current))
            return current.direction==value if p[0]['code']==22 else bool(value & (1<<current.direction))
        raise UnsupportedRule(f'condition {t}:{c}')

    def action(self,ins,current=None):
        t,c=ins['type'],ins['code'];p=ins['parameters']
        if (t,c) in ((-1,0),(-6,0)):return
        if t==-2:
            try:
                if c==1:self.audio.samples=[None]*32
                elif c==3:self.audio.music=None
                elif c==0:self.audio.play_sample(p[0]['data']['Handle'],self.time_ms,p[0]['data'].get('SampleFlags',{}).get('Value',0))
                elif c in (2,5):self.audio.play_music(p[0]['data']['Handle'],self.time_ms,1 if c==2 else int(self.parameter(ins,1)))
                else:raise ValueError('unsupported audio action')
            except ValueError as error:raise UnsupportedRule('audio: '+str(error)) from error
            return
        if t==33 and c in (80,81,86,87):
            cursor=self.inis.setdefault(ins['objectId'],IniCursor())
            try:
                if c==80:cursor.group=str(self.parameter(ins,0))
                elif c==81:cursor.item=str(self.parameter(ins,0))
                elif c==86:
                    filename=str(self.parameter(ins,0));self.save_store.load(filename);cursor.filename=filename
                else:self.save_store.put(cursor,str(self.parameter(ins,0)),self.parameter(ins,1))
            except (ValueError,OSError) as error:raise UnsupportedRule('INI: '+str(error)) from error
            return
        if (t,c)==(-5,0):self.create(p[0]['data']);return
        if t==-1 and c in (6,7):self.groups[p[0]['data']['ID']]=c==6;return
        if (t,c)==(-1,3):self.globals[int(self.parameter(ins,0))]=self.parameter(ins,1);return
        if (t,c)==(-3,2):
            from frame_handles import resolve
            value=self.parameter(ins,0)
            if not isinstance(value,(int,float)) or not math.isfinite(value) or int(value)!=value:raise UnsupportedRule('non-integer scene destination')
            try:
                # ParameterFrame constants are handles, not runtime indexes.
                # Expression destinations use 1-based frame numbers instead.
                destination=resolve(int(value)) if p[0]['code']==26 and 'Value' in p[0]['data'] else int(value)-1
                if not 0<=destination<36:raise ValueError('invalid expression scene')
            except ValueError as error:raise UnsupportedRule(str(error)) from error
            self.pending_frame=destination;return
        if (t,c)==(-3,6):self.pending_frame=self.frame_index;return
        if (t,c)==(-3,4):self.ended=True;return
        if (t,c)==(-3,7):self.camera[:]=self.target_position(p[0]['data'],current);return
        if t==-3 and c in (8,9):self.camera[c-8]=self.parameter(ins,0);return
        if current is None:raise UnsupportedRule('missing action object')
        if c in (29,30):return self.shoot(ins,current)
        if c==14:
            parent=p[0]['data']['ObjectInfoParent']
            if getattr(self,'empty_position_noop',False)and parent!=65535 and not self.targets(parent):return
            x,y=self.target_position(p[0]['data'],current)
            current.direction=aim_direction(current.x,current.y,x,y)
        elif c==1:
            data=p[0]['data'];parent_id=data['ObjectInfoParent']
            if getattr(self,'empty_position_noop',False)and parent_id!=65535 and not(current.definition==parent_id or parent_id&0x8000 and(parent_id&0x7fff)in current.qualifiers)and not self.targets(parent_id):return
            parent=None if parent_id==65535 else self.entity(parent_id,current)
            x,y,layer,direction=self.position(data,parent)
            current.x=x;current.y=y;current.layer=layer
            if direction is not None:current.direction=direction
        elif c in (31,32,33):
            index=int(self.parameter(ins,0,current));value=self.parameter(ins,1,current)
            if c==31:current.values[index]=value
            elif c==32:current.values[index]+=value
            else:current.values[index]-=value
        elif c==2:current.x=self.parameter(ins,0,current)
        elif c==3:current.y=self.parameter(ins,0,current)
        elif c in (4,5):
            current.moving=c==5
            ball=current.movement_type==4 and not current.projectile
            if c==4:
                if ball and current.stopped_speed==0:current.stopped_speed=current.speed
                current.speed=0
            elif ball:
                if current.stopped_speed:
                    current.speed=current.stopped_speed;current.stopped_speed=0
            elif current.speed==0:current.speed=current.max_speed
        elif c==6:
            current.speed=self.parameter(ins,0,current)
            current.max_speed=max(current.max_speed,current.speed)
        elif c in (15,16):current.animating=c==16
        elif c==17:
            anim=int(self.parameter(ins,0,current))
            if self.animation_resolver is not None:anim=self.animation_resolver(current.definition,anim)
            if current.animation!=anim:
                current.animation=anim;current.frame=0;current.finished=False;current.animation_key=None
        elif c==23:
            value=int(self.parameter(ins,0,current))
            if p[0]['code']!=22:
                choices=[i for i in range(32) if value & (1<<i)]
                if not choices:raise UnsupportedRule('empty direction mask')
                value=self.rng.choice(choices)
            if value<0 or value>=32:raise UnsupportedRule('direction requires expression conversion')
            current.direction=value
        elif c==24:current.alive=False;current.destroyed_at_ms=self.time_ms
        elif c in (26,27):current.visible=c==27
        elif c==28:
            interval=p[0]['data']['Timer']
            if interval<0:raise UnsupportedRule('negative flash interval')
            current.flash_interval=interval;current.flash_clock=0
        elif c==38:
            data=p[0]['data']
            try:current.opacity=ink_alpha(data['Value1'],data['Value2'])
            except ValueError as error:raise UnsupportedRule(str(error)) from error
            current.ink_override=True
        elif t==2 and c in (81,82):
            orders=[e.z_order for e in self.entities if e.alive and e.layer==current.layer]
            current.z_order=max(orders,default=0)+1 if c==81 else min(orders,default=0)-1
        elif t==7 and c in (80,81,82):
            v=self.parameter(ins,0,current)
            if c==80:current.counter=v
            elif c==81:current.counter+=v
            else:current.counter-=v
            current.counter=max(current.counter_min,min(current.counter_max,current.counter))
        elif t==3 and c==84:current.paragraph=int(self.parameter(ins,0,current))
        else:raise UnsupportedRule(f'action {t}:{c}')

    def execute(self,event):
        """Filter instances before actions. Reject unsupported rules before any mutation."""
        self.selected={};eid=event['index']
        for ins in event['conditions']+event['actions']:
            if not self.supported(ins,ins in event['conditions']):
                self.unsupported[(ins['type'],ins['code'])]+=1
                raise UnsupportedRule(f'event {eid} needs {ins["type"]}:{ins["code"]}')
        # A rollback also prevents a late unsupported expression from partly executing a rule.
        import copy
        rng_before=self.rng.getstate()
        timer_edges_before=self.timer_edges.copy()
        snapshot=None
        try:
            for c in event['conditions']:
                if (c['type'],c['code'])==(-4,-3):
                    result=self.condition(c,None,eid)
                    if result:
                        first=eid not in self.timer_edges;self.timer_edges.add(eid);result=first
                    if c['otherFlags']&1:result=not result
                    if not result:self.previous[eid]=False;return False
                elif c['type']==2 and c['code'] in (-32,-30,-34):
                    result=self.collection_condition(c)
                    if c['otherFlags']&1:result=not result
                    if not result:self.previous[eid]=False;return False
                elif c['type'] in (2,3,7):
                    oid=c['objectId'];kept=[]
                    if self.contact_dispatch is not None and c['type']==2 and c['code']in(-14,-13):
                        kept,partners=self.contact_dispatch(c,eid)
                        self.selected[oid]=kept
                        if c['code']==-14:self.selected[c['parameters'][0]['data']['ObjectInfo']]=partners
                        if not kept:self.previous[eid]=False;return False
                        continue
                    matched_other=[]
                    population=self.condition_targets(oid)if c['code']in(-27,-16,-17,-15,-1,-2,-3,-8,-21,-22,-81)else self.targets(oid)
                    for e in population:
                        result=self.condition(c,e,eid)
                        if c['otherFlags']&1:result=not result
                        if result:
                            kept.append(e)
                            if c['code'] in (-4,-14) and not c['otherFlags']&1:
                                other=c['parameters'][0]['data']['ObjectInfo']
                                matched_other.extend(o for o in self.targets(other) if o is not e and self.collision.overlaps(e,o))
                    self.selected[oid]=kept
                    if not kept:self.previous[eid]=False;return False
                    if matched_other:
                        other=c['parameters'][0]['data']['ObjectInfo']
                        self.selected[other]=list(dict.fromkeys(matched_other))
                else:
                    result=self.condition(c,None,eid)
                    if c['otherFlags']&1:result=not result
                    if not result:self.previous[eid]=False;return False
            edge=any((c['type'],c['code'])==(-1,-7) for c in event['conditions'])
            if edge and self.previous.get(eid,False):return False
            # Conditions do not mutate entities. Snapshot only objects actions can
            # touch, after filtering; inactive events no longer copy the scene.
            touched=set()
            for a in event['actions']:
                if a['type'] in (2,3,7) or (a['type'],a['code'])==(32,24):touched.update(self.targets(a['objectId']))
            snapshot=([(e,copy.deepcopy(e.__dict__)) for e in touched],
                      self.globals[:],self.groups.copy(),self.camera[:],self.pending_frame,self.ended,len(self.entities),
                      (copy.deepcopy(self.inis),self.save_store.snapshot()) if any(a['type']==33 for a in event['actions']) else None,
                      self.audio.snapshot() if any(a['type']==-2 for a in event['actions']) else None)
            for a in event['actions']:
                if a['type'] in (2,3,7) or (a['type'],a['code'])==(32,24):
                    targets=list(self.targets(a['objectId']));launched=[]
                    # A shot later in the same event still has selected parents
                    # after deferred destruction (original reward rule 1097).
                    if a['type']==2 and a['code'] in (29,30) and a['objectId'] in self.selected:
                        targets=list(self.selected[a['objectId']])
                    for e in targets:
                        result=self.action(a,e)
                        if a['code'] in (29,30):launched.append(result)
                    if launched:self.selected[a['parameters'][0]['data']['ObjectInfo']]=launched
                else:self.action(a)
            self.previous[eid]=True
            if any((c['type'],c['code'])==(-1,-6) for c in event['conditions']):self.once.add(eid)
            if any((c['type'],c['code'])==(-4,-4) for c in event['conditions']):self.every[eid]=self.time_ms
            return True
        except UnsupportedRule:
            if snapshot is not None:
                entities,globals_,groups,camera,pending,ended,population,save_state,audio_state=snapshot
                # Preserve references held by callers for existing entities.
                for old,saved in entities:old.__dict__.update(saved)
                self.globals=globals_;self.groups=groups;self.camera=camera;self.pending_frame=pending;self.ended=ended
                del self.entities[population:]
                self.selected={}
                if save_state is not None:self.inis,storage=save_state;self.save_store.restore(storage)
                if audio_state is not None:self.audio.restore(audio_state)
            self.rng.setstate(rng_before)
            self.timer_edges=timer_edges_before
            raise
