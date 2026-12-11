"""Windows personal CIA builder. Input validation, isolated regeneration, no upload."""
import argparse,hashlib,json,os,runpy,shlex,shutil,subprocess,sys,time,threading,traceback
from concurrent.futures import ThreadPoolExecutor,as_completed
from pathlib import Path
try:from .source_export import export,audit,sha
except ImportError:from source_export import export,audit,sha

SUPPORTED_SHA='4fe48142515bde1e18eaceca71c15db0713a58656e72709306c5abfe72c000ed'
NEBULA_COMMIT='c011feb0cb77187c17b1fd0d33d275edb083f7a6'
FONTS=('framd.ttf','FRAMDCN.TTF','arial.ttf','arialbd.ttf','micross.ttf','cour.ttf')
SPAWN_LOCK=threading.Lock()

def project_root():
    if getattr(sys,'frozen',False):return Path(sys._MEIPASS)/'source'
    return Path(__file__).resolve().parents[2]

def validate_game(path):
    path=Path(path).resolve()
    if not path.is_file()or path.is_symlink()or path.stat().st_size!=7169005 or sha(path)!=SUPPORTED_SHA:
        raise ValueError('Unsupported game. Use the original English Wandering fighter.exe (7,169,005 bytes). It is only read, never executed.')
    return path

def discover(root=None):
    root=Path(root or project_root())
    appdir=Path(sys.executable).parent if getattr(sys,'frozen',False)else root/'distribution'
    # Default to our pinned portable tools. An unrelated older system SDK
    # or dotnet.exe on PATH must not turn a one-click build into manual setup.
    sdk=Path(os.environ.get('DEVKITPRO_WINDOWS',str(appdir/'tools/devkitpro')))
    def pick(env,candidates):
        configured=os.environ.get(env)
        if configured:return str(Path(configured).resolve())
        return str(next((Path(p).resolve()for p in candidates if p and Path(p).exists()),''))
    return dict(python=sys.executable,dotnet=pick('WF_DOTNET',[appdir/'tools/dotnet/dotnet.exe']),
        nebula=pick('WF_NEBULA',[appdir/'tools/NebulaFD',root/'vendor/Nebula']),
        bash=pick('WF_BASH',['C:/devkitPro/msys64/usr/bin/bash.exe']),devkitpro=str(sdk),
        makerom=pick('WF_MAKEROM',[appdir/'tools/makerom.exe']),
        ctrtool=pick('WF_CTRTOOL',[appdir/'tools/ctrtool.exe',shutil.which('ctrtool')]),
        fluid=pick('WF_FLUIDSYNTH',[appdir/'tools/fluidsynth/bin/fluidsynth.exe',root/'vendor/FluidSynth-2.6.1/runtime/fluidsynth-v2.6.1-win10-x64-cpp11/bin/fluidsynth.exe']),
        soundfont=pick('WF_SOUNDFONT',[appdir/'tools/GeneralUser-GS.sf2',root/'vendor/GeneralUser-GS/GeneralUser-GS.sf2']),
        banner=pick('WF_BANNER',[root/'distribution/artwork-image/banner.bnr']),
        icon=pick('WF_ICON',[root/'distribution/artwork-image/icon.smdh']))

def preflight(settings):
    problems=[]
    for name in ('dotnet','makerom','fluid','soundfont','banner','icon'):
        if not settings.get(name)or not Path(settings[name]).is_file():problems.append('Missing '+name)
    nebula=Path(settings.get('nebula',''))
    if not(nebula/'Nebula.Core/Nebula.Core.csproj').is_file():problems.append('Missing separately obtained NebulaFD source')
    sdk=Path(settings.get('devkitpro',''))
    for relative in ('devkitARM/bin/arm-none-eabi-gcc.exe','libctru/lib/libctru.a','portlibs/3ds/lib/libz.a','tools/bin/3dsxtool.exe'):
        if not(sdk/relative).is_file():problems.append('Missing devkitPro component: '+relative)
    if problems:raise ValueError('\n'.join(problems)+'\nAutomatic tool preparation did not finish. Retry with an internet connection.')

