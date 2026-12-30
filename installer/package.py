"""Build the verified zip and append it to the setup program. Only use a clean staging tree."""
import hashlib, struct, shutil, sys, zipfile
from pathlib import Path

root, bootstrap, out = map(Path, sys.argv[1:])
out.mkdir(exist_ok=True, parents=True)
versions = root / 'UserData/horizon/official/versions'
bundled = [d for d in versions.glob('nightly-*') if d.is_dir()]
if not bundled:
    raise ValueError('No bundled Horizon clients')
for folder in bundled:
    for name in ('horizon-client.exe', 'horizon-prepare.exe', 'research-lock.json'):
        required = folder / name
        if not required.is_file() or required.stat().st_size == 0:
            raise ValueError(f'Incomplete Horizon install: {required.relative_to(root)}')
files = sorted(p for p in root.rglob('*') if p.is_file() and not p.name.endswith('.exe.lock'))
for path in files:
    rel = path.relative_to(root)
    if path.is_symlink() or path.suffix.lower() in {'.log','.dmp','.bak'} or path.name.lower() in {
        'accounts.json','freesmlauncher.cfg','options.txt','servers.dat','launcher_accounts.json','settings.json'}:
        raise ValueError(f'Unexpected file {rel}')
    if rel.parts[0] == 'UserData':
        if len(rel.parts)==2 and path.name.endswith('_nomigrate.txt'): continue
        if rel.parts[1]=='instances' and len(rel.parts)==4 and path.name in {'instance.cfg','mmc-pack.json'}: continue
        if rel.parts[1]=='translations' and path.name in {'mmc_ru.qm','index_v2.json'}: continue
        if rel.parts[1:4]==('horizon','official','versions'): continue
        raise ValueError(f'Unexpected user file {rel}')
name = 'Freesm-Horizon-MD3-x64'
archive = out / (name+'.zip')
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED,compresslevel=2) as z:
    for path in files:
        z.write(path, 'HorizonPreview/' + path.relative_to(root).as_posix())
with zipfile.ZipFile(archive) as z:
    failed=z.testzip()
    if failed: raise ValueError(failed)
    print(len(z.infolist()),'files',archive.stat().st_size,flush=True)
setup = out / (name+'-Setup.exe')
def digest(path):
    h=hashlib.sha256()
    with path.open('rb') as f:
        for chunk in iter(lambda:f.read(1024**2),b''): h.update(chunk)
    return h.digest()
checksum=digest(archive)
with setup.open('wb') as dest,bootstrap.open('rb') as app,archive.open('rb') as payload:
    shutil.copyfileobj(app,dest)
    shutil.copyfileobj(payload,dest)
    dest.write(struct.pack('<Q32s8s',archive.stat().st_size,checksum,b'FHZSET01'))
(out/'MD3-SHA256.txt').write_text(''.join(f'{digest(f).hex()}  {f.name}\n' for f in [setup,archive]), encoding='ascii')
