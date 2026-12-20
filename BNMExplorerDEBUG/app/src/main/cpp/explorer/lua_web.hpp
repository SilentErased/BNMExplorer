#pragma once
#include <ifaddrs.h>
#include <arpa/inet.h>
#include <unordered_map>
#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif
static void web_stream(httplib::Response& res, std::shared_ptr<std::atomic<bool>> alive) {
            res.set_header("Cache-Control", "no-store, no-cache, must-revalidate");
            res.set_header("X-Signal-Stream-Protocol", "SGN1");
            res.set_chunked_content_provider("application/octet-stream", [after = uint64_t{0}, alive](size_t, httplib::DataSink& sink) mutable {
                if ((alive && !alive->load()) || !sink.is_writable()) return false;
                signal_capture::encoded_packet packet;
                if (!signal_capture::wait_next(after, packet, 1000)) {
                    if (!signal_capture::enabled()) {
                        sink.done();
                        return true;
                    }
                    return true;
                }
                after = packet.id;
                std::string frame;
                const size_t codec_size = std::min(packet.codec.size(), static_cast<size_t>(255));
                frame.reserve(40 + codec_size + packet.data->size());
                frame.append("SGN1", 4);
                frame.push_back(1);
                frame.push_back(packet.keyframe ? 1 : 0);
                frame.push_back(packet.discontinuity ? 1 : 0);
                frame.push_back(static_cast<char>(codec_size));
                auto append_u32 = [&](uint32_t value) {
                    for (int i = 0; i < 4; ++i) frame.push_back(static_cast<char>((value >> (i * 8)) & 0xFF));
                };
                auto append_u64 = [&](uint64_t value) {
                    for (int i = 0; i < 8; ++i) frame.push_back(static_cast<char>((value >> (i * 8)) & 0xFF));
                };
                append_u64(packet.id);
                append_u64(static_cast<uint64_t>(packet.pts_us));
                append_u32(packet.flags);
                append_u32(static_cast<uint32_t>(packet.width));
                append_u32(static_cast<uint32_t>(packet.height));
                append_u32(static_cast<uint32_t>(packet.data->size()));
                frame.append(packet.codec.data(), codec_size);
                frame.append(reinterpret_cast<const char*>(packet.data->data()), packet.data->size());
                return sink.write(frame.data(), frame.size());
            });
}

