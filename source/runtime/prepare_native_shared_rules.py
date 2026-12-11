"""Share immutable source descriptors; keep every mutable rule state per VM.

Expression and descriptor plans are validated together before writing. Local
names and full source declarations can be reconstructed exactly for proofs.
"""
import argparse,hashlib,json,re
from pathlib import Path
from functools import lru_cache

ROOT=Path(__file__).resolve().parents[1]
SOURCE=ROOT/'native/source'
RULE_INCLUDE='#include "wf_shared_rules.h"'
LOCAL=r't_(?:conditions|actions)\d+'
SHARED=r'wf_(?:conditions|actions)_[0-9a-f]{64}'
EXPR=r'wf_expr_[0-9a-f]{64}'
ARRAY=re.compile(r'static const (ScriptCondition|ScriptAction) ('+LOCAL+r')\[\]=\{([^\n]*)\};\n')
ALIAS=re.compile(r'^#define ('+LOCAL+r') ('+SHARED+r')\n',re.M)
DEFINITION=re.compile(r'const (ScriptCondition|ScriptAction) ('+SHARED+r')\[(\d+)\]=\{([^\n]*)\};\n')
EXPR_ALIASES=re.compile(r'^#define (t[ca]\d+_\d+) ('+EXPR+r')\n',re.M)
INT=r'-?\d+'
CONDITION=re.compile(r'\{('+','.join([f'({INT})']*5)+r'),(true|false),\{('+EXPR+r'),(\d+)\},\{('+','.join([f'({INT})']*4)+r')\}\}')
ACTION=re.compile(r'\{('+','.join([f'({INT})']*4)+r'),\{('+EXPR+r'),(\d+)\},\{('+','.join([f'({INT})']*4)+r')\}\}')
KINDS={'ScriptCondition':('conditions','c',48),'ScriptAction':('actions','a',40)}

@lru_cache(maxsize=16384)
def rows(kind,body):
    if kind not in KINDS:raise ValueError('unknown descriptor kind')
    pattern=CONDITION if kind=='ScriptCondition'else ACTION
    matches=list(pattern.finditer(body))
    if ','.join(m[0]for m in matches)!=body:raise ValueError('noncanonical descriptor initializer')
    result=[]
    for m in matches:
        # Explicit groups are recovered from canonical row text without a C
        # parser: all integer fields plus one expression and optional bool.
        raw=m[0];prefix=raw[1:raw.index(',{')].split(',')
        if kind=='ScriptCondition':negated=prefix.pop();ints=prefix
        else:negated='false';ints=prefix
        shared,length=re.search(r'\{('+EXPR+r'),(\d+)\}',raw).groups()
        extra=raw[raw.rindex('{')+1:-2].split(',')
        if any(not -(1<<31)<=int(v)<(1<<31)for v in ints+extra)or not 1<=int(length)<=32:
            raise ValueError('invalid descriptor field or expression length')
        result.append((raw,tuple(map(int,ints)),negated=='true',shared,int(length),tuple(map(int,extra))))
    return tuple(result)

def symbol(kind,body):
    rows(kind,body)
    return 'wf_'+KINDS[kind][0]+'_'+hashlib.sha256(body.encode('ascii')).hexdigest()

def insert(bank,name,kind,body):
    if name!=symbol(kind,body):raise ValueError('descriptor content address mismatch')
    value=(kind,body)
    if name in bank and bank[name]!=value:raise ValueError('descriptor digest collision')
    bank[name]=value

def load_bank():
    path=SOURCE/'wf_shared_rules.c';bank={}
    if path.exists():
        for kind,name,size,body in DEFINITION.findall(path.read_text()):
            if len(rows(kind,body))!=int(size):raise ValueError('descriptor declaration size mismatch')
            insert(bank,name,kind,body)
    return bank

