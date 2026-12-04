from pathlib import Path
import argparse
import hashlib
import json
import re
import shutil
import sys
from tempfile import TemporaryDirectory

sys.dont_write_bytecode=True
from blm_pack import REFERENCE_MAGIC, mesh_rows, pack_blm, source_item_rows


def sha256(path):
    digest=hashlib.sha256()
    with path.open('rb') as file:
        for block in iter(lambda: file.read(1024*1024),b''):
            digest.update(block)
    return digest.hexdigest()

parser=argparse.ArgumentParser()
parser.add_argument('--source',type=Path,required=True)
parser.add_argument('--output',type=Path,required=True)
args=parser.parse_args()
source=args.source.resolve()
output=args.output.resolve()
if source==output or source in output.parents and '902temp' not in output.parts:
    raise SystemExit('Package output must be outside the source tree')
manifest_file=output/'resources.json'
previous=json.loads(manifest_file.read_bytes()) if manifest_file.exists() else {}
managed={entry['path']:entry for entry in previous.get('files',[])}
allowed={'.json','.blm','.png','.ico','.ttf','.otf'}
buildings=source/'src/systems/world/model/buildings'
def released_mesh(path):
    if path.parent.name=='manors':
        return (buildings/path.stem.split('_')[0]/path.stem/'manor/models.inc').is_file()
    header=buildings/(path.stem+'.inc')
    if path.stem.endswith(('_buildings','_sites')) and header.is_file():
        return bool(re.search(r'^#include "(?:house|tent|temple|flag)/',header.read_text(encoding='utf-8'),re.M))
    return True

paths=list((source/'content').rglob('*'))
paths+=list((source/'src/systems/world/model').rglob('*.png'))
example=source/'userdata/mods/l10n/ja'
example_paths={example/name: f'content/locales/ja/{name}' for name in
               ('manifest.json','ui.json','names/flags.json','names/people.json')}
paths.extend(example_paths)
records=[]
seen=set()
reference_items=None
reference_dependency=None
for path in sorted(paths):
    suffix=path.suffix.lower()
    if not path.is_file() or suffix not in allowed:
        continue
    logical=example_paths.get(path, path.relative_to(source).as_posix())
    if logical.startswith('content/data/world/') and suffix=='.blm' and not released_mesh(path):
        continue
    if logical.casefold() in seen:
        raise SystemExit('Case-colliding asset: '+logical)
    seen.add(logical.casefold())
    digest=sha256(path)
    target=output/logical
    target.parent.mkdir(parents=True,exist_ok=True)
    actual=sha256(target) if target.is_file() else None
    record={'path':logical}
    if suffix=='.blm':
        rows=mesh_rows(path,source)
        with path.open('rb') as stream:
            uses_references=stream.read(4) in REFERENCE_MAGIC
        if uses_references and reference_items is None:
            reference_items=source_item_rows(source)
            item_pool=source/'content/data/world/building_items.blm'
            with item_pool.open('rb') as stream:
                if stream.read(4) not in (b'BVP1',b'BLM1',b'BLZ1'):
                    raise ValueError(f'{item_pool}: reference source must contain plain item meshes')
            reference_dependency=sha256(item_pool)
            reference_dependency=hashlib.sha256(repr((reference_dependency,sorted(reference_items.items()))).encode()).hexdigest()
        stamp=('building-mesh-pool-v1',digest,rows)
        if uses_references:
            stamp+=('building-reference-v1',reference_dependency)
        packer,pack_args=pack_blm,(rows,reference_items if uses_references else None)
        fingerprint=hashlib.sha256(repr(stamp).encode()).hexdigest()
        old=managed.get(logical,{})
        if actual is None or old.get('sourceFingerprint')!=fingerprint or old.get('sha256')!=actual:
            with TemporaryDirectory(dir=output.parent) as staging:
                staged=Path(staging)/path.name
                packer(path,staged,*pack_args)
                staged.replace(target)
            actual=sha256(target)
        record['sourceFingerprint']=fingerprint
    else:
        if actual!=digest:
            shutil.copyfile(path,target)
        actual=digest
    record.update(bytes=target.stat().st_size,sha256=actual)
    records.append(record)
output.mkdir(parents=True,exist_ok=True)
manifest={'version':1,'builtInLocales':['hans','hant','en'],'files':records}
payload=json.dumps(manifest,ensure_ascii=False,indent=2)+'\n'
expected={entry['path'] for entry in records}|{'resources.json'}
stale=[]
retired=[]
for item in output.rglob('*'):
    logical=item.relative_to(output).as_posix()
    if not item.is_file() or logical in expected:
        continue
    if item.resolve().is_relative_to(output) and logical in managed and sha256(item)==managed[logical]['sha256']:
        retired.append(item)
    else:
        stale.append(logical)
if stale:
    raise SystemExit('Stale package files; use a fresh output directory: '+', '.join(stale[:10]))
for item in retired:
    item.unlink()
manifest_file.write_text(payload,encoding='utf-8')
print(f'Resources: {len(records)} files, {sum(r["bytes"] for r in records)} bytes')