static constexpr char web_page[] = R"BNMWEB(<!doctype html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta name="referrer" content="no-referrer"><title>Signal · LuaBNM</title><style>body{margin:0;background:#101114;color:white;font:16px system-ui}canvas{position:fixed;inset:0;width:100%;height:100%;object-fit:contain;z-index:-1}#signal-empty{position:fixed;top:50%;width:100%;text-align:center;pointer-events:none}button{background:#24252bee;border:1px solid #fc8547;border-radius:6px;color:#fff;font:inherit;padding:.6em 1em;cursor:pointer}button:active{background:#a44217}</style></head><body><canvas id="signal-canvas"></canvas><div id="signal-empty">Waiting for Signal</div><script>
let signal_active=true,signal_decoder=null,signal_decoder_config=null,signal_decoder_codec='',signal_frame_loop_running=false,signal_abort=null,signal_decoder_needs_keyframe=true,signal_last_h264_time=0,signal_frame_id=0,signal_frames_count=0,signal_fps_started=0,signal_last_status=0;
function signal_update_status(text){document.getElementById('signal-empty').textContent=text}
document.addEventListener('visibilitychange',()=>{signal_active=!document.hidden;if(!signal_active)signal_abort?.abort();else signal_video_loop()});
async function signal_configure_decoder(codec,width,height){
  if(!('VideoDecoder' in window)||!('EncodedVideoChunk' in window))throw new Error('This browser does not support WebCodecs decoding');
  if(signal_decoder?.state==='configured'&&signal_decoder_codec===codec)return;
  if(signal_decoder){try{signal_decoder.close();}catch(e){}}
  const config={codec,codedWidth:width,codedHeight:height,hardwareAcceleration:'prefer-hardware',optimizeForLatency:true,latencyMode:'realtime'};
  let support=await VideoDecoder.isConfigSupported(config);
  if(!support.supported){
    delete config.hardwareAcceleration;
    delete config.latencyMode;
    support=await VideoDecoder.isConfigSupported(config);
  }
  if(!support.supported)throw new Error('The browser decoder does not support '+codec);
  signal_decoder=new VideoDecoder({
    output(frame){
      try{
        signal_last_h264_time=performance.now();
        const canvas=document.getElementById('signal-canvas');
        if(canvas){
          const width=frame.displayWidth||frame.codedWidth;
          const height=frame.displayHeight||frame.codedHeight;
          if(canvas.width!==width||canvas.height!==height){canvas.width=width;canvas.height=height;}
          const context=canvas.getContext('2d',{alpha:false,desynchronized:true});
          context.drawImage(frame,0,0,width,height);
        }
        signal_frames_count++;
        const empty=document.getElementById('signal-empty');
        if(empty)empty.style.display='none';
        const now=performance.now();
        if(!signal_fps_started)signal_fps_started=now;
        if(now-signal_last_status>1000){
          const fps=signal_frames_count*1000/Math.max(1,now-signal_fps_started);
          signal_update_status(codec+' · '+fps.toFixed(1)+' fps · '+frame.displayWidth+'×'+frame.displayHeight);
          signal_frames_count=0;
          signal_fps_started=now;
          signal_last_status=now;
        }
      }catch(e){}
      frame.close();
    },
    error(error){signal_update_status('Video decoder: '+error.message);signal_decoder_needs_keyframe=true;}
  });
  signal_decoder_config=support.config||config;
  signal_decoder.configure(signal_decoder_config);
  signal_decoder_codec=codec;
  signal_decoder_needs_keyframe=true;
}

function signal_read_u64(view,offset){
  if(view.getBigUint64)return Number(view.getBigUint64(offset,true));
  return view.getUint32(offset,true)+view.getUint32(offset+4,true)*4294967296;
}

async function signal_decode_packet(codec,width,height,pts,keyframe,discontinuity,data){
  if(signal_decoder?.state!=='configured'||signal_decoder_codec!==codec)await signal_configure_decoder(codec,width,height);
  if(discontinuity){
    signal_decoder.reset();
    signal_decoder.configure(signal_decoder_config);
    signal_decoder_needs_keyframe=true;
  }
  if(signal_decoder.decodeQueueSize>4){
    signal_decoder.reset();signal_decoder.configure(signal_decoder_config);signal_decoder_needs_keyframe=true;
  }
  if(keyframe)signal_decoder_needs_keyframe=false;
  if(!signal_decoder_needs_keyframe&&signal_decoder.state==='configured'){
    signal_decoder.decode(new EncodedVideoChunk({type:keyframe?'key':'delta',timestamp:pts,data}));
  }
}

