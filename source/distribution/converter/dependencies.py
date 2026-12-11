"""Private portable tools: pinned downloads, no installers or administrator rights."""
import hashlib,json,os,shutil,tarfile,time,urllib.request,zipfile
from contextlib import contextmanager
from pathlib import Path,PurePosixPath

def cache_root():
    return Path(os.environ.get('WF_CACHE',str(Path(os.environ.get('LOCALAPPDATA',Path.home()))/'WanderingFighterConverter')))

def digest(path,algorithm='sha256'):
    with Path(path).open('rb') as f:return hashlib.file_digest(f,algorithm).hexdigest()

def checked(path,package):
    return path.is_file() and all(digest(path,key)==package[key] for key in ('sha256','sha512') if key in package)

def relative_name(name,prefix=''):
    if '\\' in name:raise ValueError('Unsafe archive path')
    name=PurePosixPath(name)
    if name.is_absolute() or any(p in ('..',) or ':' in p for p in name.parts):raise ValueError('Unsafe archive path')
    value=name.as_posix().removeprefix('./')
    if prefix:
        if not value.startswith(prefix):return None
        value=value[len(prefix):]
    return PurePosixPath(value) if value and value!='.' else None

@contextmanager
def unpacked_tar(path,kind):
    if kind=='tar.zst':
        import zstandard
        with path.open('rb') as raw,zstandard.ZstdDecompressor().stream_reader(raw) as stream,tarfile.open(fileobj=stream,mode='r|') as archive:yield archive
    else:
        with tarfile.open(path,'r:gz') as archive:yield archive

def extract(path,target,kind,prefix=''):
    """Never extract executable links or write outside the private target."""
    target.mkdir(parents=True,exist_ok=True);written=[]
    if kind=='file':shutil.copy2(path,target/'GeneralUser-GS.sf2');return ['GeneralUser-GS.sf2']
    if kind=='zip':
        with zipfile.ZipFile(path) as archive:
            for item in archive.infolist():
                rel=relative_name(item.filename,prefix)
                if rel is None:continue
                if (item.external_attr>>16)&0o170000==0o120000:raise ValueError('Archive symlink rejected')
                out=target/rel
                if item.is_dir():out.mkdir(parents=True,exist_ok=True);continue
                out.parent.mkdir(parents=True,exist_ok=True)
                with archive.open(item) as source,out.open('wb') as dest:shutil.copyfileobj(source,dest)
                written.append(rel.as_posix())
        return written
    links=[];auto=None
    with unpacked_tar(path,kind) as archive:
        for item in archive:
            if prefix=='auto':
                if auto is None:auto=item.name.split('/')[0]+'/'
                chosen=auto
            else:chosen=prefix
            rel=relative_name(item.name,chosen)
            if rel is None:continue
            out=target/rel
            if item.isdir():out.mkdir(parents=True,exist_ok=True)
            elif item.isfile():
                out.parent.mkdir(parents=True,exist_ok=True)
                with archive.extractfile(item) as source,out.open('wb') as dest:shutil.copyfileobj(source,dest)
                written.append(rel.as_posix())
            elif item.issym() or item.islnk():
                # Pacman packages use internal aliases. Materialize copies;
                # Windows does not need symlink privileges to use the SDK.
                raw=PurePosixPath(item.linkname)
                if raw.is_absolute() or '\\' in item.linkname or any(':' in p for p in raw.parts):raise ValueError('Unsafe archive link')
                if item.islnk():
                    linkrel=relative_name(item.linkname,chosen)
                    if linkrel is None:raise ValueError('Archive hardlink escapes prefix')
                    source=(target/linkrel).resolve()
                else:source=(out.parent/str(raw)).resolve()
                if not source.is_relative_to(target.resolve()):raise ValueError('Archive link escapes target')
                links.append((source,out))
            else:raise ValueError('Unsupported archive entry')
    while links:
        pending=[]
        for source,out in links:
            if source.is_file():out.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(source,out);written.append(out.relative_to(target).as_posix())
            else:pending.append((source,out))
        if len(pending)==len(links):raise ValueError('Unresolved archive link')
        links=pending
    return written

