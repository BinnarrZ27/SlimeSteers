"""Create a private Windows test package locally. No network or installation."""
from pathlib import Path
import hashlib,re,zipfile
root=Path(__file__).resolve().parents[1]
def read(name):return (root/name).read_bytes()
def sha(data):return hashlib.sha256(data).hexdigest()
version=re.search(r'Slime Steers (\d+\.\d+\.\d+)',read('Install.cmd').decode()).group(1)
files={}
for n in ['Install.cmd','START-HERE.txt','LICENSE','CHANGELOG.md','payload/Slime Steers.exe','payload/SlimeSteers.asi','payload/SlimeSteers.ini','docs/RIGHTS.md','release/v'+version+'.md']:
    files[n]=read(n)
for n in ['payload/Slime Steers.exe','payload/SlimeSteers.asi']:
    if version.encode('utf-16le') not in files[n]:raise ValueError('Rebuild first: '+n)
files["Developer/README.txt"]=b"Run python build.py here with ziglang 0.14.1. See docs/BUILD.md for tests. For packaging use the full repository tree.\n"
for n in ['build.py','test.sh','preview.py','mark.png','docs/BUILD.md']:
    files["Developer/"+n]=read(n)
for p in sorted((root/'source').rglob('*')):
    if p.is_file():
        if p.is_symlink() or p.suffix.lower() not in {'.h','.c','.rc','.ico','.png','.bgra','.bmp','.txt'}:raise ValueError(p)
        files['Developer/'+p.relative_to(root).as_posix()]=p.read_bytes()
for n in ['Install.cmd','START-HERE.txt','payload/SlimeSteers.ini']:
    files[n]=files[n].replace(b'\r\n',b'\n').replace(b'\n',b'\r\n')
files['SHA256SUMS.txt']=''.join(sha(d)+'  '+n+'\n' for n,d in sorted(files.items())).encode()
dest=root/'dist'
dest.mkdir(exist_ok=True)
path=dest/f'Slime-Steers-v{version}-win64.zip'
with zipfile.ZipFile(path,'w') as z:
    for n,d in sorted(files.items()):
        z.writestr(zipfile.ZipInfo(n),d,zipfile.ZIP_DEFLATED,compresslevel=9)
with zipfile.ZipFile(path) as z:
    for n,d in files.items():
        if z.read(n)!=d:raise ValueError(n)
line=sha(path.read_bytes())+'  '+path.name+'\n'
path.with_suffix('.zip.sha256').write_bytes(line.encode())
print(line)
