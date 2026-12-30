from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

cpp = Path(__file__).resolve().parents[1] / 'BNMExplorerDEBUG/app/src/main/cpp'
source = (cpp / 'explorer/bridge.hpp').read_text()
catalog = source[source.index('static nlohmann::json bridge_catalog'):source.index('static nlohmann::json bridge_complete')]
fixture = r'''
#include "json.hpp"
#include <cassert>
#include <mutex>
#include <unordered_map>
struct klass_info {
    std::string name;
    bool IsValid() { return true; }
    klass_info* GetClass() { return this; }
};
struct Il2CppImage {
    std::string name;
    std::vector<klass_info> classes;
};
bool ready = true;
struct il2cpp_thread_scope {};
namespace BNM {
bool CurrentIl2CppThread() { return ready; }
struct Image {
    Il2CppImage* image;
    auto GetInfo() { return image; }
    auto& GetClasses(bool) { return image->classes; }
    static std::vector<Image> GetImages();
};
std::vector<Image> images;
std::vector<Image> Image::GetImages() { return images; }
}
bool is_readable_bytes(const void* ptr, size_t) { return ptr; }
bool class_metadata_readable(const void* ptr) { return ptr; }
auto reflect_ns(klass_info*) { return std::string("Game"); }
auto reflect_safe_string(std::string name) { return name; }
auto assembly_file_name(std::string name) { return name.empty() || name.ends_with(".dll") ? name : name + ".dll"; }
auto reflect_lower(std::string name) {
    for(auto& c : name) c = std::tolower(static_cast<unsigned char>(c));
    return name;
}
bool reflect_contains(std::string name, std::string needle) { return reflect_lower(name).find(needle) != std::string::npos; }
''' + catalog + r'''
int main() {
    std::vector<Il2CppImage> data(241);
    BNM::images.push_back({nullptr});
    for(size_t i=0;i<data.size();++i) {
        data[i].name = "Module" + std::to_string(i) + ".dll";
        BNM::images.push_back({&data[i]});
    }
    data[0].name = "mscorlib.dll";
    for(int i=0;i<4200;++i) data[0].classes.push_back({"Type" + std::to_string(i)});
    data[220].name = "Assembly-CSharp.dll";
    data[220].classes = {{"Player"}};
    data[240].classes = {{"Late"}};
    ready = false;
    assert(bridge_catalog("assembly","","",200,0).contains("error"));
    ready = true;
    auto page = bridge_catalog("assembly","","",200,0);
    assert(page["items"].size()==200 && page["items"][0]["label"]=="Assembly-CSharp.dll");
    assert(page["next_cursor"]=="200" && page["has_more"]==true);
    page = bridge_catalog("assembly","","",200,200);
    assert(page["items"].size()==41 && page["has_more"]==false);
    assert(page["items"].back()["label"]=="Module240.dll");
    page = bridge_catalog("class","","",1,0);
    assert(page["items"][0]["label"]=="Game.Player" && page["has_more"]==true);
    page = bridge_catalog("class","late","",200,0);
    assert(page["items"].empty() && page["next_cursor"]=="4096");
    page = bridge_catalog("class","late","",200,4096);
    assert(page["items"].size()==1 && page["items"][0]["assembly"]=="Module240.dll");
    page = bridge_catalog("class","","Module240",200,0);
    assert(page["items"].size()==1 && page["items"][0]["label"]=="Game.Late");
    page = bridge_catalog("class","type","mscorlib.dll",200,200);
    assert(page["items"][0]["label"]=="Game.Type200" && page["next_cursor"]=="400");
}
'''
with TemporaryDirectory() as temp:
    binary = Path(temp) / 'catalog'
    run(['g++', '-std=c++20', '-I', cpp / 'Include', '-I', cpp / 'explorer', '-x', 'c++', '-', '-o', binary], input=fixture, text=True, check=True)
    run([binary], check=True)
print('Catalog passed with 241 assemblies and 4202 classes')