def pycmd(script,*args):
    if getattr(sys,'frozen',False):return[sys.executable,'--worker',str(script),*map(str,args)]
    return[sys.executable,'-u',str(script),*map(str,args)]

def msys(path):
    path=Path(path).resolve().as_posix()
    if len(path)<3 or path[1]!=':':raise ValueError('Expected absolute Windows path')
    return'/'+path[0].lower()+path[2:]

class Builder:
    def __init__(self,source,output,settings,log=print,progress=None):
        self.source=Path(source).resolve();self.output=Path(output).resolve();self.settings=settings;self.log=log;self.progress=progress or(lambda *_:None);self.completed=[];self.timings={}
    def command(self,args,cwd,env=None):
        self.log('Running: '+Path(str(args[0])).name+' '+(' '.join(str(v)for v in args[1:3])))
        flags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0
        child_env=dict(os.environ if env is None else env);child_env.update(PYTHONUTF8='1',DOTNET_CLI_UI_LANGUAGE='en-US',DOTNET_CLI_TELEMETRY_OPTOUT='1',DOTNET_NOLOGO='1')
        if self.settings.get('dotnet'):
            child_env['DOTNET_ROOT']=str(Path(self.settings['dotnet']).parent)
            child_env['DOTNET_ROOT_X64']=child_env['DOTNET_ROOT']
        clear_dll=getattr(sys,'frozen',False)and os.name=='nt'and Path(str(args[0])).resolve()!=Path(sys.executable).resolve()
        with SPAWN_LOCK:
            if clear_dll:
                import ctypes
                ctypes.windll.kernel32.SetDllDirectoryW(None)
            try:proc=subprocess.Popen(list(map(str,args)),cwd=cwd,env=child_env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,encoding='utf-8',errors='replace',creationflags=flags)
            finally:
                if clear_dll:ctypes.windll.kernel32.SetDllDirectoryW(str(sys._MEIPASS))
        with proc:
            for line in proc.stdout:self.log(line.rstrip())
            code=proc.wait()
        if code:raise RuntimeError('Tool failed (exit '+str(code)+'). See build.log. Your original game was not changed.')
    def run(self,game):
        game=validate_game(game)
        if self.output.exists()or self.output==self.source or self.output in self.source.parents:raise ValueError('Choose a NEW output folder; existing folders are never overwritten')
        if self.output.is_relative_to(self.source):raise ValueError('Choose an output folder outside the source/tool folder')
        parent=self.output.parent
        while not parent.exists():parent=parent.parent
        if shutil.disk_usage(parent).free<3*1024**3:raise ValueError('At least 3 GB free space is required for the fresh build')
        self.output.mkdir(parents=True);root=self.output/'private-work/source'
        self.root=root
        original_log=self.log
        with(self.output/'build.log').open('w',encoding='utf-8')as logfile:
            log_lock=threading.Lock()
            def logged(message):
                with log_lock:logfile.write(str(message)+'\n');logfile.flush();original_log(str(message))
            self.log=logged
            try:
                try:from .dependencies import ensure
                except ImportError:from dependencies import ensure
                self.phase('Prepare portable tools (first build only)',1,lambda:self.prepare_tools(ensure))
                preflight(self.settings)
                try:from .personal_cache import PersonalCache
                except ImportError:from personal_cache import PersonalCache
                cache=PersonalCache(self.source,self.settings)
                if cache.restore(self.output,self.log):
                    self.progress(100,'Finished — verified local result reused')
                    return self.output/'Wandering-Fighter-personal.cia'
                # Export again even when starting from a clean source release.
                # The allowlist cannot acquire cached ROMFS/native objects.
                export(self.source,root);count=audit(root);self.log('Source-only export verified: '+str(count)+' files')
                self.steps(game)
                cache.save(self.output,self.root/'native/personal-build/assets-manifest.json',self.log)
            except Exception:
                self.log(traceback.format_exc());raise
            finally:self.log=original_log
        return self.output/'Wandering-Fighter-personal.cia'
    def phase(self,name,percent,action):
        self.progress(percent,name);self.log('\n=== '+name+' ===');start=time.monotonic()
        try:action();self.completed.append(name)
        finally:
            self.timings[name]=round(time.monotonic()-start,3)
            self.log('Elapsed: '+str(self.timings[name])+' seconds')
            (self.output/'build-state.json').write_text(json.dumps(dict(completed=self.completed,seconds=self.timings,source_sha256=SUPPORTED_SHA),indent=2)+'\n')
    def prepare_tools(self,ensure):
        self.settings=ensure(self.source,self.settings,self.log,self.progress)
    def steps(self,game):
        r=self.root;s=self.settings
        for folder in ('analysis','preview','native/romfs','native/tests'): (r/folder).mkdir(parents=True,exist_ok=True)
        def dependency():
            nebula=Path(s['nebula']);target=r/'vendor/Nebula'
            shutil.copytree(nebula/'Nebula.Core',target/'Nebula.Core',ignore=shutil.ignore_patterns('bin','obj'))
            (target/'.resources').mkdir(parents=True);shutil.copy2(nebula/'.resources/zlibwapi.dll',target/'.resources/zlibwapi.dll')
            self.command([s['dotnet'],'build',r/'extractor/Extractor.csproj','-c','Release','--nologo'],r)
        self.phase('Build separately supplied extractor dependency',2,dependency)
        extractor=r/'extractor/bin/Release/net10.0-windows/Extractor.exe'
        def extraction():
            self.command([extractor,game,r/'extracted','all'],r)
        self.phase('Read original game (never execute it)',8,extraction)
        def baseline():
            self.command(pycmd(r/'distribution/converter/recipes.py','baseline',r),r)
        self.phase('Decode original graphics, events, UI and sounds',18,baseline)
        self.phase('Generate all original scene programs from scratch',35,lambda:self.command(pycmd(r/'distribution/converter/recipes.py','programs',r),r))
        self.phase('Verify terrain and compress graphics',58,lambda:self.command(pycmd(r/'distribution/converter/recipes.py','compact',r),r))
        self.phase('Render the original MIDI music locally',67,lambda:self.command(pycmd(r/'distribution/converter/recipes.py','music',r,'--fluid',s['fluid'],'--font',s['soundfont']),r))
        self.phase('Stage and hash all 120 game assets',79,lambda:self.command(pycmd(r/'distribution/converter/recipes.py','stage',r),r))
        def arm():
            sdk=Path(s['devkitpro']);native=r/'native';staged=native/'personal-build';objects=staged/'objects';objects.mkdir(exist_ok=True)
            gcc=sdk/'devkitARM/bin/arm-none-eabi-gcc.exe'
            arch=['-march=armv6k','-mtune=mpcore','-mfloat-abi=hard','-mtp=soft']
            flags=['-Wall','-Wextra','-O2','-ffunction-sections','-fdata-sections',*arch,'-I'+str(sdk/'libctru/include'),'-I'+str(sdk/'portlibs/3ds/include')]
            # Use Windows-native compiler executables. No MSYS, make, shell
            # environment or system PATH modification is required.
            sources=[native/'source/main.c',*sorted((native/'source').glob('wf_*.c'))]
            def compile_one(source):
                self.log('Compiling '+source.name)
                extra=['-DWF_3DS_AUDIO'] if source.name=='wf_audio_device.c' else []
                self.command([gcc,*flags,*extra,'-c',source,'-o',objects/(source.stem+'.o')],native)
            with ThreadPoolExecutor(max_workers=min(4,os.cpu_count()or 2)) as pool:
                for index,future in enumerate(as_completed([pool.submit(compile_one,source) for source in sources]),1):
                    future.result();self.progress(85+9*index/len(sources),'Compile native port: '+str(index)+' / '+str(len(sources)))
            elf=staged/'wandering-fighter.elf'
            self.command([gcc,'-specs=3dsx.specs',*arch,'-Wl,--gc-sections','-L'+str(sdk/'libctru/lib'),'-L'+str(sdk/'portlibs/3ds/lib'),*[objects/(p.stem+'.o') for p in sources],'-lctru','-lm','-lz','-o',elf],native)
            self.command([sdk/'tools/bin/3dsxtool.exe',elf,staged/'wandering-fighter.3dsx','--smdh='+str(s['icon']),'--romfs='+str(staged/'romfs')],native)
            self.command(pycmd(r/'runtime/verify_native_3dsx.py',r/'native/personal-build/wandering-fighter.3dsx'),r)
        self.phase('Compile the native 3DS port',85,arm)
        def cia():
            result=self.output/'Wandering-Fighter-personal.cia';staged=r/'native/personal-build'
            self.command([s['makerom'],'-f','cia','-target','t','-exefslogo','-o',result,'-elf',staged/'wandering-fighter.elf','-rsf',r/'distribution/personal.rsf','-icon',s['icon'],'-banner',s['banner'],'-DAPP_ROMFS='+str(staged/'romfs'),'-ver','178'],r)
            if not result.is_file()or result.stat().st_size<1024*1024:raise ValueError('CIA was not produced')
            # A local user build is not permission to publish its embedded data.
            shutil.copy2(staged/'wandering-fighter.3dsx',self.output/'Wandering-Fighter-personal.3dsx')
            if s.get('ctrtool')and Path(s['ctrtool']).is_file():self.command([s['ctrtool'],'--verify',result],r)
            records={p.name:dict(bytes=p.stat().st_size,sha256=sha(p))for p in self.output.iterdir()if p.suffix in('.cia','.3dsx')}
            try:from .verify_cia import verify
            except ImportError:from verify_cia import verify
            cia_checks=verify(result,json.loads((staged/'assets-manifest.json').read_text()),s['banner'],s['icon'])
            (self.output/'verification.json').write_text(json.dumps(dict(schema=1,private_personal_build=True,source_sha256=SUPPORTED_SHA,files=records,device_tested=False,music='Fresh synthesis from original MIDI; not the previously hand-rendered WAV set',cia_title_id='000400000f7a5100 (provisional private test ID)',cia_checks=cia_checks),indent=2)+'\n')
            (self.output/'PRIVATE-DO-NOT-UPLOAD.txt').write_text('These personal files contain data converted from your game. Do not upload them to the public source repository.\nBack up SD:/3ds/wandering-fighter before testing. Install the CIA with your existing homebrew installer, or copy the 3DSX into a new Homebrew Launcher folder. A new launcher folder does not isolate saved games.\nNew Nintendo 3DS only. Physical-device compatibility has not been verified by this tool.\n',encoding='utf-8')
        self.phase('Package and verify your personal CIA',95,cia);self.progress(100,'Finished - your files remain local')

def main(argv=None):
    if sys.stdout and hasattr(sys.stdout,'reconfigure'):sys.stdout.reconfigure(errors='replace')
    p=argparse.ArgumentParser();p.add_argument('--game',type=Path);p.add_argument('--output',type=Path);p.add_argument('--settings',type=Path);p.add_argument('--check',action='store_true');p.add_argument('--export-source',type=Path);args=p.parse_args(argv)
    root=project_root();settings=discover(root)
    if args.settings:settings.update(json.loads(args.settings.read_text(encoding='utf-8-sig')))
    if args.export_source:records=export(root,args.export_source);print('SOURCE_ONLY_FILES='+str(len(records))+' AUDITED='+str(audit(args.export_source)));return
    if args.check:preflight(settings);print('Dependencies found. Original game has not been read.');return
    if not args.game or not args.output:p.error('--game and --output are required')
    result=Builder(root,args.output,settings).run(args.game);print('PERSONAL_CIA_READY='+str(result))
if __name__=='__main__':main()
