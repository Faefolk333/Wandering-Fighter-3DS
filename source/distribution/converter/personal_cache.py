"""Local-only personal results, keyed by game, sources, branding and tool bytes."""
import hashlib,json,os,shutil,tempfile
from pathlib import Path
try:
    from .dependencies import cache_root
    from .source_export import source_files,sha
    from .verify_cia import verify
except ImportError:
    from dependencies import cache_root
    from source_export import source_files,sha
    from verify_cia import verify

FILES=('Wandering-Fighter-personal.cia','Wandering-Fighter-personal.3dsx','verification.json','PRIVATE-DO-NOT-UPLOAD.txt','assets-manifest.json')

class PersonalCache:
    def __init__(self,source,settings):
        records={p.relative_to(source).as_posix():sha(p) for p in source_files(source)}
        for key in ('fluid','soundfont','makerom','banner','icon'):records['tool/'+key]=sha(settings[key])
        sdk=Path(settings['devkitpro'])
        for name in ('devkitARM/bin/arm-none-eabi-gcc.exe','libctru/lib/libctru.a','portlibs/3ds/lib/libz.a','tools/bin/3dsxtool.exe'):records['sdk/'+name]=sha(sdk/name)
        fonts=Path(os.environ.get('WINDIR','C:/Windows'))/'Fonts'
        for name in ('framd.ttf','FRAMDCN.TTF','arial.ttf','arialbd.ttf','micross.ttf','cour.ttf','segoeui.ttf'):
            path=fonts/name;records['font/'+name]=sha(path) if path.is_file() else None
        self.key=hashlib.sha256(json.dumps(records,sort_keys=True).encode()).hexdigest()
        self.folder=cache_root()/'personal-results'/self.key;self.settings=settings
    def restore(self,output,log):
        manifest=self.folder/'cache.json'
        if not manifest.is_file():return False
        try:
            records=json.loads(manifest.read_text())
            if set(records)!=set(FILES):raise ValueError('Cache allowlist mismatch')
            for name in FILES:
                path=self.folder/name
                if path.is_symlink() or sha(path)!=records[name]:raise ValueError('Cache changed')
            assets=json.loads((self.folder/'assets-manifest.json').read_text())
            verify(self.folder/FILES[0],assets,self.settings['banner'],self.settings['icon'])
        except (ValueError,OSError,KeyError) as error:
            log('Local result ignored; rebuilding: '+str(error));return False
        for name in FILES:
            if name!='assets-manifest.json':shutil.copy2(self.folder/name,output/name)
        report=json.loads((output/'verification.json').read_text());report['reused_verified_local_cache']=True
        (output/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
        log('Verified personal result reused from this PC. No game data downloaded.')
        return True
    def save(self,output,assets,log):
        # Cache is optional. A full drive must not turn a verified build into
        # a reported failure. Never write these files into public packaging.
        temporary=None
        try:
            self.folder.parent.mkdir(parents=True,exist_ok=True)
            temporary=Path(tempfile.mkdtemp(prefix='.new-',dir=self.folder.parent))
            for name in FILES:shutil.copy2(assets if name=='assets-manifest.json' else output/name,temporary/name)
            (temporary/'cache.json').write_text(json.dumps({name:sha(temporary/name) for name in FILES},indent=2)+'\n')
            if self.folder.exists():
                # Preserve a suspect previous cache for inspection, replacing
                # its key with a fresh verified result without recursive delete.
                self.folder.rename(self.folder.with_name(self.folder.name+'-old-'+temporary.name))
            temporary.rename(self.folder);temporary=None
            log('Personal result cached locally for the next build.')
        except OSError as error:log('Build ready; optional cache skipped: '+str(error))
        finally:
            if temporary is not None:
                for path in temporary.iterdir():path.unlink()
                temporary.rmdir()
