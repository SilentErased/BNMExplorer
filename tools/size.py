# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                       ./size.py
#         Check checkout and release file sizes

import argparse,math,os,subprocess,zipfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser()
parser.add_argument('--max_size_mb',type=float,default=44)
parser.add_argument('--library',type=Path)
parser.add_argument('--output',type=Path)
parser.add_argument('--source',type=Path)
args=parser.parse_args()
if not math.isfinite(args.max_size_mb) or args.max_size_mb<=0:
    parser.error('Choose a positive size limit')
limit=int(args.max_size_mb*1000000)
def check(name,size):
    print(f'{size:12,d}  {name}')
    if size>=limit:
        raise SystemExit(f'{name} must be below {limit} bytes')
manifest=root/'tools/source-files.txt'
if (root/'.git').exists():
    tracked=subprocess.check_output(['git','ls-files','-z'],cwd=root)
    files=[root/p.decode() for p in tracked.split(b'\0') if p]
elif manifest.is_file():
    files=[manifest]
    for name in manifest.read_text(encoding='utf8').splitlines():
        path=root/name
        if not path.resolve().is_relative_to(root) or not path.is_file():
            raise SystemExit(f'Missing or invalid source file {name}. Extract the source ZIP into a new folder.')
        files.append(path)
    print('Using the source ZIP inventory. Local extras are excluded.')
else:
    files=[]
    ignored={'dist','.cxx','.gradle','.idea','__pycache__','.externalNativeBuild','build','CMakeFiles'}
    for folder,dirs,names in os.walk(root):
        dirs[:]=[d for d in dirs if d not in ignored and not d.startswith('cmake-build-')]
        files.extend(Path(folder)/name for name in names if name!='local.properties')
print('       bytes  item')
sizes=[(p.stat().st_size,p.relative_to(root).as_posix()) for p in files]
total=sum(size for size,name in sizes)
if total>=limit:
    print('Largest counted files')
    for size,name in sorted(sizes,reverse=True)[:12]:
        print(f'{size:12,d}  {name}')
check('checkout',total)
def package(dest,items):
    dest.parent.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(dest,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as archive:
        for path,name in items:
            archive.write(path,name)
        if args.source and dest==args.source:
            inventory=''.join(name+'\n' for _,name in items)
            check('unpacked source',sum(p.stat().st_size for p,_ in items)+len(inventory.encode()))
            archive.writestr('tools/source-files.txt',inventory)
    check(dest.name,dest.stat().st_size)
    with zipfile.ZipFile(dest) as archive:
        if archive.testzip() is not None: raise SystemExit('Damaged archive')
        for entry in archive.infolist():
            if entry.filename.startswith('notes/'): raise SystemExit('Unexpected notes')
            if len(items)<8: check(entry.filename,entry.file_size)
if args.source:
    package(args.source,[(p,p.relative_to(root).as_posix()) for p in files if p!=manifest and p.relative_to(root).parts[0]!='notes'])
if args.library:
    if not args.output: parser.error('Set --output to a package path')
    check('stripped library',args.library.stat().st_size)
    package(args.output,[(args.library,'arm64-v8a/libBNMExplorer.so'),(root/'LICENSE','LICENSE')])
