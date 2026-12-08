#!/usr/bin/env python3
import argparse, json, hashlib, os, re, shutil, subprocess, sys, tempfile, urllib.request, urllib.parse, zipfile
from pathlib import Path

parser=argparse.ArgumentParser(description='Frontline 1944 imported environment upgrade')
parser.add_argument('--downloads',type=Path,default=Path.home()/'Downloads/Textures')
parser.add_argument('--asset',action='append',default=[],metavar='KEY=PATH',help='Override automatic source selection for a Sketchfab model')
parser.add_argument('--skip-polyhaven',action='store_true')
args=parser.parse_args()
repo=Path.cwd(); bundle=Path(__file__).resolve().parent
for p in ['CMakeLists.txt','src/main.cpp','src/house.cpp','src/props.cpp','include/texture.h','shaders/basic.frag','shaders/shadow.frag']:
    if not (repo/p).is_file():sys.exit('Run from the Frontline-1944 repository root. Missing '+p)
root=repo/'assets/models/world';root.mkdir(parents=True,exist_ok=True)
cache=Path.home()/'.cache/frontline1944/world-upgrade';cache.mkdir(parents=True,exist_ok=True)
local={
 'house_ww2':(['frenchhouseww2','frenchhouseworldwar','b79fc74625354c2c8b693ae3b5645cf0'],'French House WW2 — Thomas Visonà','https://sketchfab.com/3d-models/french-house-ww2-b79fc74625354c2c8b693ae3b5645cf0'),
 'house_old':(['oldfrenchhouse','4209fe28889942c8bbb9a4c0a9ffee20'],'Old French house low poly — Valerij Dančenko','https://sketchfab.com/3d-models/old-french-house-low-poly-4209fe28889942c8bbb9a4c0a9ffee20'),
 'church':(['church','867a847b67364484bf44912e1af190af'],'Church — Tiago Lopes','https://sketchfab.com/3d-models/church-867a847b67364484bf44912e1af190af'),
 'fountain':(['fountain','93aff8db39e84a788723ce5d891120c1'],'Fountain | Low Poly Stone Fountain — Model Wala','https://sketchfab.com/3d-models/fountain-low-poly-stone-fountain-93aff8db39e84a788723ce5d891120c1'),
 'rubble':(['dirtystonespile','893e64e62f414b439672a8770dd2869d'],'Dirty stones pile — matousekfoto','https://sketchfab.com/3d-models/dirty-stones-pile-893e64e62f414b439672a8770dd2869d'),
}
poly={'crate':'wooden_military_crate','barrels':'wooden_barrels_01'}
overrides={}
for item in args.asset:
    key,sep,path=item.partition('=')
    if not sep or key not in local:sys.exit('Invalid --asset '+item)
    overrides[key]=Path(path).expanduser().resolve()

