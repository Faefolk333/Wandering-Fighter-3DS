"""Multi-tick diagnostic, not a playable emulator: omissions are reported."""
import json
from stage_runner import ROOT
from game_session import GameSession

def audit_timeline(stage_index,ticks=100,input_trace=None,previous=None):
    if ticks<1:raise ValueError('timeline needs positive tick count')
    session=GameSession(stage_index,previous);core=session.core;snapshots=[]
    for tick in range(ticks):
        session.step((input_trace or {}).get(tick,{}),follow_transitions=False)
        if tick in (0,ticks-1) or core.pending_frame is not None or core.ended:
            snapshots.append({'tick':tick,'hero':[{'x':e.x,'y':e.y,'values':e.values[:8]} for e in core.instances(80)],
                              'live_objects':sum(e.alive for e in core.entities)})
        if core.pending_frame is not None or core.ended:break
    return {'stage':stage_index,'ticks':tick+1,'executed':{eid:count for (scene,eid),count in session.executed.items()},'unsupported':dict(session.failures),
            'snapshots':snapshots,'pending_frame':core.pending_frame,
            'note':'Partial reference timeline; movement/animation omissions and provisional ordering, not gameplay completion'}

if __name__=='__main__':
    report=audit_timeline(4)
    (ROOT/'analysis'/'timeline-audit.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
    print('ticks:',report['ticks'],'distinct unsupported reasons:',len(report['unsupported']))
    print('snapshots:',report['snapshots'])