async function signal_video_loop(){
  if(signal_frame_loop_running)return;
  if(!('VideoDecoder' in window)||!('EncodedVideoChunk' in window)){signal_update_status(window.isSecureContext?'WebCodecs unavailable in this browser':'Video needs a secure context: use localhost with ADB forwarding. Controls still work.');return;}
  signal_frame_loop_running=true;
  while(signal_active){
    let reader=null;
    try{
      signal_abort=new AbortController();
      const response=await fetch('stream',{cache:'no-store',signal:signal_abort.signal});
      if(!response.ok||!response.body)throw new Error('Signal stream connection failed: HTTP '+response.status);
      reader=response.body.getReader();
      let storage=new Uint8Array(65536),used=0;
      signal_update_status('Connected · receiving video stream');
      while(signal_active){
        const result=await reader.read();
        if(result.done)break;
        if(!result.value||!result.value.length)continue;
        const size=used+result.value.length;
        if(size>32*1024*1024)throw Error('Oversized video chunk');
        if(size>storage.length){
          const next=new Uint8Array(Math.max(size,storage.length*2));
          next.set(storage.subarray(0,used));storage=next;
        }
        storage.set(result.value,used);
        let buffer=storage.subarray(0,size);
        while(buffer.length>=40){
          if(buffer[0]!==83||buffer[1]!==71||buffer[2]!==78||buffer[3]!==49||buffer[4]!==1)throw new Error('Invalid Signal stream packet');
          const view=new DataView(buffer.buffer,buffer.byteOffset,buffer.byteLength);
          const keyframe=buffer[5]===1;
          const discontinuity=buffer[6]===1;
          const codecLength=buffer[7];
          const packetId=signal_read_u64(view,8);
          const pts=signal_read_u64(view,16);
          const width=view.getUint32(28,true);
          const height=view.getUint32(32,true);
          const dataLength=view.getUint32(36,true);
          const packetLength=40+codecLength+dataLength;
          if(codecLength===0||codecLength>128||dataLength>16*1024*1024)throw new Error('Invalid Signal frame dimensions');
          if(buffer.length<packetLength)break;
          const codec=new TextDecoder().decode(buffer.subarray(40,40+codecLength));
          const payload=buffer.subarray(40+codecLength,packetLength);
          buffer=buffer.subarray(packetLength);
          signal_frame_id=packetId;
          await signal_decode_packet(codec,width,height,pts,keyframe,discontinuity,payload);
        }
        used=buffer.length;
        if(used && buffer.byteOffset)storage.copyWithin(0,buffer.byteOffset,buffer.byteOffset+used);
      }
    }catch(e){
      if(signal_active)signal_update_status(e.message||'Signal stream error');
    }finally{
      if(reader){try{await reader.cancel();reader.releaseLock();}catch(e){}}
    }
    if(signal_active)await new Promise(resolve=>setTimeout(resolve,250));
  }
  signal_frame_loop_running=false;
}


signal_video_loop();
</script>)BNMWEB";
static constexpr char web_bridge[] = R"BRIDGE(<script>
window.web={send:async value=>{let r=await fetch('event',{method:'POST',headers:{'Content-Type':'text/plain'},body:typeof value==='string'?value:JSON.stringify(value)});if(!r.ok)throw Error('Event rejected '+r.status)},onstate:null};
let last_state;
async function sync_state(){
 try{if(web.onstate&&!document.hidden){let r=await fetch('state',{cache:'no-store'});if(r.ok){let v=await r.text();if(v!==last_state){web.onstate(v);last_state=v}}}}catch(e){}finally{setTimeout(sync_state,150)}
}
sync_state();
</script>)BRIDGE";

static std::string web_document(const std::string& content,bool video) {
    if (video) return std::string(web_page)+web_bridge+content+"</body></html>";
    auto html=content;
    auto lower=content.substr(0,4096);
    for(auto& c:lower)c=(char)std::tolower((unsigned char)c);
    for(auto tag:{"<head","<html","<body","<!doctype"}) {
        auto pos=lower.find(tag);
        if(pos==std::string::npos)continue;
        auto after=lower.find('>',pos);
        if(after==std::string::npos)continue;
        html.insert(after+1,web_bridge);
        return html;
    }
    return std::string(R"(<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">)")+web_bridge+"</head><body>"+html+"</body></html>";
}

static std::string web_address() {
    ifaddrs* list=nullptr;
    if(getifaddrs(&list))return "127.0.0.1";
    std::string result="127.0.0.1";
    for(auto* i=list;i;i=i->ifa_next) {
        if(!i->ifa_addr||i->ifa_addr->sa_family!=AF_INET)continue;
        auto* addr=&reinterpret_cast<sockaddr_in*>(i->ifa_addr)->sin_addr;
        auto v=ntohl(addr->s_addr);
        if((v>>24)==127 || !v)continue;
        char buf[INET_ADDRSTRLEN]{};
        if(!inet_ntop(AF_INET,addr,buf,sizeof(buf)))continue;
        std::string name=i->ifa_name?i->ifa_name:"";
        if(name.starts_with("wlan")||name.starts_with("ap")){result=buf;break;}
        if(result=="127.0.0.1" && ((v>>24)==10||(v>>16)==0xc0a8||(v>>20)==0xac1))result=buf;
    }
    freeifaddrs(list);
    return result;
}

