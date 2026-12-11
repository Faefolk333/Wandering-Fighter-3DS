"""Strict batch conversion: one manifest, original programs/art, no console package."""
import json,argparse
from stage_runner import ROOT
from stage_batch import PROFILES,describe
from prepare_native_tutorial import initial_data
from prepare_native_tutorial_script import generate as script
from prepare_native_tutorial_display import generate as display
from emit_native_stage_bindings import emit
def generate(bindings_only=False,indices=None):
    if indices is not None and (not indices or set(indices)-{p[0]for p in PROFILES}):raise ValueError('unknown selected batch profile')
    manifest=[];failures=[]
    for profile in PROFILES:
        index,name=profile[:2]
        try:
            descriptor,rules=describe(profile)
            if not bindings_only and (indices is None or index in indices):
                _,_,blob=initial_data(index,512);script(index,name,rules,512);display(index,name,rules)
                (ROOT/'native/romfs'/f'{name}-initial.bin').write_bytes(blob)
            else:
                for suffix in ('script','display'):
                    if not(ROOT/'native/source'/f'{name}_{suffix}_data.h').exists():raise ValueError('missing compiled data; run full prepare first')
                if not(ROOT/'native/romfs'/f'{name}-initial.bin').exists():raise ValueError('missing initial data')
            descriptor['rgba_bytes']=(ROOT/'native/romfs'/f'{name}.rgba').stat().st_size
            manifest.append(descriptor)
            print(name,'BATCH PREPARED',flush=True)
        except Exception as error:
            failures.append(dict(name=name,error=str(error)));print(name,'BLOCKED:',error,flush=True)
    (ROOT/'analysis/native-stage-batch-manifest.json').write_text(json.dumps(dict(profiles=manifest,failures=failures),indent=2)+'\n')
    if failures:raise ValueError(f'{len(failures)} profiles failed strict conversion; never silently enable them')
    emit(manifest)
if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--bindings-only',action='store_true');parser.add_argument('--indices',type=int,nargs='+');args=parser.parse_args();generate(args.bindings_only,args.indices)