def transform(text):
    aliases=dict(EXPR_ALIASES.findall(text));bank={};seen=set()
    def replace(match):
        kind,local,body=match.groups();family,prefix,_=KINDS[kind]
        if not local.startswith('t_'+family)or local in seen:raise ValueError('duplicate/mismatched descriptor name')
        seen.add(local)
        def expression(m):
            if m[0]not in aliases:raise ValueError('missing local expression alias')
            return aliases[m[0]]
        canonical=re.sub(r'\bt[ca]\d+_\d+\b',expression,body)
        # Prove that the descriptor's expression belongs to that exact local
        # event/entry, not an accidental same-value alias from another event.
        rid=local.removeprefix('t_'+family)
        for index,row in enumerate(rows(kind,canonical)):
            expected=f't{prefix}{rid}_{index}'
            if expected not in aliases or aliases[expected]!=row[3]or '{'+expected+',' not in body:
                raise ValueError('descriptor local expression binding mismatch')
        shared=symbol(kind,canonical);insert(bank,shared,kind,canonical)
        return f'#define {local} {shared}\n'
    result=ARRAY.sub(replace,text)
    if re.search(r'static const (?:ScriptCondition|ScriptAction) '+LOCAL,result):raise ValueError('unparsed descriptor declaration')
    if RULE_INCLUDE not in result:result=RULE_INCLUDE+'\n'+result
    return result,bank

def expand(text,bank):
    aliases=dict(EXPR_ALIASES.findall(text))
    def replace(match):
        local,shared=match.groups()
        if shared not in bank:raise ValueError('missing descriptor content')
        kind,body=bank[shared];family,prefix,_=KINDS[kind]
        if not local.startswith('t_'+family):raise ValueError('descriptor alias kind mismatch')
        rid=local.removeprefix('t_'+family);expanded=[]
        for index,row in enumerate(rows(kind,body)):
            name=f't{prefix}{rid}_{index}'
            if aliases.get(name)!=row[3]:raise ValueError('descriptor expression alias mismatch')
            expanded.append(row[0].replace('{'+row[3]+',','{'+name+','))
        return f'static const {kind} {local}[]={{'+','.join(expanded)+'};\n'
    return ALIAS.sub(replace,text).replace(RULE_INCLUDE+'\n','')

