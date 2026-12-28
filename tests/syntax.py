# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                      ./syntax.py
#     Check Unity headers with host JNI declarations

from pathlib import Path
import re,subprocess,tempfile,sys
root=Path(__file__).resolve().parents[1]
src=root/'BNMExplorerDEBUG/app/src/main/cpp'
variants=re.findall(r'^bnm_variant[(](\w+),(\d+),(\d+),',(src/'Include/autodetect/unity_variants.inc').read_text(encoding='utf8'),re.M)
assert variants
includes=['Include','lua','explorer','extern/audio','extern/Dobby/include']
includes.extend('extern/BNM-Android/'+name for name in ['include','external/include','external','external/utf8','src/private'])
with tempfile.TemporaryDirectory() as work:
    stub=Path(work)
    (stub/'android').mkdir()
    (stub/'jni.h').write_text("""#pragma once
#define JNIEXPORT
#define JNICALL
#define JNI_VERSION_1_6 6
#define JNI_OK 0
#define JNI_ERR -1
typedef int jint;
typedef void* JNIEnv;
typedef void* jobject;
struct JavaVM{int GetEnv(void**,int);};
""")
    (stub/'android/log.h').write_text("""#pragma once
enum android_LogPriority {ANDROID_LOG_DEBUG,ANDROID_LOG_INFO,ANDROID_LOG_WARN,ANDROID_LOG_ERROR,ANDROID_LOG_VERBOSE,ANDROID_LOG_FATAL};
int __android_log_print(int,const char*,const char*,...);
int __android_log_vprint(int,const char*,const char*,...);
""")
    for name,version,patch in variants:
        if len(sys.argv)>1 and name not in sys.argv[1:]: continue
        print(name,flush=True)
        cmd=['g++','-w','-std=c++20','-fsyntax-only','-I'+work,*['-I'+i for i in includes],'-DUNITY_VER='+version,'-DUNITY_PATCH_VER='+patch,'-DBNM_TAG="BNMExplorer"','-DBNM_APP_NAMESPACE=BNMExplorer_test','-DBNM=BNM_test','-D__aarch64__','native-lib.cpp']
        subprocess.run(cmd,cwd=src,check=True)
