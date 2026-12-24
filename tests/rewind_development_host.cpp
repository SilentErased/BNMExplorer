#include "../BNMExplorerDEBUG/app/src/main/cpp/explorer/rewind_android_input.hpp"
#include "../BNMExplorerDEBUG/app/src/main/cpp/explorer/rewind_input.hpp"
#include "../BNMExplorerDEBUG/app/src/main/cpp/explorer/rewind_package.hpp"
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstring>
#include <thread>

namespace {
std::atomic<int> preparations{0};
bool missing_path=false;
template<typename T> T tag(int n){return reinterpret_cast<T>(static_cast<intptr_t>(n));}
int id(const void* ptr){return static_cast<int>(reinterpret_cast<intptr_t>(ptr));}
jclass get_class(JNIEnv*,jobject o){return tag<jclass>(id(o));}
jfieldID get_field(JNIEnv*,jclass,const char* name,const char*){
    if (!std::strcmp(name,"sourceDir"))return tag<jfieldID>(1);
    if (!std::strcmp(name,"nativeLibraryDir"))return tag<jfieldID>(2);
    if (!std::strcmp(name,"splitSourceDirs"))return tag<jfieldID>(3);
    return nullptr;
}
jobject object_field(JNIEnv*,jobject,jfieldID field){
    switch(id(field)){case 1:return missing_path?nullptr:tag<jobject>(11);case 2:return tag<jobject>(12);case 3:return nullptr;case 4:return tag<jobject>(13);}
    return nullptr;
}
jmethodID get_method(JNIEnv*,jclass,const char* name,const char*){
    if (!std::strcmp(name,"getCacheDir"))return tag<jmethodID>(5);
    if (!std::strcmp(name,"getAbsolutePath"))return tag<jmethodID>(6);
    return nullptr;
}
jobject call_object(JNIEnv*,jobject,jmethodID method,va_list){
    switch(id(method)){case 1:return tag<jobject>(14);case 2:return tag<jobject>(15);case 3:return tag<jobject>(16);case 5:return tag<jobject>(17);case 6:return tag<jobject>(18);}
    return nullptr;
}
const char* utf(JNIEnv*,jstring value,jboolean*){
    switch(id(value)){case 11:return "/own/base.apk";case 12:return "/own/lib";case 18:return "/own/cache";}
    return nullptr;
}
void release_utf(JNIEnv*,jstring,const char*){}
jint push(JNIEnv*,jint){return JNI_OK;}
jobject pop(JNIEnv*,jobject v){return v;}
void del(JNIEnv*,jobject){}
jboolean exception_check(JNIEnv*){return JNI_FALSE;}
void exception_clear(JNIEnv*){}
}
bool rewind_enabled() noexcept{return true;}
std::shared_ptr<const rewind_input_snapshot> rewind_input_current(){return {};}
std::string bnm_explorer_unity_version(){return "2021.3.21f1";}
bool rewind_register_app_files(const rewind_app_files& files,const std::string& version) noexcept{
    assert(files.packages.size()==1&&files.packages[0]=="/own/base.apk");
    assert(files.native_dir=="/own/lib"&&files.cache_dir=="/own/cache"&&version=="2021.3.21f1");
    ++preparations;
    return true;
}
int main(int argc,char** argv){
    assert(argc==2);
    const std::string mode=argv[1];
    missing_path=mode=="missing";
    JNINativeInterface table{};
    table.GetObjectClass=get_class;
    table.GetFieldID=get_field;
    table.GetObjectField=object_field;
    table.GetMethodID=get_method;
    table.CallObjectMethodV=call_object;
    table.GetStringUTFChars=utf;
    table.ReleaseStringUTFChars=release_utf;
    table.PushLocalFrame=push;
    table.PopLocalFrame=pop;
    table.DeleteLocalRef=del;
    table.ExceptionCheck=exception_check;
    table.ExceptionClear=exception_clear;
    JNIEnv env{&table};
    bnm_rewind_note_application(&env,tag<jobject>(5),tag<jobject>(6),mode=="android"?2:0);
    assert(preparations==0);
    if(mode=="missing"){
        assert(std::string(rewind_auto_input_reason())=="package_path_unavailable");
        assert(std::string(rewind_auto_input_request())=="unavailable"&&preparations==0);
        return 0;
    }
    rewind_auto_input_request();
    for(int i=0;i<100&&std::string(rewind_auto_input_request())!="ready";++i)std::this_thread::sleep_for(std::chrono::milliseconds(10));
    assert(std::string(rewind_auto_input_request())=="ready"&&preparations==1);
}
