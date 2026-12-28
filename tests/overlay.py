# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                      ./overlay.py
#         Check Signal HTTP and camera controls

from pathlib import Path
import tempfile,subprocess,re
root=Path(__file__).resolve().parents[1]
src=root/'BNMExplorerDEBUG/app/src/main/cpp'
folder=src/'explorer'
api=(folder/'workspace_api.hpp').read_text()
ui=(folder/'explorer_html.cpp').read_text()
web=(folder/'lua_web.hpp').read_text()
example=(root/'docs/examples/signal_imgui.lua').read_text()
for page in ('12'.join(re.findall(r'R"HTML\((.*?)\)HTML"',ui,re.S)),web,example):
    js=page.split('<script>',1)[1].split('</script>',1)[0]
    subprocess.run(['node','--check'],input=js.encode(),check=True)
code=r'''
#include <cassert>
#include <filesystem>
#include <deque>
#include <lua.h>
#include <lualib.h>
#include <lauxlib.h>
#include <httplib.h>
#include <json.hpp>
std::string g_rt_log_path;
#include "workspace.hpp"
#include "signal_capture.hpp"
namespace signal_capture {
bool enabled(){return false;}
bool wait_next(uint64_t id,encoded_packet& packet,int){
  packet.id=1;packet.codec="test";packet.keyframe=true;
  packet.data=std::make_shared<std::vector<uint8_t>>(std::initializer_list<uint8_t>{'x','y','z'});
  return id==0;
}
}
#include "lua_web.hpp"
#include "scene_tools.hpp"
#include "signal_follow.hpp"
using namespace BNMExplorerVariant;
static int run_count=0;
static std::string execute_lua_workspace(const std::string& path,bool main_thread){++run_count;return path+(main_thread?":main":":worker");}
'''+api[api.index('inline void ws_reply('):api.index('inline void ws_reply_import')]+r'''
int main(){
    lua_State* L=luaL_newstate();luaL_openlibs(L);
    assert(!luaL_loadstring(L,signal_follow_lua));
    lua_setglobal(L,"initialize_camera");
    if(luaL_dofile(L,"camera_mock.lua")){fprintf(stderr,"%s\n",lua_tostring(L,-1));return 2;}
    assert(!luaL_dostring(L,scene_tools_lua));
    register_lua_web(L);
    for(int i=0;i<3;i++){
        assert(!luaL_dostring(L,"assert(not pcall(web.start,4192));assert(web.start(24194,'<button>Test</button>',false,true)==web.url());web.publish('ready')"));
        std::string url=web_current->data->url;
        std::string path=url.substr(url.find('/',8));
        httplib::Client c("127.0.0.1",24194);
        assert(c.Get("/")->status==404);
        auto redirect=c.Get(path.substr(0,path.size()-1));
        assert(redirect && redirect->status==308 && redirect->get_header_value("Location")==path);
        assert(c.Get("/wrong-token")->status==404);
        assert(c.Get(path)->body.find("<button>Test</button>")!=std::string::npos);
        assert(c.Get(path+"state")->body=="ready");
        auto data=c.Get(path+"stream")->body;
        assert(data.size()==47 && data.substr(0,4)=="SGN1" && data.substr(40)=="testxyz");
        assert(c.Post(path+"event","click","text/plain")->status==204);
        assert(!luaL_dostring(L,"assert(web.poll()=='click');assert(web.poll()==nil);web.stop();assert(web.url()==nil)"));
    }
    assert(!luaL_dostring(L,"web.start(24194,'<!doctype html><html><head><title>Standalone</title></head><body>Hi</body></html>');web.asset('css/page.css','body{}','text/css')"));
    assert(!web_attached.load());
    auto url=web_current->data->url;
    auto path=url.substr(url.find('/',8));
    httplib::Client lan("127.0.0.1",24194);
    httplib::Client network(url.substr(7,url.find(':',7)-7),24194);
    auto remote=network.Get(path);
    assert(remote && remote->status==200);
    auto page=lan.Get(path);
    assert(page && page->body.find("Standalone")!=std::string::npos && page->body.find("signal_video_loop")==std::string::npos);
    assert(page->body.find("window.web=")!=std::string::npos);
    assert(lan.Get(path+"stream")->status==404);
    assert(lan.Get(path+"css/page.css")->body=="body{}");
    assert(lan.Get(path+"main.lua")->status==404);
    assert(!luaL_dostring(L,"web.stop()"));
    assert(!luaL_dostring(L,"function every(delay,fn) counter_tick=fn return 1 end"));
    assert(!luaL_dofile(L,"web_lan.lua"));
    auto counter=web_current->data->url;
    auto counter_path=counter.substr(counter.find('/',8));
    httplib::Client pc("127.0.0.1",4194);
    assert(pc.Get(counter_path+"style.css")->status==200);
    assert(pc.Post(counter_path+"event","plus","text/plain")->status==204);
    assert(!luaL_dostring(L,"counter_tick()"));
    assert(pc.Get(counter_path+"state")->body=="1");
    assert(!luaL_dostring(L,"web.stop()"));
    assert(!luaL_dostring(L,R"lua(
        local head={bounds={center={x=10,y=3,z=20}}}
        local body={bounds={center={x=10,y=1,z=20}}}
        player={value=1.1,headCollider=head,bodyCollider=body,get_field=function(self,name) if name=='jumpMultiplier' then return self.value end return self[name] end,set_field=function(self,name,value) assert(name=='jumpMultiplier') self.value=value end}
        local camera={transform={eulerAngles={y=0}}}
        function find_class(name)
            if name=='UnityEngine.Camera' then return {main=camera,is_valid=function() return true end} end
            assert(name=='GorillaLocomotion.Player')
            return {_instance=player,is_valid=function() return true end}
        end
        signal={set_codec=function(c) assert(c=='h264') end,select_camera=function(c) assert(c==camera) end,start_camera=function(w,h,f,b) assert(w==640 and h==360 and f==30 and b==3000000) end,set_view_transform=function(x,y,z,yaw,pitch) view={x,y,z,yaw,pitch} return true end,reset_view=function() view=nil end,stop_camera=function() end}
        json={encode=function(v) return v.status..':'..tostring(v.jump) end}
        function every(_,fn) overlay_tick=fn return 4 end
        function cancel(id) assert(id==4) overlay_tick=nil end
    )lua"));
    if(luaL_dofile(L,"signal_imgui.lua")){fprintf(stderr,"%s\n",lua_tostring(L,-1));return 3;}
    auto overlay_url=web_current->data->url;
    auto overlay_path=overlay_url.substr(overlay_url.find('/',8));
    assert(pc.Get(overlay_path)->body.find("imgui-win")!=std::string::npos);
    auto event=[&](const char* command){
        assert(pc.Post(overlay_path+"event",command,"text/plain")->status==204);
        assert(!luaL_dostring(L,"overlay_tick()"));
        return pc.Get(overlay_path+"state")->body;
    };
    assert(event("read")=="Third person: tracking local player:1.1");
    assert(!luaL_dostring(L,"assert(view[3]>20 and view[4]==180);local a,b=math.rad(view[4]),math.rad(view[5]);assert(math.abs(view[1]+3.2*math.sin(a)*math.cos(b)-10)<1e-6 and math.abs(view[2]-3.2*math.sin(b)-2)<1e-6 and math.abs(view[3]+3.2*math.cos(a)*math.cos(b)-20)<1e-6)"));
    assert(event("view:180:12:3.2:0:1")=="Third person: tracking local player:1.1");
    assert(!luaL_dostring(L,"assert(view[3]<20)"));
    assert(event("jump:1.5")=="Jump multiplier applied:1.5");
    assert(event("jump:9").find("Invalid jump multiplier")!=std::string::npos);
    assert(event("restore")=="Original jump restored:1.1");
    assert(!luaL_dostring(L,"web.stop();overlay_tick();assert(overlay_tick==nil)"));
    lua_close(L);
    g_ws_base=".";
    std::filesystem::create_directories("workspace");
    httplib::Server svr;
'''+api[api.index('    svr.Post("/api/ws/file"'):api.index('    svr.Post("/api/ws/upload"')]+api[api.index('    svr.Post("/api/ws/run"'):api.index('\n}',api.index('    svr.Post("/api/ws/run"'))]+r'''
    int port=svr.bind_to_any_port("127.0.0.1");
    assert(port>0);
    std::thread run([&]{svr.listen_after_bind();});
    svr.wait_until_ready();
    httplib::Client c("127.0.0.1",port);
    assert(c.Post("/api/ws/run","{","application/json")->status==400);
    assert(c.Post("/api/ws/run",R"({"path":4})","application/json")->status==400);
    assert(c.Post("/api/ws/run",R"({"main":4})","application/json")->status==400);
    assert(run_count==0);
    assert(c.Post("/api/ws/run",R"({"path":"a.lua","main":false})","application/json")->body.find("a.lua:worker")!=std::string::npos);
    assert(run_count==1);
    assert(ws_write_file("keep.lua","keep"));
    assert(c.Post("/api/ws/file",R"({"path":"keep.lua"})","application/json")->status==400);
    assert(c.Post("/api/ws/file",R"({"path":"keep.lua","content":false})","application/json")->status==400);
    assert(c.Get("/api/ws/raw?path=keep.lua")->body=="keep");
    assert(c.Post("/api/ws/file",R"({"path":"keep.lua","content":""})","application/json")->status==200);
    assert(c.Get("/api/ws/raw?path=keep.lua")->body.empty());
    assert(ws_write_file("file.webm","test") && ws_write_file("file.aac","test"));
    assert(c.Get("/api/ws/raw?path=file.webm")->get_header_value("Content-Type")=="video/webm");
    assert(c.Get("/api/ws/raw?path=file.aac")->get_header_value("Content-Type")=="audio/aac");
    auto post=[&](std::string path,const std::string& data){return c.Post("/api/ws/chunk?id=0123456789abcdef0123456789abcdef&path="+path,data,"application/octet-stream")->status;};
    std::string part(524288,'x');
    assert(post("images/a.bin&offset=0",part)==200);
    assert(post("images/a.bin&offset=524288",part)==200);
    assert(post("images/a.bin&offset=1048576&last=1","z")==200);
    assert(post("images/a.bin&offset=0","fail")==200);
    assert(post("images/a.bin&offset=1&last=1","fail")==400);
    assert(ws_rename("images","icons/sub"));
    assert(c.Get("/api/ws/raw?path=icons/sub/a.bin")->body==part+part+"z");
    assert(post("empty&offset=0&last=1","")==200);
    assert(c.Get("/api/ws/raw?path=empty")->body.empty());
    svr.stop();run.join();
}
'''
with tempfile.TemporaryDirectory() as temp:
    (Path(temp)/'camera_mock.lua').write_bytes((root/'tests/camera_mock.lua').read_bytes())
    (Path(temp)/'web_lan.lua').write_bytes((root/'docs/examples/web_lan.lua').read_bytes())
    (Path(temp)/'signal_imgui.lua').write_bytes((root/'docs/examples/signal_imgui.lua').read_bytes())
    (Path(temp)/'test.cpp').write_text(code)
    subprocess.run(['g++','-w','-std=c++20','-pthread','-I'+str(root/'tests'),'-I'+str(src/'Include'),'-I'+str(folder),'-I'+str(src/'lua'),'test.cpp',*map(str,(src/'lua').glob('*.c')),'-lz','-o','test'],cwd=temp,check=True)
    subprocess.run(['./test'],cwd=temp,timeout=30,check=True)
    print('PASS overlay, SGN1, lifecycle, workspace streaming')
