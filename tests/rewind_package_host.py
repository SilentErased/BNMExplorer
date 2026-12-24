from pathlib import Path
import subprocess
import tempfile
import zipfile
import struct

root=Path(__file__).resolve().parents[1]
cpp=root/'BNMExplorerDEBUG/app/src/main/cpp/explorer'
binary_name='lib/arm64-v8a/libil2cpp.so'
metadata_name='assets/bin/Data/Managed/Metadata/global-metadata.dat'
binary=bytearray(131072)
binary[:6]=b'\x7fELF\x02\x01'
binary[18]=183
binary[-1]=0x6a
metadata=bytearray(80000)
metadata[:4]=b'\xaf\x1b\xb1\xfa'
metadata[-1]=0x7b
with tempfile.TemporaryDirectory() as tmp:
    temp=Path(tmp)
    code=temp/'test.cpp'
    code.write_text(r'''
#include "rewind_package.hpp"
#include "rewind_input.hpp"
#include <cassert>
#include <filesystem>
#include <string>
int main(int argc,char** argv){
    assert(argc>=5);
    rewind_app_files files;
    files.cache_dir=argv[1];
    files.native_dir=argv[2];
    const bool expected=std::string(argv[3])=="ok";
    for(int i=4;i<argc;++i)files.packages.emplace_back(argv[i]);
    const bool ok=rewind_register_app_files(files,"2021.3.21f1");
    assert(ok==expected);
    auto snapshot=rewind_input_current();
    assert(bool(snapshot)==expected);
    if(snapshot){
        assert(snapshot->version=="2021.3.21f1");
        assert(snapshot->binary->size==131072);
        assert(snapshot->metadata->size==80000);
        char b=0,m=0;
        assert(snapshot->binary->read(131071,&b,1)&&b==0x6a);
        assert(snapshot->metadata->read(79999,&m,1)&&m==0x7b);
    }
    assert(std::filesystem::is_empty(files.cache_dir));
}
''')
    exe=temp/'test'
    subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror','-pthread','-I',str(cpp),str(code),str(cpp/'rewind_package.cpp'),str(cpp/'rewind_input.cpp'),'-lz','-o',str(exe)],check=True)
    cache=temp/'cache';cache.mkdir()
    native=temp/'native';native.mkdir()
    (native/'libil2cpp.so').write_bytes(binary)
    def apk(name,entries,method):
        path=temp/name
        with zipfile.ZipFile(path,'w',compression=method) as z:
            for n,data in entries: z.writestr(n,data)
        return path
    def run(expected,*paths,native_dir=''):
        subprocess.run([str(exe),str(cache),str(native_dir),expected,*map(str,paths)],check=True)
    base=apk('base.apk',[(metadata_name,metadata)],zipfile.ZIP_DEFLATED)
    split=apk('split.apk',[(binary_name,binary)],zipfile.ZIP_STORED)
    full=apk('full.apk',[(metadata_name,metadata),(binary_name,binary)],zipfile.ZIP_DEFLATED)
    run('ok',base,split)
    run('ok',full)
    run('ok',base,native_dir=native)
    run('bad',base)
    run('bad',base,split,full)
    wrong=apk('wrong.apk',[(metadata_name,metadata),('wrong/libil2cpp.so',binary)],zipfile.ZIP_STORED)
    run('bad',wrong)
    damaged=temp/'bad_crc.apk'
    data=bytearray(split.read_bytes())
    name_size,extra_size=struct.unpack_from('<HH',data,26)
    data[30+name_size+extra_size+100]^=1
    damaged.write_bytes(data)
    run('bad',base,damaged)
    trunc=temp/'trunc.apk';trunc.write_bytes(full.read_bytes()[:-2]);run('bad',trunc)
print('Installed package standard stored/deflated entries, split and extracted fallback, CRC, duplicate and cleanup checks passed')
