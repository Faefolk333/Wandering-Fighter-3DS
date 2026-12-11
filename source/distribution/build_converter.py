"""Build the Windows executable from an audited, game-data-free payload."""
import argparse,ast,importlib.util,os,ssl,subprocess,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from converter.source_export import export,audit,source_files

def build(root,output,cache,payload):
    records=export(root,payload);audit(payload)
    imports=set()
    for path in source_files(root):
        if path.suffix!='.py':continue
        for node in ast.walk(ast.parse(path.read_text(encoding='utf-8-sig'))):
            if isinstance(node,ast.Import):imports.update(n.name.split('.')[0]for n in node.names)
            elif isinstance(node,ast.ImportFrom)and node.module:imports.add(node.module.split('.')[0])
    hidden=sorted(n for n in imports if n in sys.stdlib_module_names and importlib.util.find_spec(n))
    args=[sys.executable,'-m','PyInstaller','--noconfirm','--onefile','--console','--name','WanderingFighterConverter','--distpath',str(output.resolve()),'--workpath',str(cache.resolve()),'--specpath',str(cache.resolve()),'--paths',str(root/'distribution/converter'),'--add-data',str(payload.resolve())+os.pathsep+'source','--collect-all','PIL','--collect-all','numpy','--icon',str(root/'distribution/artwork-image/icon.png')]
    args+=['--collect-all','zstandard']
    # This runtime's ssl.SSLContext loads a companion trust-policy PEM using
    # ssl.__file__. PyInstaller detects DLLs, but not that dynamic file read.
    # Keep the original file and verification behavior unchanged in onefile.
    ssl_policy=Path(ssl.__file__).with_name('codex-rejected-cas.pem')
    if ssl_policy.is_file():args+=['--add-data',str(ssl_policy)+os.pathsep+'.']
    for name in hidden:args+=['--hidden-import',name]
    args.append(str(root/'distribution/converter/app.py'))
    print('AUDITED_SOURCE_FILES',len(records),'STDLIB_IMPORTS',len(hidden),flush=True);subprocess.run(args,check=True,cwd=root)
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--cache',type=Path,required=True);p.add_argument('--payload',type=Path,required=True);a=p.parse_args();build(Path(__file__).resolve().parents[1],a.output,a.cache,a.payload)