def download(package,folder,log):
    folder.mkdir(parents=True,exist_ok=True);path=folder/package['id']
    if checked(path,package):return path
    partial=path.with_suffix('.partial');partial.unlink(missing_ok=True)
    log('Downloading '+package['id']+' from '+package['url'].split('/')[2])
    try:
        request=urllib.request.Request(package['url'],headers={'User-Agent':'WanderingFighterConverter/0.2 (portable dependency setup)'})
        with urllib.request.urlopen(request,timeout=60) as response,partial.open('wb') as dest:
            last=time.monotonic();total=0
            while chunk:=response.read(1024*1024):
                dest.write(chunk);total+=len(chunk)
                if time.monotonic()-last>3:log(package['id']+': '+str(total//1048576)+' MB downloaded');last=time.monotonic()
        if not checked(partial,package):raise ValueError('Checksum mismatch for '+package['id'])
        partial.replace(path);return path
    except Exception as error:
        partial.unlink(missing_ok=True)
        if isinstance(error,OSError):
            raise RuntimeError('Could not download '+package['id']+': '+str(error)+'. See details for the full error, then retry.') from error
        raise

def ensure(source,settings,log=print,progress=lambda *_:None):
    """Reuse discovered tools, automatically obtain anything missing locally."""
    source=Path(source);lock=json.loads((source/'distribution/converter/dependencies.lock.json').read_text())
    cache=cache_root();home=cache/'tools'/lock['id'];home.mkdir(parents=True,exist_ok=True)
    needs={
        'sdk':not all((Path(settings.get('devkitpro',''))/name).is_file() for name in ('devkitARM/bin/arm-none-eabi-gcc.exe','libctru/lib/libctru.a','portlibs/3ds/lib/libz.a','tools/bin/3dsxtool.exe')),
        'nebula':not(Path(settings.get('nebula',''))/'Nebula.Core/Nebula.Core.csproj').is_file(),
        **{key:not Path(settings.get(key,'')).is_file() for key in ('dotnet','makerom','fluid','soundfont')}}
    packages=[p for p in lock['packages'] if needs[p['target']]]
    for index,package in enumerate(packages):
        progress(1+index*5/max(1,len(packages)),'Preparing tools: '+package['id'])
        stamp=home/(package['id']+'.ready.json');target=home/package['target']
        fingerprint=package.get('sha256',package.get('sha512'))
        if stamp.is_file():
            try:
                ready=json.loads(stamp.read_text())
                if ready['hash']==fingerprint and ready['files'] and all((target/name).is_file() and (target/name).stat().st_size==size for name,size in ready['files'].items()):continue
            except (ValueError,KeyError,OSError):pass
        def download_log(message):
            log(message);progress(1+index*5/max(1,len(packages)),message)
        path=download(package,cache/'downloads',download_log)
        log('Unpacking '+package['id'])
        # A failed extraction cannot acquire a ready marker; verified archives
        # are retained so Retry does not repeat network transfers.
        written=extract(path,target,package['kind'],package.get('prefix',''))
        stamp.write_text(json.dumps(dict(hash=fingerprint,files={name:(target/name).stat().st_size for name in written})))
    settings=dict(settings)
    def find(folder,pattern):
        paths=sorted((home/folder).rglob(pattern))
        if not paths:raise ValueError('Portable tool missing after setup: '+folder)
        return str(paths[0].resolve())
    if needs['sdk']:settings['devkitpro']=str(home/'sdk')
    if needs['dotnet']:settings['dotnet']=find('dotnet','dotnet.exe')
    if needs['nebula']:settings['nebula']=str(Path(find('nebula','Nebula.Core.csproj')).parent.parent)
    if needs['makerom']:settings['makerom']=find('makerom','makerom.exe')
    if needs['fluid']:settings['fluid']=find('fluid','fluidsynth.exe')
    if needs['soundfont']:settings['soundfont']=find('soundfont','*.sf2')
    return settings
