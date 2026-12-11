"""Integrated reference loop; scheduler parity and native execution are pending.

Owns scene changes, original rules, input, collisions, motion, animations,
effects, memory saves and silent audio state. No hardware playback/rendering.
"""
import copy
from collections import Counter
from stage_runner import load_stage,compile_groups,objects,scenes
from event_core import UnsupportedRule
from motion import advance_motion
from animation import advance_animation
from event_flags import event_inactive
from presentation import advance_effects

class GameSession:
    def __init__(self,index=0,previous=None,strict=False,preserve_audio=True):
        self.strict=strict;self.preserve_audio=preserve_audio
        self.failures=Counter();self.executed=Counter();self.transitions=[];self.ticks=0
        self.stage,self.core=load_stage(index,previous)
        self.paths=compile_groups(self.stage['events'],self.core)

    def record_error(self,phase,error):
        self.failures[phase+': '+str(error)]+=1
        if self.strict:raise error

    def transition(self,index):
        if not isinstance(index,int) or not 0<=index<len(scenes):
            raise UnsupportedRule('invalid destination scene')
        old=self.core
        stage,new=load_stage(index,old)
        paths=compile_groups(stage['events'],new)
        new.keys=old.keys.copy();new.joystick=copy.deepcopy(old.joystick)
        new.pressed.clear();new.joystick.clear_edges()
        if self.preserve_audio:
            # Audio deadlines use scene-local milliseconds. Retiming preserves
            # remaining duration when the next scene's clock starts at zero.
            def retime(v):
                if not old.audio.active(v,old.time_ms):return None
                return (v[0],None if v[1] is None else v[1]-old.time_ms)
            new.audio.samples=[retime(v) for v in old.audio.samples]
            new.audio.music=retime(old.audio.music)
        self.transitions.append({'tick':self.ticks,'from':old.frame_index,'to':index})
        self.stage,self.core,self.paths=stage,new,paths

    def step(self,sample=None,follow_transitions=True):
        core=self.core
        if core.ended:return False
        sample=sample or {};core.audio.advance(core.time_ms)
        core.joystick.update(sample.get('buttons',core.joystick.buttons),
                             sample.get('direction',core.joystick.direction),sample.get('attached',True))
        old_keys=core.keys;core.keys=set(sample.get('keys',core.keys));core.pressed=core.keys-old_keys
        for event in self.stage['events']:
            eid=event['index']
            if eid not in self.paths or event_inactive(event):continue
            if any(not core.groups[g] for g in self.paths[eid]):continue
            try:
                if core.execute(event):self.executed[(core.frame_index,eid)]+=1
            except UnsupportedRule as error:self.record_error('event',error)
        # Provisional order retained from the reference timeline; needs an
        # original-game trace before claiming scheduler/gameplay parity.
        for entity in list(core.entities):
            if not entity.alive:continue
            advance_effects(entity)
            for phase,update in (('motion',lambda:advance_motion(entity)),
                                 ('animation',lambda:advance_animation(objects[str(entity.definition)],entity))):
                try:update()
                except UnsupportedRule as error:self.record_error(phase,error)
        core.time_ms+=20;core.pressed.clear();core.joystick.clear_edges();self.ticks+=1
        if not core.ended and core.pending_frame is not None and follow_transitions:
            try:self.transition(core.pending_frame)
            except UnsupportedRule as error:
                self.record_error('transition',error)
                return False
        return not core.ended