struct web_file {
    std::string bytes,mime;
};

struct web_data {
    std::unordered_map<std::string,std::shared_ptr<const web_file>> files;
    std::mutex lock;
    std::deque<std::string> events;
    std::string state;
    std::string url;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
};

struct web_host {
    httplib::Server server;
    std::shared_ptr<web_data> data = std::make_shared<web_data>();
};

static std::shared_ptr<web_host> web_current;
static std::atomic<bool> web_attached{false};

static void web_shutdown() {
    auto host = std::move(web_current);
    if (!host) return;
    web_attached.store(false);
    host->data->alive->store(false);
    host->server.stop();
}

static std::string web_launch(int port, const std::string& overlay, bool lan, bool video) {
    if (web_current) return {};
    unsigned char bytes[16];
    FILE* file = fopen("/dev/urandom","rb");
    if (!file) return {};
    size_t read_count = fread(bytes,1,sizeof(bytes),file);
    fclose(file);
    if (read_count != sizeof(bytes)) return {};
    std::string path = "/";
    for (auto v : bytes) {
        char hex[3];
        snprintf(hex,sizeof(hex),"%02x",unsigned(v));
        path += hex;
    }
    path += "/";
    auto host = std::make_shared<web_host>();
    auto data = host->data;
    data->url = "http://" + (lan?web_address():std::string("127.0.0.1")) + ":" + std::to_string(port) + path;
    auto& server = host->server;
    server.new_task_queue=[](){return new httplib::ThreadPool(4,32);};
    server.set_payload_max_length(16384);
    server.set_read_timeout(4,0);
    server.set_write_timeout(4,0);
    server.set_keep_alive_timeout(2);
    server.Get(path.substr(0,path.size()-1),[path](const auto&,auto& res){
        res.set_header("Cache-Control","no-store");
        res.set_header("Referrer-Policy","no-referrer");
        res.set_redirect(path,308);
    });
    server.Get(path,[html=web_document(overlay,video)](const auto&,auto& res){
        res.set_header("Cache-Control","no-store");
        res.set_header("Referrer-Policy","no-referrer");
        res.set_header("X-Frame-Options","DENY");
        res.set_header("Content-Security-Policy","default-src 'self'; connect-src 'self'; img-src 'self' data: blob:; style-src 'self' 'unsafe-inline'; script-src 'self' 'unsafe-inline'; base-uri 'none'; form-action 'none'");
        res.set_content(html,"text/html; charset=utf-8");
    });
    if(video)server.Get(path+"stream",[data](const auto&,auto& res){web_stream(res,data->alive);});
    server.Get(path+"state",[data](const auto&,auto& res){
        res.set_header("Cache-Control","no-store");
        std::lock_guard guard(data->lock);
        res.set_content(data->state,"text/plain; charset=utf-8");
    });
    server.Post(path+"event",[data](const httplib::Request& req,httplib::Response& res){
        std::lock_guard guard(data->lock);
        if (!data->alive->load() || data->events.size()>=128) {res.status=429;return;}
        if (req.body.empty() || req.body.size()>16384) {res.status=400;return;}
        data->events.push_back(req.body);
        res.status=204;
    });
    server.Get(path+"(.+)",[data](const httplib::Request& req,httplib::Response& res){
        std::shared_ptr<const web_file> file;
        {
            std::lock_guard guard(data->lock);
            auto it=data->files.find(req.matches[1].str());
            if(it==data->files.end()){res.status=404;return;}
            file=it->second;
        }
        res.set_header("Cache-Control","no-store");
        res.set_header("X-Content-Type-Options","nosniff");
        res.set_header("Content-Security-Policy","default-src 'none'; sandbox");
        res.set_content(file->bytes,file->mime);
    });
    if (!server.bind_to_port(lan?"0.0.0.0":"127.0.0.1",port)) return {};
    std::thread([host](){
        try { host->server.listen_after_bind(); } catch (...) {}
        host->data->alive->store(false);
    }).detach();
    server.wait_until_ready();
    if (!server.is_running()) return {};
    web_current = host;
    web_attached.store(video);
    return data->url;
}

