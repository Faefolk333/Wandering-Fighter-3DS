"""Fresh-build recipes. These only read the selected game, never old game packs."""
import argparse,hashlib,importlib,json,math,os,runpy,subprocess,sys
from pathlib import Path

def baseline(root):
    # One interpreter shares imported event/object metadata between recipes.
    runpy.run_path(str(root/'decode_images.py'),run_name='__main__')
    import prepare_preview
    prepare_preview.render_all(indices={4})
    runpy.run_path(str(root/'prepare_demo.py'),run_name='__main__')
    for name in ('body','grass','grass_death','gold','player_hurt','revival','player_death','continue_menu','map','frontend','scene_globals','scene_flow','activation','ink'):
        module=importlib.import_module('prepare_native_'+name)
        module.generate()

def compact(root):
    for name,args in (('terrain',['--write']),('compact_art',[]),('audio',[])):
        sys.argv=['prepare_native_'+name+'.py',*args]
        runpy.run_path(str(root/f'runtime/prepare_native_{name}.py'),run_name='__main__')

def generate(root):
    # This opt-in bootstrap is essential: a clean source release has no banks.
    os.environ['WF_GENERATE_LOCAL_TABLES']='1'
    from prepare_native_tutorial import initial_data
    _,_,blob=initial_data(28);(root/'native/romfs/tutorial-initial.bin').write_bytes(blob)
    for module in ('tutorial_script','tutorial_display','area1','area2a','area2b','area3','area4','stage_batch'):
        importlib.import_module('prepare_native_'+module).generate()
    from prepare_native_shared_expressions import generate as expressions
    from prepare_native_shared_rules import generate as rules
    from prepare_native_shared_masks import generate as masks
    expressions(migrate=True);rules(migrate=True);masks(migrate=True)

def synthesize(root,fluid,font):
    import numpy as np
    from audio_timing import midi_duration
    from import_native_music import encode,decode
    output=root/'native/romfs/audio';output.mkdir(exist_ok=True,parents=True)
    work=root/'analysis/music-build';work.mkdir(exist_ok=True,parents=True)
    cfg=work/'empty.cfg';cfg.write_text('# No user/system synthesizer configuration\n')
    manifest=[];rate=8000
    for handle in range(20):
        midi=root/f'extracted/audio/music-{handle}.bin';raw=work/f'music-{handle}.s16'
        result=subprocess.run([str(fluid),'-ni','-f',str(cfg),'-F',str(raw),'-T','raw','-O','s16','-E','little','-r',str(rate),'-g','0.2','-R','yes','-C','yes','-o','player.timing-source=sample',str(font),str(midi)],capture_output=True,text=True,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
        (work/f'music-{handle}.log').write_text(result.stdout+result.stderr,encoding='utf-8')
        if result.returncode:raise ValueError('MIDI synthesis failed: '+str(handle))
        frames=math.ceil(midi_duration(midi.read_bytes())*rate/1000)
        stereo=np.fromfile(raw,dtype='<i2')
        if stereo.size<frames*2:raise ValueError('MIDI renderer ended before original end-of-track')
        mono=stereo[:frames*2].reshape(-1,2).astype(np.int32).sum(axis=1)//2
        pcm=np.clip((mono+32768)//256,0,255).astype('u1').tobytes()
        packed=encode(handle,pcm,rate,1);back,info=decode(packed)
        if back!=pcm:raise ValueError('Music roundtrip mismatch')
        path=output/f'music-{handle}.wfm';path.write_bytes(packed)
        manifest.append(dict(**info,file=path.name,bytes=len(packed),sha256=hashlib.sha256(packed).hexdigest(),midi_sha256=hashlib.sha256(midi.read_bytes()).hexdigest(),renderer='FluidSynth / user-selected SoundFont / mono PCM8 8000Hz / exact original EOT'))
        print('MUSIC',handle,'READY',frames,'frames',flush=True)
    (root/'analysis/native-music-assets.json').write_text(json.dumps(manifest,indent=2)+'\n')

def main(argv=None):
    p=argparse.ArgumentParser();p.add_argument('task',choices=('baseline','compact','programs','music','stage'));p.add_argument('root',type=Path);p.add_argument('--fluid');p.add_argument('--font');args=p.parse_args(argv)
    root=args.root.resolve();sys.path.insert(0,str(root/'runtime'));sys.path.insert(0,str(root));os.chdir(root)
    if args.task=='baseline':baseline(root)
    elif args.task=='compact':compact(root)
    elif args.task=='programs':generate(root)
    elif args.task=='music':synthesize(root,args.fluid,args.font)
    else:
        from prepare_native_test_release import prepare
        prepare(root/'native/personal-build','personal-0.2.12',compress_art=True)
if __name__=='__main__':main()
