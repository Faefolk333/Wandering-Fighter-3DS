"""Explicit source-only export; never hide an existing private game build in a tool."""
from pathlib import Path
import hashlib,json,shutil

GENERATED_C={'wf_shared_masks.c','wf_shared_rules.c','wf_shared_expressions.c'}
GENERATED_H={'assets.h','combat_rules.h','enemy_hit_rules.h','gold_rules.h',
    'gold_solid_rules.h','movement_rules.h','player_hurt_rules.h',
    'wf_shared_masks.h','wf_shared_rules.h','wf_shared_expressions.h',
    'stage_batch_exits.h','stage_batch_profiles.h','stage_batch_shapes.h'}
ROOT_PY=('prepare_preview.py','prepare_demo.py','decode_images.py')

def sha(path):
    with Path(path).open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()

def source_files(root):
    root=Path(root)
    for path in sorted((root/'native/source').iterdir()):
        if path.suffix not in('.c','.h')or path.name in GENERATED_C|GENERATED_H or path.name.endswith('_data.h'):continue
        yield path
    for path in sorted((root/'runtime').glob('*.py')):
        # Tests may carry source-specific expected fixtures. Ship production
        # converters/reference interpreters only, not old outputs or reports.
        if path.name.startswith(('check_','verify_','audit_','inspect_','trace_','run_native_','prepare_ending_oracles','prepare_between_oracles','prepare_options_oracles','prepare_frontend_oracles')):continue
        yield path
    for name in ROOT_PY:yield root/name
    for name in ('native/Makefile','extractor/Program.cs','extractor/Extractor.csproj'):
        yield root/name
    for name in ('area4a_trace.c','area4a_render_trace.c'):
        yield root/'native/tests'/name
    yield root/'runtime/verify_native_3dsx.py'
    # These are our source tools, not cached binary music or fonts.
    for path in sorted((root/'distribution/converter').glob('*.py')):yield path
    yield root/'distribution/converter/dependencies.lock.json'
    yield root/'distribution/personal.rsf'
    yield root/'distribution/requirements.txt'
    yield root/'distribution/build_converter.py'
    # Explicit owner-supplied HOME Menu branding, not a playable asset bank.
    for name in ('banner.bnr','icon.smdh','icon.png'):
        yield root/'distribution/artwork-image'/name

def export(root,destination):
    root=Path(root).resolve();destination=Path(destination).resolve()
    if destination.exists():raise ValueError('Choose a new, empty source-export directory')
    paths=list(source_files(root))
    if not paths or any(not p.is_file()or p.is_symlink()for p in paths):raise ValueError('Missing or symlinked source input')
    destination.mkdir(parents=True)
    records=[]
    for path in paths:
        name=path.relative_to(root).as_posix();out=destination/name;out.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,out)
        records.append(dict(path=name,bytes=out.stat().st_size,sha256=sha(out)))
    (destination/'source-manifest.json').write_text(json.dumps(dict(schema=1,no_playable_game_data=True,branding_exceptions=['distribution/artwork-image/'+name for name in ('banner.bnr','icon.smdh','icon.png')],files=records),indent=2)+'\n',encoding='utf-8')
    return records

def audit(root):
    root=Path(root);manifest=json.loads((root/'source-manifest.json').read_text(encoding='utf-8'))
    expected={r['path']:r for r in manifest['files']};actual={p.relative_to(root).as_posix()for p in root.rglob('*')if p.is_file()}
    if actual!=set(expected)|{'source-manifest.json'}:raise ValueError('Unexpected/missing source-export file')
    for name,r in expected.items():
        path=root/name
        if path.is_symlink()or path.stat().st_size!=r['bytes']or sha(path)!=r['sha256']:raise ValueError('Source export changed: '+name)
        if any(part in ('extracted','romfs','vendor','bin','obj','__pycache__')for part in Path(name).parts):raise ValueError('Private/dependency directory in export')
        if path.suffix.lower()in('.exe','.dll','.cia','.3dsx','.elf','.o','.wfa','.wfm','.wav','.mid','.bin','.sf2','.blend'):raise ValueError('Binary game/dependency data in source export')
        if path.name in GENERATED_C|GENERATED_H or path.name.endswith('_data.h'):raise ValueError('Generated game tables in source export')
    return len(expected)
