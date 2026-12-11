"""Single manifest for the later full-source gameplay profiles.

This is a compile-time batch, not a runtime binary loader or a playthrough claim.
"""
from stage_runner import load_stage,compile_groups
from event_flags import event_inactive
from frame_handles import resolve,raw_handle
PROFILES=((11,'area5a',226,1679,23),(12,'area5b',278,1642,22),
          (13,'area6',252,1695,23),(14,'area7a',315,1664,23),
          (15,'area7b',241,1675,22),(16,'area8a',272,1699,24),
          (17,'area8b',232,1692,24),(18,'area9a',261,1679,23),
          (19,'area9b',255,1665,22),(20,'area9c',241,1638,22),
          (21,'area10a',258,1674,23),(22,'area10b',291,1634,21),
          (23,'area10c',248,1683,23),
          (24,'area11a',241,1629,21),(25,'area11b',221,1684,23),
          (26,'area11c',223,1647,21),(27,'area12',380,2118,37))
def describe(profile):
    index,name,initial,active,groups=profile
    stage,core=load_stage(index);paths=compile_groups(stage['events'],core)
    rules=tuple(e['index']for e in stage['events']if e['index']in paths and not event_inactive(e))
    if (len(core.entities),len(rules),max(core.groups)+1)!=(initial,active,groups):raise ValueError(name+' source shape changed')
    if max(rules)>=2304 or stage['height']<200 or stage['width']<320:raise ValueError(name+' source bounds')
    exits=[];restarts=[]
    for event in stage['events']:
        if event['index']not in rules:continue
        if any((a['type'],a['code'])==(-3,6)for a in event['actions']):restarts.append(event['index'])
        if 1 in paths[event['index']]:continue
        for action in event['actions']:
            if(action['type'],action['code'])!=(-3,2):continue
            raw=action['parameters'][0]['data']['Value'];destination=resolve(raw)
            door=next((c['parameters'][0]['data']['ObjectInfo']for c in event['conditions']if(c['type'],c['code'])in((2,-4),(2,-14))and c['objectId']==80),None)
            path=next((c['objectId']for c in event['conditions']if(c['type'],c['code'])==(2,-21)),None)
            exits.append(dict(event=event['index'],raw=raw,destination=destination,door=door,path=path))
    return dict(index=index,name=name,initial=initial,active=active,groups=groups,
                width=stage['width'],height=stage['height'],raw=raw_handle(index),
                progress=int(stage['name'].split()[1].split('-')[0]),exits=exits,restarts=restarts),rules