static int l_web_start(lua_State* L) {
    int port=luaL_optint(L,1,4194);
    if (port<1024 || port>65535 || port==4192 || port==4193) return luaL_error(L,"Choose an unused port from 1024 to 65535 outside 4192 and 4193");
    size_t n=0;
    auto* html=luaL_optlstring(L,2,"",&n);
    bool lan=true;
    if(lua_isboolean(L,3))lan=lua_toboolean(L,3)!=0;
    else if(!lua_isnoneornil(L,3)){
        const char* bind=luaL_checkstring(L,3);
        if(!strcmp(bind,"127.0.0.1"))lan=false;
        else if(strcmp(bind,"0.0.0.0"))return luaL_error(L,"Bind to 0.0.0.0 or 127.0.0.1");
    }
    if(!lua_isnoneornil(L,4)&&!lua_isboolean(L,4))return luaL_error(L,"Expected a boolean Signal flag");
    if (web_current) return luaL_error(L,"web already running, call web.stop() first");
    try {
        auto url=web_launch(port,std::string(html,n),lan,lua_toboolean(L,4)!=0);
        if (!url.empty()) {lua_pushlstring(L,url.data(),url.size());return 1;}
    } catch (...) {}
    return luaL_error(L,"Could not start web server. Check the port.");
}

static int l_web_asset(lua_State* L){
    if(!web_current)return luaL_error(L,"Call web.start first");
    size_t len=0,n=0;
    auto* name=luaL_checklstring(L,1,&len);
    auto* bytes=luaL_checklstring(L,2,&n);
    auto* mime=luaL_optstring(L,3,"application/octet-stream");
    if(!len||name[0]=='/'||strstr(name,"..")||strspn(name,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._/")!=len||
       !strcmp(name,"event")||!strcmp(name,"state")||!strcmp(name,"stream")||strpbrk(mime,"\r\n"))
        return luaL_error(L,"Invalid asset path or MIME type");
    auto file=std::make_shared<web_file>(web_file{std::string(bytes,n),mime});
    auto data=web_current->data;
    std::lock_guard guard(data->lock);
    data->files[name]=std::move(file);
    return 0;
}

static int l_web_stop(lua_State*) {web_shutdown();return 0;}

static int l_web_poll(lua_State* L) {
    if (!web_current) {lua_pushnil(L);return 1;}
    std::string event;
    {
        auto& d=*web_current->data;
        std::lock_guard guard(d.lock);
        if (!d.events.empty()) {event=std::move(d.events.front());d.events.pop_front();}
    }
    if (event.empty()) lua_pushnil(L);
    else lua_pushlstring(L,event.data(),event.size());
    return 1;
}

static int l_web_publish(lua_State* L) {
    if (!web_current) return luaL_error(L,"Call web.start first");
    size_t n=0;
    auto* text=luaL_checklstring(L,1,&n);
    if (n>262144) return luaL_error(L,"Overlay state exceeds 256 KiB");
    auto& d=*web_current->data;
    std::lock_guard guard(d.lock);
    d.state.assign(text,n);
    return 0;
}

static int l_web_url(lua_State* L) {
    if (!web_current || !web_current->data->alive->load()) lua_pushnil(L);
    else lua_pushstring(L,web_current->data->url.c_str());
    return 1;
}

static void register_lua_web(lua_State* L) {
    lua_newtable(L);
    lua_pushcfunction(L,l_web_asset);lua_setfield(L,-2,"asset");
    lua_pushcfunction(L,l_web_start);lua_setfield(L,-2,"start");
    lua_pushcfunction(L,l_web_stop);lua_setfield(L,-2,"stop");
    lua_pushcfunction(L,l_web_poll);lua_setfield(L,-2,"poll");
    lua_pushcfunction(L,l_web_publish);lua_setfield(L,-2,"publish");
    lua_pushcfunction(L,l_web_url);lua_setfield(L,-2,"url");
    lua_setglobal(L,"web");
}
#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
