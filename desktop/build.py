"""Reproducible cross-build with GCC and GNU binutils (x86_64 Linux)."""
import os,re,subprocess as sp
from pathlib import Path
os.chdir(Path(__file__).resolve().parent)
Path("build").mkdir(exist_ok=True)
def run(*a):
    sp.run(a,check=True)
with open('build/assets.h','w') as f:
    for file,var in [('speaker.html','index'),('site.css','css'),('app.js','app'),('engine.js','engine'),('mark.svg','mark'),('forge.js','forge'),('secure.js','secure')]:
        data=Path('phone',file).read_bytes()
        f.write('static const unsigned char asset_'+var+'[]={'+','.join(map(str,data))+'};\n')
if '--assets' in __import__('sys').argv: raise SystemExit
libs={}
for dll,fn in re.findall(r'^API\((\w+),[^,]+,(\w+),',Path('win.h').read_text(),re.M):
    libs.setdefault(dll,[]).append(fn)
def build():
    # Import libraries only. The actual APIs are provided by Windows.
    objects=[]
    for dll,functions in libs.items():
        name='build/'+dll
        Path(name+'.def').write_text('LIBRARY '+dll+'.dll\nEXPORTS\n'+'\n'.join(functions)+'\n')
        Path(name+'.s').write_text(''.join('.globl '+fn+'\n'+fn+': ret\n' for fn in functions))
        run('as','-o',name+'.o',name+'.s')
        run('ld','-mi386pep','--dll','--out-implib',name+'.lib','-o',name+'.stub',name+'.def',name+'.o')
        objects.append(name+'.lib')
    run('gcc','-std=gnu11','-m64','-mabi=ms','-mno-red-zone','-maccumulate-outgoing-args',
        '-fshort-wchar','-ffreestanding','-fpie','-fno-strict-aliasing','-fno-ident','-fno-stack-protector',
        '-fno-asynchronous-unwind-tables','-fno-unwind-tables','-fno-jump-tables','-Os','-Wall',
        '-Werror=implicit-function-declaration','-Werror=frame-larger-than=2500','-c','main.c','-o','build/main.o')
    # The object uses RIP-relative code. Reject absolute data references.
    relocs=sp.check_output(['objdump','-r','build/main.o'],text=True)
    if any(r not in ('R_X86_64_PLT32','R_X86_64_PC32') for r in re.findall('R_X86_64_\\w+',relocs)):
        raise ValueError(relocs)
    run('ld','-mi386pep','-e','entry','--nxcompat','--dynamicbase','--no-insert-timestamp',
        '--subsystem','windows','--stack','2097152,65536','-s','-o','build/SyncCast.exe','build/main.o',*objects)
    print('Built build/SyncCast.exe')
build()