def generate(migrate=False,*,overrides=None,expr_additions=None):
    from prepare_native_shared_expressions import generate as expressions,write_changed,tokens
    overrides=overrides or {};profiles=sorted(SOURCE.glob('*_script_data.h'))
    if not profiles:raise ValueError('no scene profiles')
    if set(overrides)-set(profiles):raise ValueError('unknown descriptor profile override')
    original={p:p.read_text()for p in profiles};texts={p:overrides.get(p,original[p])for p in profiles}
    bank=load_bank();prepared={};proofs=[];needed=set();totals={k:dict(arrays=0,entries=0)for k in KINDS}
    for path,text in texts.items():
        if ARRAY.search(text)and not migrate:raise ValueError('legacy descriptors require --migrate: '+path.name)
        converted,new=transform(text)
        for name,(kind,body)in new.items():insert(bank,name,kind,body)
        if expand(text,bank)!=expand(converted,bank):raise ValueError('descriptor source round-trip mismatch')
        aliases=ALIAS.findall(converted)
        if not aliases or len({n for n,_ in aliases})!=len(aliases):raise ValueError('missing/duplicate descriptor aliases')
        # Each event is present in full_rules once; partial projections may
        # refer to it again, but must use identical counts and shared data.
        rule_line=re.search(r'static const ScriptRule full_rules\[\]=\{([^\n]*)\};',converted)
        if not rule_line:raise ValueError('missing full rule projection')
        references=re.findall(r'(t_(?:conditions|actions)\d+),(\d+)',rule_line[1])
        bindings=dict(aliases)
        if len(references)!=len(aliases)or {n for n,_ in references}!=set(bindings):raise ValueError('missing/duplicate descriptor full-rule reference')
        for name,count in re.findall(r'(t_(?:conditions|actions)\d+),(\d+)',converted):
            if name not in bindings or len(rows(*bank[bindings[name]]))!=int(count):raise ValueError('descriptor rule length mismatch')
        profile={k:dict(arrays=0,entries=0)for k in KINDS}
        for local,shared in aliases:
            kind,body=bank[shared];count=len(rows(kind,body));needed.add(shared)
            profile[kind]['arrays']+=1;profile[kind]['entries']+=count
            totals[kind]['arrays']+=1;totals[kind]['entries']+=count
        proofs.append(dict(name=path.stem.removesuffix('_script_data'),counts=profile,
                           expanded_sha256=hashlib.sha256(expand(converted,bank).encode()).hexdigest()))
        prepared[path]=converted
    bank={name:bank[name]for name in sorted(needed)}
    # Build, but do not write, the corresponding expression union. This also
    # validates each descriptor's expression lengths and full source proofs.
    expression_manifest,outputs=expressions(overrides=prepared,additions=expr_additions,rule_bodies=bank,plan_only=True)
    expr_bodies=expression_manifest['bodies']
    header=['/* Generated immutable source descriptors; borrowed, never free. */','#ifndef WF_SHARED_RULES_H',
            '#define WF_SHARED_RULES_H','#include "wf_script_types.h"']
    source=['/* Generated descriptors. Mutable rule state is not shared. */','#include "wf_shared_rules.h"','#include "wf_shared_expressions.h"']
    expected=['/* Generated exact descriptor fields/pointers, not game data. */','static const ExpectedDescriptor expected_descriptors[]={']
    cases=['static const DescriptorCase descriptor_cases[]={'];offset=0
    for shared,(kind,body)in bank.items():
        records=rows(kind,body);count=len(records)
        header.append(f'extern const {kind} {shared}[{count}];')
        source.append(f'const {kind} {shared}[{count}]={{'+body+'};')
        cases.append('{%d,%s,%d,%d},'%(kind=='ScriptCondition',shared,count,offset));offset+=count
        for raw,ints,negated,expr,length,extra in records:
            if expr not in expr_bodies or expr_bodies[expr]['tokens']!=length:raise ValueError('descriptor shared-expression length mismatch')
            numbers=ints if kind=='ScriptCondition'else ints+(0,)
            expected.append('{{%s},%s,%s,%d,{%s}},'%(','.join(map(str,numbers)),'true'if negated else'false',expr,length,','.join(map(str,extra))))
    header.append('#endif');expected.append('};');cases.append('};')
    for kind,stats in totals.items():
        distinct=[body for k,body in bank.values()if k==kind]
        stats.update(unique_arrays=len(distinct),unique_entries=sum(len(rows(kind,b))for b in distinct),arm_entry_bytes=KINDS[kind][2])
    before=sum(s['entries']*s['arm_entry_bytes']for s in totals.values());after=sum(s['unique_entries']*s['arm_entry_bytes']for s in totals.values())
    manifest=dict(profiles=proofs,kinds=totals,legacy_arm_bytes=before,shared_arm_bytes=after,
                  bodies={n:dict(kind=k,entries=len(rows(k,b)),initializer=b)for n,(k,b)in bank.items()})
    outputs.update({SOURCE/'wf_shared_rules.h':'\n'.join(header)+'\n',SOURCE/'wf_shared_rules.c':'\n'.join(source)+'\n',
                    ROOT/'native/tests/shared_rule_cases.h':'\n'.join(expected+cases)+'\n',
                    ROOT/'analysis/native-shared-rules-manifest.json':json.dumps(manifest,indent=2)+'\n'})
    for path,text in outputs.items():write_changed(path,text)
    print('SHARED_RULES',sum(s['arrays']for s in totals.values()),'->',len(bank),'arrays;',before,'->',after,'ARM bytes')
    return manifest

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--migrate',action='store_true');args=parser.parse_args();generate(args.migrate)
