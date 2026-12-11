"""Intern immutable expression arrays, never evaluation results or VM state.

The local tc/ta names remain per-profile aliases. Their source text expands
exactly to the previous declarations; content addresses only share identical
C initializers, including the spelling/sign of every floating-point constant.
"""
import argparse,hashlib,json,math,re,struct
from pathlib import Path
from functools import lru_cache

ROOT=Path(__file__).resolve().parents[1]
SOURCE=ROOT/'native/source'
INCLUDE='#include "wf_shared_expressions.h"'
NAME=r't[ca]\d+_\d+'
SYMBOL=r'wf_expr_[0-9a-f]{64}'
ARRAY=re.compile(r'static const WfExprToken ('+NAME+r')\[\]=\{([^\n]*)\};\n')
ALIAS=re.compile(r'^#define ('+NAME+r') ('+SYMBOL+r')\n',re.M)
DEFINITION=re.compile(r'const WfExprToken ('+SYMBOL+r')\[(\d+)\]=\{([^\n]*)\};\n')
OPS={name:i for i,name in enumerate(('WF_E_NUMBER','WF_E_X','WF_E_Y','WF_E_ALT','WF_E_ADD','WF_E_SUB','WF_E_MUL','WF_E_DIV','WF_E_COUNTER'))}|{'100':100,'101':101}
TOKEN=re.compile(r'\{(WF_E_[A-Z]+|100|101),(-?\d+),(-?\d+),(-?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?)\}')

@lru_cache(maxsize=4096)
def tokens(body):
    items=TOKEN.findall(body)
    if not 1<=len(items)<=32 or ','.join('{'+','.join(v)+'}'for v in items)!=body:
        raise ValueError('noncanonical expression initializer')
    for op,obj,index,value in items:
        if op not in OPS or any(not -(1<<31)<=int(v)<(1<<31)for v in(obj,index))or not math.isfinite(float(value)):
            raise ValueError('invalid expression token')
    return tuple(items)

def symbol(body):
    tokens(body)
    return 'wf_expr_'+hashlib.sha256(body.encode('ascii')).hexdigest()

def insert(bank,name,body):
    if symbol(body)!=name:raise ValueError('expression content address mismatch')
    if name in bank and bank[name]!=body:raise ValueError('expression digest collision')
    bank[name]=body

def transform(text):
    bank={};names=set()
    def replace(match):
        name,body=match.groups()
        if name in names:raise ValueError('duplicate local expression name')
        names.add(name);shared=symbol(body);insert(bank,shared,body)
        return f'#define {name} {shared}\n'
    result=ARRAY.sub(replace,text)
    if re.search(r'static const WfExprToken '+NAME,result):raise ValueError('unparsed local expression declaration')
    if INCLUDE not in result:result=INCLUDE+'\n'+result
    return result,bank

def expand(text,bank):
    def replace(match):
        name,shared=match.groups()
        if shared not in bank:raise ValueError('missing expression content')
        return f'static const WfExprToken {name}[]={{'+bank[shared]+'};\n'
    return ALIAS.sub(replace,text).replace(INCLUDE+'\n','')

def write_changed(path,text):
    if not path.exists()or path.read_text()!=text:path.write_text(text)