def norm(s):return re.sub('[^a-z0-9]','',s.lower())
def score(p):
    # Prefer the highest explicitly advertised texture resolution, then ready-to-import format.
    s=str(p).lower();m=re.findall(r'(?<!\d)(1|2|4|8)\s*k(?![a-z])',s)
    m += [str(int(x)//1024) for x in re.findall(r'(?<!\d)(1024|2048|4096|8192)(?!\d)',s)]
    res=max(map(int,m),default=0)
    return (res,{'.glb':5,'.gltf':4,'.zip':3,'.fbx':2,'.obj':1,'.blend':0}.get(p.suffix.lower(),-1),p.stat().st_size)

def safe_path(base,rel):
    rel=urllib.parse.unquote(str(rel)).replace('\\','/')
    p=(base/rel).resolve()
    if not p.is_relative_to(base.resolve()):raise ValueError('Unsafe dependency path '+rel)
    return p

def extract_zip(source,dest):
    with zipfile.ZipFile(source) as z:
        if sum(i.file_size for i in z.infolist())>5*1024**3:raise ValueError('Archive expands above 5 GiB')
        for i in z.infolist():
            target=safe_path(dest,i.filename)
            if i.is_dir():target.mkdir(parents=True,exist_ok=True);continue
            target.parent.mkdir(parents=True,exist_ok=True)
            with z.open(i) as f,target.open('wb') as out:shutil.copyfileobj(f,out)

def verify_glb(path):
    with path.open('rb') as f:
        if f.read(4)!=b'glTF':raise ValueError('Not a valid GLB: '+str(path))

def stage_model(source,allowed,stage):
    ext=source.suffix.lower()
    if ext=='.glb':
        verify_glb(source);shutil.copy2(source,stage/'model.glb');return 'model.glb'
    if ext=='.gltf':
        doc=json.loads(source.read_text());ref=Path('source')/source.resolve().relative_to(allowed.resolve())
        dest=stage/ref;dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(source,dest)
        for item in doc.get('buffers',[])+doc.get('images',[]):
            uri=item.get('uri','')
            if not uri or uri.startswith('data:'):continue
            if urllib.parse.urlsplit(uri).scheme:raise ValueError('Remote glTF dependency: '+uri)
            p=(source.parent/urllib.parse.unquote(uri)).resolve()
            if not p.is_relative_to(allowed.resolve()) or not p.is_file():raise ValueError('Missing or unsafe glTF dependency '+uri)
            d=stage/'source'/p.relative_to(allowed.resolve());d.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(p,d)
        return str(ref)
    if ext in ('.fbx','.obj','.blend'):
        # Normalize original-format downloads to GLB using the installed Blender.
        out=stage/'model.glb'
        subprocess.run(['blender','-b','--factory-startup','--python-exit-code','1','--python',str(bundle/'convert_model.py'),'--',str(source),str(out)],check=True)
        verify_glb(out);return 'model.glb'
    raise ValueError('Unsupported model format: '+ext)

def install(key,stage,relative):
    (stage/'model.path').write_text(relative+'\n')
    target=root/key
    if target.exists():
        if (target/'model.path').exists():raise ValueError('Already staged; move old asset aside before replacing '+key)
        raise ValueError('Existing incomplete directory '+str(target))
    shutil.move(str(stage),str(target))
    print('READY',key,'->',relative,flush=True)

files=[]
if args.downloads.is_dir():files=[p for p in args.downloads.rglob('*') if p.is_file() and p.suffix.lower() in ('.glb','.gltf','.zip','.fbx','.obj','.blend')]
else:print('Download folder not found:',args.downloads)
for key,(aliases,label,url) in local.items():
    if (root/key/'model.path').exists():print('Already staged:',key);continue
    candidates=[p for p in files if any(a in norm(str(p.relative_to(args.downloads))) for a in aliases)]
    if key=='house_ww2':candidates=[p for p in candidates if 'oldfrenchhouse' not in norm(str(p))]
    if key in overrides:candidates=[overrides[key]]
    candidates.sort(key=score,reverse=True) if all(p.is_file() for p in candidates) else None
    if not candidates:print('MISSING',key,'— keeping original where applicable');continue
    for candidate in candidates:
        try:
            with tempfile.TemporaryDirectory(dir=cache) as tmp:
                t=Path(tmp);stage=t/'stage';stage.mkdir();source=candidate
                allowed=args.downloads.resolve() if candidate.resolve().is_relative_to(args.downloads.resolve()) else candidate.parent.resolve()
                if candidate.suffix.lower()=='.zip':
                    allowed=t/'archive';allowed.mkdir();extract_zip(candidate,allowed)
                    models=[p for p in allowed.rglob('*') if p.is_file() and p.suffix.lower() in ('.glb','.gltf','.fbx','.obj','.blend')]
                    if not models:raise ValueError('No usable model inside archive')
                    source=max(models,key=score)
                print('SELECTED',key,source,flush=True)
                rel=stage_model(source,allowed,stage);install(key,stage,rel)
            break
        except Exception as exc:print('SKIP',key,candidate.name,':',exc,flush=True)

UA={'User-Agent':'Frontline1944-University-Project/1.0'}
def fetch(url,dest,meta=None):
    dest.parent.mkdir(parents=True,exist_ok=True);temp=dest.with_name(dest.name+'.part')
    with urllib.request.urlopen(urllib.request.Request(url,headers=UA),timeout=180) as r,temp.open('wb') as f:shutil.copyfileobj(r,f)
    if meta and isinstance(meta.get('size'),int) and temp.stat().st_size!=meta['size']:raise ValueError('Download size mismatch: '+dest.name)
    if meta and meta.get('md5'):
        with temp.open('rb') as f: digest=hashlib.file_digest(f,'md5').hexdigest()
        if digest.lower()!=meta['md5'].lower():raise ValueError('Download MD5 mismatch: '+dest.name)
    temp.replace(dest)

if not args.skip_polyhaven:
    for key,slug in poly.items():
        if (root/key/'model.path').exists():print('Already staged:',key);continue
        try:
            url='https://api.polyhaven.com/files/'+slug
            with urllib.request.urlopen(urllib.request.Request(url,headers=UA),timeout=60) as r:meta=json.load(r)
            branch=meta['gltf'];resolution=next(r for r in ('4k','2k','1k') if r in branch)
            entry=branch[resolution]['gltf']
            with tempfile.TemporaryDirectory(dir=cache) as tmp:
                stage=Path(tmp)/'stage';stage.mkdir()
                name=Path(urllib.parse.urlsplit(entry['url']).path).name
                print('DOWNLOADING',slug,resolution,flush=True)
                fetch(entry['url'],stage/name,entry)
                for filename,info in entry.get('include',{}).items():
                    dest=safe_path(stage,filename);print(' ',filename,flush=True);fetch(info['url'],dest,info)
                doc=json.loads((stage/name).read_text())
                for item in doc.get('buffers',[])+doc.get('images',[]):
                    uri=item.get('uri','')
                    if uri and not uri.startswith('data:') and not safe_path(stage,uri).is_file():raise ValueError('Missing downloaded dependency '+uri)
                install(key,stage,name)
        except Exception as exc:print('POLY HAVEN FAILED',slug,':',exc,'— keeping original props',flush=True)

# Preserve attribution. Verify the exact CC BY version on your download receipt before publication.
credits=repo/'ASSET_CREDITS.md';text=credits.read_text() if credits.exists() else ''
marker='\n## Imported world models\n'
if marker not in text:text+=marker
for key,(_,label,url) in local.items():
    if (root/key/'model.path').exists() and url not in text:text+=f'\n- {label}; {url}; CC BY (verify exact license version before publishing). Imported, scaled and rendered with alpha cutout where needed.\n'
for key,slug in poly.items():
    url='https://polyhaven.com/a/'+slug
    if (root/key/'model.path').exists() and url not in text:text+=f'\n- {slug} — Poly Haven; {url}; CC0. Scaled for game placement.\n'
credits.write_text(text)

# Validate every patch before writing any C++ integration files.
main=repo/'src/main.cpp';house=repo/'src/house.cpp';props=repo/'src/props.cpp';cmake=repo/'CMakeLists.txt'
if '#include "world_models.h"' in main.read_text():
    if not all((repo/p).is_file() for p in ['include/world_models.h','src/world_models.cpp']):sys.exit('Partial previous integration; restore source from backup first')
    print('Source integration already exists. Assets will be picked up on next launch.')
else:
    def once(text,old,new):
        if text.count(old)!=1:raise RuntimeError('Expected one marker: '+old)
        return text.replace(old,new,1)
    m=main.read_text();h=house.read_text();p=props.read_text();c=cmake.read_text()
    if 'assimp::assimp' not in c:raise RuntimeError('Task 22 Assimp integration is required first')
    if 'alphaCutout' not in (repo/'shaders/shadow.frag').read_text() or 'discard' not in (repo/'shaders/basic.frag').read_text():raise RuntimeError('Task 22 alpha shaders are required first')
    m=once(m,'#include "scenery.h"','#include "scenery.h"\n#include "world_models.h"')
    m=once(m,'Props props(','WorldModels world;\n\n        Props props(')
    for key in ['church','fountain']:
        for method in ['draw','drawDepth']:
            pattern=rf'\b{key}\.{method}\s*\([^;]*\);'
            m,n=re.subn(pattern,lambda x:f'if (!world.has("{key}")) {x.group()}',m)
            if n!=1:raise RuntimeError('Cannot identify '+key+'.'+method)
    m=once(m,'scenery.draw(shader.ID, materials);','scenery.draw(shader.ID, materials);\n            world.draw(shader.ID);')
    pattern=r'scenery\.drawDepth\s*\([^;]*\);'
    m,n=re.subn(pattern,lambda x:x.group()+'\n        world.drawDepth(shadowShader.ID);',m)
    if n!=1:raise RuntimeError('Cannot identify scenery shadow pass')
    m=once(m,'scenery.destroy();','scenery.destroy();\n        world.destroy();')
    h=once(h,'#include "house.h"','#include "house.h"\n#include "world_models.h"')
    for method in ['draw','drawDepth']:
        h,n=re.subn(r'void\s+House::'+method+r'\s*\([^{}]*\)\s*(?:const\s*)?\{',lambda x:x.group()+'\n    if (importedWorldHas("houses")) return;',h)
        if n!=1:raise RuntimeError('Cannot identify House::'+method)
    p=once(p,'#include "props.h"','#include "props.h"\n#include "world_models.h"')
    for fn,key in [('crate','crate'),('barrel','barrels')]:
        p,n=re.subn(r'(?m)^(\s*)'+fn+r'\s*\(\s*\{',lambda x:x.group(1)+f'if (!importedWorldHas("{key}")) '+fn+'({',p)
        if n==0:raise RuntimeError('Cannot identify procedural '+fn+' placements')
    c=once(c,'src/maple_model.cpp','src/maple_model.cpp\n    src/world_models.cpp')
    backup=Path(tempfile.mkdtemp(prefix='source-backup-',dir=cache))
    for path in [main,house,props,cmake]:
        d=backup/path.relative_to(repo);d.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,d)
    print('Source backup:',backup)
    for path,content in [(main,m),(house,h),(props,p),(cmake,c)]:path.write_text(content)
    shutil.copy2(bundle/'world_models.h',repo/'include/world_models.h');shutil.copy2(bundle/'world_models.cpp',repo/'src/world_models.cpp')
    print('Source integration installed.')
print('\n===== ASSET STATUS =====')
for key in [*local,*poly]:print(key,':','READY' if (root/key/'model.path').exists() else 'MISSING (fallback)')
print('Next: bash run-nvidia.sh')
