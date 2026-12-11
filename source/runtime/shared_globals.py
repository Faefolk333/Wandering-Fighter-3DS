"""Opt-in Chowdren default shared-alterables policy; not Windows EXE proof.

Names/types come directly from original metadata. Counters are NOT aliased.
Default stage_runner/EventCore behavior remains unchanged.
"""
from event_core import UnsupportedRule

def install(core,objects):
    if getattr(core,'shared_alterables_installed',False):raise ValueError('shared globals already installed')
    def key(e):
        d=objects[str(e.definition)]
        return (d['Name'],d['Header']['Type'])if d['Header']['ObjectFlags']['Value']&4 else None
    shared={k:v[:]for k,v in core.global_object_values.items()}
    present={}
    for e in core.entities:
        k=key(e)
        if k is None or not e.alive:continue
        if k in present and present[k]!=e.values:raise UnsupportedRule('incoherent initial shared globals')
        present[k]=e.values[:]
    shared.update(present)
    def bind():
        for e in core.entities:
            k=key(e)
            if k is not None and k in shared:e.values=shared[k]
    bind();core.global_object_values=shared
    factory=core.factory;execute=core.execute
    def create(oid,x=0,y=0):
        e=factory(oid,x,y);k=key(e)
        if k is not None:
            if k not in shared:shared[k]=e.values
            e.values=shared[k]
        return e
    def event(data):
        # Generic per-event rollback copies target dictionaries, severing list
        # aliases. Restore the pool and rebind all aliases on a failed event.
        saved={k:v[:]for k,v in shared.items()}
        try:return execute(data)
        except UnsupportedRule:
            shared.clear();shared.update(saved);bind();raise
    core.factory=create;core.execute=event;core.shared_alterables_installed=True
