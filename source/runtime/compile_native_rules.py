"""Compile an explicit original-rule slice, not a silently truncated game."""
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
# Event 219 begins body-part positioning (not supported by this slice yet).
RULE_IDS=tuple(range(68,219))+(1218,1219,1225,1240,1241)

def postfix(data):
    if 'Value' in data:return [('WF_E_NUMBER',0,0,data['Value'])]
    tokens=data['Expressions'];position=0
    precedence={2:1,4:1,6:2,8:2};names={2:'WF_E_ADD',4:'WF_E_SUB',6:'WF_E_MUL',8:'WF_E_DIV'}
    def atom():
        nonlocal position
        t=tokens[position];position+=1;kind,code=t['ObjectType'],t['Num']
        if (kind,code)==(-1,0):return [('WF_E_NUMBER',0,0,t['Expression']['Value'])]
        if (kind,code)==(-1,-1):
            result=parse(0)
            if (tokens[position]['ObjectType'],tokens[position]['Num'])!=(-1,-2):raise ValueError('unbalanced expression')
            position+=1;return result
        if kind==2 and code in (1,11,16):
            return [({1:'WF_E_Y',11:'WF_E_X',16:'WF_E_ALT'}[code],t['ObjectInfo'],t['Expression']['Value'] if code==16 else 0,0)]
        if (kind,code)==(7,80):return [('WF_E_COUNTER',t['ObjectInfo'],0,0)]
        raise ValueError(f'unsupported native expression {kind}:{code}')
    def parse(minimum):
        nonlocal position
        result=atom()
        while position<len(tokens):
            t=tokens[position];code=t['Num']
            if t['ObjectType']!=0 or code not in precedence or precedence[code]<minimum:break
            position+=1;result+=parse(precedence[code]+1);result.append((names[code],0,0,0))
        return result
    result=parse(0)
    if position!=len(tokens):raise ValueError('unsupported expression tail')
    return result

def compile_rules(path=None,rule_ids=RULE_IDS,scene_index=4,*,emit=True,stage=None):
    stage=stage if stage is not None else json.loads((ROOT/'extracted'/f'ir-{scene_index:02}.json').read_text())
    lines=['/* Generated from original AREA 1 rules. Explicit partial slice. */' if scene_index==4 else f'/* Generated from original scene{scene_index}. Explicit partial slice. */','#include "../source/wf_events.h"']
    names=[]
    def expr(data,name):
        values=postfix(data)
        lines.append(f'static const WfExprToken {name}[]={{'+','.join('{%s,%d,%d,%.17g}'%v for v in values)+'};')
        return '{'+name+',sizeof('+name+')/sizeof('+name+'[0])}'
    for eid in rule_ids:
        event=stage['events'][eid];conditions=[];actions=[]
        if event['flags']&(1<<14):raise ValueError(f'inactive original rule {eid} requires scheduling support')
        for i,c in enumerate(event['conditions']):
            t,n=c['type'],c['code'];p=c['parameters'];index=0;comparison=0
            if (t,n)==(-3,-1):op='WF_C_START';data={'Value':0}
            elif (t,n)==(-1,-1):op='WF_C_ALWAYS';data={'Value':0}
            elif (t,n)==(-1,-7):op='WF_C_EDGE';data={'Value':0}
            elif (t,n)==(2,-2):op='WF_C_ANIMATION_FINISHED';data=p[0]['data']
            elif (t,n)==(2,-27):
                op='WF_C_ALT';index=p[0]['data']['Value'];comparison=p[1]['data']['Comparison'];data=p[1]['data']
            elif (t,n)==(7,-81):op='WF_C_COUNTER';comparison=p[0]['data']['Comparison'];data=p[0]['data']
            elif t==2 and n in (-4,-14,-23,-13):
                op={-4:'WF_C_OVERLAP',-14:'WF_C_CONTACT',-23:'WF_C_BACKDROP',-13:'WF_C_BACKDROP'}[n]
                index=p[0]['data']['ObjectInfo'] if p else 0;data={'Value':0}
            elif t==-6 and n in (-1,-2):op='WF_C_KEY_PRESSED' if n==-1 else 'WF_C_KEY_HELD';data=p[0]['data']
            elif t==32 and n in (-85,-87,-98):
                op={-85:'WF_C_JOY_PRESSED',-87:'WF_C_JOY_RELEASED',-98:'WF_C_JOY_DIRECTION'}[n]
                player=postfix(p[0]['data'])
                if player!=[('WF_E_NUMBER',0,0,1)]:raise ValueError('only player 1 supported')
                index=1;data=p[1]['data']
            else:raise ValueError(f'unsupported native condition {t}:{n}')
            ex=expr(data,f'e{eid}_c{i}')
            conditions.append('{%s,%d,%d,%d,%s,%s}'%(op,c['objectId'],index,comparison,'true' if c['otherFlags']&1 else 'false',ex))
        for i,a in enumerate(event['actions']):
            if (a['type'],a['code']) in ((7,80),(7,81),(7,82),(3,84)):
                ex=expr(a['parameters'][0]['data'],f'e{eid}_a{i}')
                op={80:'WF_A_COUNTER',81:'WF_A_ADD_COUNTER',82:'WF_A_SUB_COUNTER'}[a['code']] if a['type']==7 else 'WF_A_PARAGRAPH'
                actions.append('{%s,%d,0,%s}'%(op,a['objectId'],ex));continue
            if (a['type'],a['code'])==(-2,0):
                sample=a['parameters'][0]['data'];flags=sample['SampleFlags']['Value']
                if flags not in (0,1):raise ValueError('unsupported sample flags')
                ex=expr({'Value':sample['Handle']},f'e{eid}_a{i}')
                actions.append('{WF_A_SAMPLE,0,%d,%s}'%(flags,ex));continue
            if a['type']!=2 or a['code'] not in (2,3,31,32,33):raise ValueError('unsupported native action')
            n=a['code'];index=a['parameters'][0]['data']['Value'] if n>=31 else 0
            ex=expr(a['parameters'][1 if n>=31 else 0]['data'],f'e{eid}_a{i}')
            actions.append('{%s,%d,%d,%s}'%({2:'WF_A_SET_X',3:'WF_A_SET_Y',31:'WF_A_SET_ALT',32:'WF_A_ADD_ALT',33:'WF_A_SUB_ALT'}[n],a['objectId'],index,ex))
        lines.append(f'static const WfCondition c{eid}[]={{'+','.join(conditions)+'};')
        lines.append(f'static const WfAction a{eid}[]={{'+','.join(actions)+'};')
        names.append('{%d,c%d,sizeof(c%d)/sizeof(c%d[0]),a%d,sizeof(a%d)/sizeof(a%d[0])}'%(eid,eid,eid,eid,eid,eid,eid))
    lines.append('static const WfRule original_rules[]={'+','.join(names)+'};')
    destination=path or ROOT/'native'/'tests'/'original_rules.h'
    if emit:destination.write_text('\n'.join(lines)+'\n',encoding='utf-8')
    return [stage['events'][i] for i in rule_ids]

if __name__=='__main__':print('Compiled original rule slice:',len(compile_rules()),'rules; not a full-game export')