def generate(migrate=False,*,overrides=None,additions=None,rule_bodies=None,plan_only=False):
    overrides=overrides or {};additions=additions or {};profiles=sorted(SOURCE.glob('*_script_data.h'))
    if not profiles:raise ValueError('no scene profiles')
    if set(overrides)-set(profiles):raise ValueError('unknown expression profile override')
    original={p:p.read_text()for p in profiles};texts={p:overrides.get(p,original[p])for p in profiles}
    bank={};current=SOURCE/'wf_shared_expressions.c'
    if current.exists():
        for name,length,body in DEFINITION.findall(current.read_text()):
            if len(tokens(body))!=int(length):raise ValueError('expression declaration size mismatch')
            insert(bank,name,body)
    for name,body in additions.items():insert(bank,name,body)
    from prepare_native_shared_rules import expand as expand_rules,load_bank as load_rules,RULE_INCLUDE
    rule_bodies=load_rules()if rule_bodies is None else rule_bodies
    prepared={};proofs=[];needed=set();array_count=token_count=0
    for path,text in texts.items():
        legacy=ARRAY.findall(text)
        if legacy and not migrate:raise ValueError('legacy expressions require --migrate: '+path.name)
        converted,new=transform(text)
        for name,body in new.items():insert(bank,name,body)
        aliases=ALIAS.findall(converted)
        if not aliases or len({n for n,_ in aliases})!=len(aliases):raise ValueError('missing/duplicate expression aliases')
        program=expand_rules(converted,rule_bodies)if RULE_INCLUDE in converted else converted
        old_program=expand_rules(text,rule_bodies)if RULE_INCLUDE in text else text
        before=expand(old_program,bank);after=expand(program,bank)
        if before!=after:raise ValueError('scene expression round-trip mismatch: '+path.name)
        references=re.findall(r'\{('+NAME+r'),(\d+)\}',program)
        if len(references)!=len(aliases)or {n for n,_ in references}!={n for n,_ in aliases}:
            raise ValueError('missing/duplicate expression references: '+path.name)
        lengths={n:len(tokens(bank[s]))for n,s in aliases}
        if any(lengths[n]!=int(size)for n,size in references):raise ValueError('expression reference length mismatch')
        count=sum(lengths.values());array_count+=len(aliases);token_count+=count;needed.update(s for _,s in aliases)
        proofs.append(dict(name=path.stem.removesuffix('_script_data'),arrays=len(aliases),tokens=count,
                           expanded_sha256=hashlib.sha256(after.encode()).hexdigest()))
        prepared[path]=converted
    # The union is recomputed from every current profile, not just overrides.
    bank={name:bank[name]for name in sorted(needed)}
    header=['/* Generated immutable expression tokens; borrowed, never free. */','#ifndef WF_SHARED_EXPRESSIONS_H',
            '#define WF_SHARED_EXPRESSIONS_H','#include "wf_events.h"']
    body=['/* Generated identical token initializers; no cached results. */','#include "wf_shared_expressions.h"',
          '_Static_assert(sizeof(WfExprToken)==24,"measured expression token ABI");']
    expected=['/* Generated exact opcode/integer/IEEE754 fixtures, not game data. */',
              'static const ExpectedToken expected_tokens[]={']
    cases=['static const ExpressionCase expression_cases[]={'];offset=0
    for name,initializer in bank.items():
        values=tokens(initializer);count=len(values)
        header.append(f'extern const WfExprToken {name}[{count}];')
        body.append(f'const WfExprToken {name}[{count}]={{'+initializer+'};')
        cases.append('{%s,%d,%d},'%(name,count,offset));offset+=count
        for op,obj,index,value in values:
            bits=struct.unpack('<Q',struct.pack('<d',float(value)))[0]
            expected.append('{%d,%s,%s,UINT64_C(%d)},'%(OPS[op],obj,index,bits))
    header.append('#endif');expected.append('};');cases.append('};')
    manifest=dict(profiles=proofs,arrays=array_count,tokens=token_count,unique_arrays=len(bank),
                  unique_tokens=offset,token_bytes=24,legacy_bytes=token_count*24,shared_bytes=offset*24,
                  bodies={name:dict(tokens=len(tokens(value)),initializer=value)for name,value in bank.items()})
    # Malformed bodies, references, collisions and all profile proofs are
    # validated before any source or bank artifact is changed.
    outputs=prepared|{SOURCE/'wf_shared_expressions.h':'\n'.join(header)+'\n',
                      SOURCE/'wf_shared_expressions.c':'\n'.join(body)+'\n',
                      ROOT/'native/tests/shared_expression_cases.h':'\n'.join(expected+cases)+'\n',
                      ROOT/'analysis/native-shared-expressions-manifest.json':json.dumps(manifest,indent=2)+'\n'}
    if plan_only:return manifest,outputs
    for path,text in outputs.items():write_changed(path,text)
    print('SHARED_EXPRESSIONS',array_count,'->',len(bank),'arrays;',token_count*24,'->',offset*24,'token bytes')
    return manifest

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--migrate',action='store_true');args=parser.parse_args();generate(args.migrate)
