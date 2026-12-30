/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                 ./workspace_api.hpp
                Serve workspace routes
*/

#pragma once
#include <cctype>
#include "json.hpp"
#include "workspace.hpp"
#include "luabnm.hpp"
#include "runtime_info.hpp"
#include "autodetect/il2cpp_runtime.hpp"
#include <cstdint>
#include <limits>

#include "autodetect/variant_namespace.hpp"
namespace explorer_storage {

inline void ws_reply(httplib::Response& res, const nlohmann::json& j, int status = 200) {
    res.status = status;
    res.set_content(j.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace), "application/json");
}

inline void ws_reply_error(httplib::Response& res, const std::string& message, int status = 400) {
    nlohmann::json j;
    j["error"] = message;
    ws_reply(res, j, status);
}

inline bool ws_parse_body(const httplib::Request& req, nlohmann::json& out) {
    out = nlohmann::json::parse(req.body, nullptr, false);
    return out.is_object();
}

inline std::string ws_json_string(const nlohmann::json& j, const char* key) {
    auto it = j.find(key);
    if (it == j.end() || !it->is_string()) return "";
    return it->get<std::string>();
}

inline void ws_reply_import(httplib::Response& res, const std::string& data) {
    std::vector<ws_file_data> files;
    int skipped = 0;
    std::string error;
    if (!ws_parse_zip(data, files, skipped, error)) {
        ws_reply_error(res, error);
        return;
    }
    if (!ws_replace_with(files, error)) {
        ws_reply_error(res, error);
        return;
    }
    nlohmann::json j;
    j["ok"] = true;
    j["imported"] = files.size();
    j["skipped"] = skipped;
    ws_reply(res, j);
}

inline void register_storage_routes(httplib::Server& svr) {
    ws_init();
    svr.set_payload_max_length(64 * 1024 * 1024);

    svr.Get("/api/ws/info", +[](const httplib::Request&, httplib::Response& res) {
        nlohmann::json j;
        j["base"] = g_ws_base;
        j["workspace"] = ws_workspace_dir();
        j["zips"] = ws_zips_dir();
        j["zips_global"] = g_ws_zips_global;
        nlohmann::json read_dirs = nlohmann::json::array();
        for (const auto& dir : g_ws_zips_read) read_dirs.push_back(dir);
        j["zips_read"] = read_dirs;
        j["entry"] = "main.lua";
        ws_reply(res, j);
    });

    svr.Get("/api/ws/tree", +[](const httplib::Request&, httplib::Response& res) {
        nlohmann::json list = nlohmann::json::array();
        for (const auto& e : ws_list()) {
            nlohmann::json item;
            item["path"] = e.path;
            item["dir"] = e.is_dir;
            item["lua"] = e.lua;
            item["size"] = e.size;
            list.push_back(item);
        }
        nlohmann::json j;
        j["entries"] = list;
        ws_reply(res, j);
    });

    svr.Get("/api/ws/file", +[](const httplib::Request& req, httplib::Response& res) {
        std::string path = ws_sanitize_path(req.get_param_value("path"), false);
        if (path.empty()) {
            ws_reply_error(res, "invalid file path");
            return;
        }
        std::string content;
        if (!ws_read_file(path, content)) {
            ws_reply_error(res, "file not found", 404);
            return;
        }
        nlohmann::json j;
        j["path"] = path;
        j["content"] = content;
        ws_reply(res, j);
    });

    svr.Post("/api/ws/file", +[](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        if (!ws_parse_body(req, body)) {
            ws_reply_error(res, "invalid request");
            return;
        }
        std::string path = ws_sanitize_path(ws_json_string(body, "path"), false);
        if (path.empty()) {
            ws_reply_error(res, "invalid file name: use letters, numbers, . _ -");
            return;
        }
        if (!body.contains("content") || !body["content"].is_string()) {
            ws_reply_error(res, "content must be a string");
            return;
        }
        if (!ws_write_file(path, ws_json_string(body, "content"))) {
            ws_reply_error(res, "failed to write file");
            return;
        }
        nlohmann::json j;
        j["ok"] = true;
        j["path"] = path;
        ws_reply(res, j);
    });

    svr.Get("/api/ws/raw", +[](const httplib::Request& req, httplib::Response& res) {
        std::string path = ws_sanitize_path(req.get_param_value("path"), false);
        if (path.empty()) {
            ws_reply_error(res, "invalid file path");
            return;
        }
        ws_parent parent(path);
        int fd=parent.fd<0?-1:openat(parent.fd,parent.leaf.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
        struct stat st{};
        if(fd<0||fstat(fd,&st)||!S_ISREG(st.st_mode)) {
            if(fd>=0)close(fd);
            return ws_reply_error(res,"file not found",404);
        }
        auto file=std::shared_ptr<int>(new int(fd),[](int* f){close(*f);delete f;});
        res.set_header("Content-Security-Policy","sandbox; default-src 'none'; style-src 'unsafe-inline'");
        res.set_header("X-Content-Type-Options","nosniff");
        std::string name = path;
        size_t slash = name.rfind('/');
        if (slash != std::string::npos) name = name.substr(slash + 1);
        std::string ext;
        size_t dot = name.rfind('.');
        if (dot != std::string::npos) {
            for (size_t i = dot + 1; i < name.size(); i++) ext += (char)tolower((unsigned char)name[i]);
        }
        const char* type = "application/octet-stream";
        if (ext == "png") type = "image/png";
        else if (ext == "jpg" || ext == "jpeg") type = "image/jpeg";
        else if (ext == "gif") type = "image/gif";
        else if (ext == "webp") type = "image/webp";
        else if (ext == "bmp") type = "image/bmp";
        else if (ext == "svg") type = "image/svg+xml";
        else if (ext == "wav") type = "audio/wav";
        else if (ext == "ogg" || ext == "oga") type = "audio/ogg";
        else if (ext == "mp3") type = "audio/mpeg";
        else if (ext == "m4a") type = "audio/mp4";
        else if (ext == "aac") type = "audio/aac";
        else if (ext == "flac") type = "audio/flac";
        else if (ext == "mp4") type = "video/mp4";
        else if (ext == "webm") type = "video/webm";
        else if (ext == "txt" || ext == "log" || ext == "md" || ext == "ini" || ext == "cfg" || ext == "conf" || ext == "csv") type = "text/plain";
        else if (ext == "json") type = "application/json";
        else if (ext == "xml" || ext == "yaml" || ext == "yml") type = "text/plain";
        else if (ext == "html") type = "text/html";
        else if (ext == "css") type = "text/css";
        else if (ext == "js") type = "text/javascript";
        else if (ext == "lua" || ext == "luab") type = "text/plain";
        bool inline_view = req.has_param("view") && req.get_param_value("view") == "1";
        res.set_header("Content-Disposition", std::string(inline_view ? "inline" : "attachment") + "; filename=\"" + name + "\"");
        if(!st.st_size){res.set_content("",type);return;}
        res.set_content_provider(st.st_size,type,[file](size_t off,size_t len,httplib::DataSink& sink){
            char buf[32768];
            ssize_t n;
            do n=pread(*file,buf,std::min(len,sizeof(buf)),off); while(n<0 && errno==EINTR);
            return n>0 && sink.write(buf,n);
        });
    });

    svr.Post("/api/ws/chunk", +[](const httplib::Request& req,httplib::Response& res){
        auto path=ws_sanitize_path(req.get_param_value("path"),false);
        auto id=req.get_param_value("id"), offset=req.get_param_value("offset");
        if(path.empty()||id.size()!=32||id.find_first_not_of("0123456789abcdef")!=std::string::npos||req.body.size()>1048576)
            return ws_reply_error(res,"invalid upload");
        std::lock_guard<std::recursive_mutex> lock(g_ws_mtx);
        ws_parent parent(path,true);
        auto tmp=".upload-"+id;
        if(req.has_param("abort")){unlinkat(parent.fd,tmp.c_str(),0);res.set_content("{}","application/json");return;}
        int fd=openat(parent.fd,tmp.c_str(),O_WRONLY|O_APPEND|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK|(offset=="0"?O_CREAT|O_EXCL:0),0600);
        if(fd<0)return ws_reply_error(res,"cannot open upload");
        struct stat st{};
        bool ok=!fstat(fd,&st)&&S_ISREG(st.st_mode)&&std::to_string(st.st_size)==offset;
        for(size_t pos=0;ok&&pos<req.body.size();){
            auto n=write(fd,req.body.data()+pos,req.body.size()-pos);
            if(n<0&&errno==EINTR)continue;
            if(n<=0)ok=false;else pos+=n;
        }
        ok=!close(fd)&&ok;
        if(ok&&req.has_param("last"))ok=!renameat(parent.fd,tmp.c_str(),parent.fd,parent.leaf.c_str());
        if(!ok){unlinkat(parent.fd,tmp.c_str(),0);return ws_reply_error(res,"write failed or unexpected offset");}
        res.set_content("{}","application/json");
    });

    svr.Post("/api/ws/upload", +[](const httplib::Request& req, httplib::Response& res) {
        std::string path = ws_sanitize_path(req.get_param_value("path"), false);
        if (path.empty()) {
            ws_reply_error(res, "invalid file path");
            return;
        }
        if (!ws_write_file(path, req.body)) {
            ws_reply_error(res, "failed to write file");
            return;
        }
        nlohmann::json j;
        j["ok"] = true;
        j["path"] = path;
        ws_reply(res, j);
    });

    svr.Post("/api/ws/mkdir", +[](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        if (!ws_parse_body(req, body)) {
            ws_reply_error(res, "invalid request");
            return;
        }
        std::string path = ws_sanitize_path(ws_json_string(body, "path"), false);
        if (path.empty() || !ws_make_folder(path)) {
            ws_reply_error(res, "invalid folder name");
            return;
        }
        nlohmann::json j;
        j["ok"] = true;
        j["path"] = path;
        ws_reply(res, j);
    });

    svr.Post("/api/ws/delete", +[](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        if (!ws_parse_body(req, body)) {
            ws_reply_error(res, "invalid request");
            return;
        }
        std::string path = ws_sanitize_path(ws_json_string(body, "path"), false);
        if (path.empty() || !ws_delete(path)) {
            ws_reply_error(res, "failed to delete");
            return;
        }
        nlohmann::json j;
        j["ok"] = true;
        ws_reply(res, j);
    });

    svr.Post("/api/ws/rename", +[](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        if (!ws_parse_body(req, body)) {
            ws_reply_error(res, "invalid request");
            return;
        }
        std::string from = ws_sanitize_path(ws_json_string(body, "from"), false);
        if (from.empty()) {
            ws_reply_error(res, "invalid source path");
            return;
        }
        std::string to = ws_sanitize_path(ws_json_string(body, "to"), false);
        if (to.empty()) {
            ws_reply_error(res, "invalid target name");
            return;
        }
        if (!ws_rename(from, to)) {
            ws_reply_error(res, "rename failed: target already exists or source is missing");
            return;
        }
        nlohmann::json j;
        j["ok"] = true;
        j["path"] = to;
        ws_reply(res, j);
    });

    svr.Post("/api/ws/import", +[](const httplib::Request& req, httplib::Response& res) {
        ws_reply_import(res, req.body);
    });

    svr.Get("/api/ws/export", +[](const httplib::Request&, httplib::Response& res) {
        std::string data;
        if (!ws_build_zip(data)) return ws_reply_error(res,"Workspace exceeds ZIP budget or unreadable file");
        res.set_header("Content-Disposition", "attachment; filename=\"workspace.zip\"");
        res.set_content(data, "application/zip");
    });

    svr.Get("/api/ws/zips", +[](const httplib::Request&, httplib::Response& res) {
        nlohmann::json list = nlohmann::json::array();
        for (const auto& z : ws_list_zips()) {
            nlohmann::json item;
            item["name"] = z.name;
            item["size"] = z.size;
            item["mtime"] = z.mtime;
            item["global"] = z.global;
            list.push_back(item);
        }
        nlohmann::json j;
        j["zips"] = list;
        ws_reply(res, j);
    });

    svr.Post("/api/ws/save_zip", +[](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        if (!ws_parse_body(req, body)) {
            ws_reply_error(res, "invalid request");
            return;
        }
        std::string name = ws_sanitize_zip_name(ws_json_string(body, "name"));
        if (name.empty()) {
            ws_reply_error(res, "invalid zip name: use letters, numbers, . _ - ( ) and spaces");
            return;
        }
        std::string error;
        if (!ws_save_zip(name, error)) {
            ws_reply_error(res, error, 500);
            return;
        }
        nlohmann::json j;
        j["ok"] = true;
        j["name"] = name;
        ws_reply(res, j);
    });

    svr.Post("/api/ws/load_zip", +[](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        if (!ws_parse_body(req, body)) {
            ws_reply_error(res, "invalid request");
            return;
        }
        std::string name = ws_sanitize_zip_name(ws_json_string(body, "name"));
        std::string data;
        if (name.empty() || !ws_read_zip(name, data)) {
            ws_reply_error(res, "zip not found on device", 404);
            return;
        }
        ws_reply_import(res, data);
    });

    svr.Post("/api/ws/delete_zip", +[](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        if (!ws_parse_body(req, body)) {
            ws_reply_error(res, "invalid request");
            return;
        }
        std::string name = ws_sanitize_zip_name(ws_json_string(body, "name"));
        if (name.empty() || !ws_delete_zip(name)) {
            ws_reply_error(res, "failed to delete zip");
            return;
        }
        nlohmann::json j;
        j["ok"] = true;
        ws_reply(res, j);
    });

    svr.Get("/api/ws/zip", +[](const httplib::Request& req, httplib::Response& res) {
        std::string name = ws_sanitize_zip_name(req.get_param_value("name"));
        std::string data;
        if (name.empty() || !ws_read_zip(name, data)) {
            ws_reply_error(res, "zip not found on device", 404);
            return;
        }
        res.set_header("Content-Disposition", "attachment; filename=\"" + name + "\"");
        res.set_content(data, "application/zip");
    });
}

}

namespace BNM_APP_NAMESPACE {

static void register_workspace_routes(httplib::Server& svr) {
    explorer_storage::register_storage_routes(svr);
    svr.Get("/api/ws/runtime_info", +[](const httplib::Request&, httplib::Response& res) {
        nlohmann::json j;
        j["unity_version"] = bnm_explorer_unity_version();
        j["unity_variant"] = bnm_explorer_unity_variant();
        j["luabnm_version"] = luabnm_build_version;
        const auto exports = il2cpp_autodetect::export_snapshot();
        j["exports"] = {{"exact",exports.exact},{"mapped",exports.mapped},{"scans",exports.scans},{"missing",exports.missing}};
        j["renamed_methods"] = nlohmann::json::array();
        for (const auto& name : il2cpp_autodetect::runtime_names_snapshot()) {
            j["renamed_methods"].push_back({
                {"original", name.original_name},
                {"runtime", name.runtime_name}
            });
        }
        j["renamed_method_count"] = j["renamed_methods"].size();
        ws_reply(res, j);
    });

    svr.Get("/api/lua/tasks", +[](const httplib::Request&, httplib::Response& res) {
        nlohmann::json j;
        j["tasks"] = nlohmann::json::array();
        std::unique_lock lock(g_rt.mtx, std::try_to_lock);
        if (!lock.owns_lock()) {
            ws_reply(res, {{"runtime_ready",false},{"tasks",j["tasks"]},{"error","Lua is busy. Retry when the current script yields."}},503);
            return;
        }
        if (!g_rt.state) {
            lock.unlock();
            std::string status;
            bool ran = mt_call_string([]() -> std::string {
                std::unique_lock guard(g_rt.mtx, std::try_to_lock);
                if (!guard.owns_lock()) return "Lua is busy. Retry after the script yields.";
                return rt_ensure_state() ? "ready" : "Lua initialization failed. Check /api/lua/poll for LuaInitError.";
            },status,3000);
            if (!ran || status != "ready" || !lock.try_lock() || !g_rt.state) {
                j["runtime_ready"] = false;
                j["error"] = !ran ? "Unity main thread unavailable. Resume the game and retry. " + status :
                    status == "ready" ? "Lua state changed. Retry the task list." : status;
                ws_reply(res,j,503);
                return;
            }
        }
        j["runtime_ready"] = true;
        for (const auto& task : rt_list_tasks()) {
            j["tasks"].push_back({
                {"id", task.id},
                {"interval", task.interval},
                {"due_in", task.due_in},
                {"repeating", task.repeating},
                {"paused", task.paused},
                {"game_start", task.game_start}
            });
        }
        ws_reply(res, j);
    });

    svr.Post("/api/lua/tasks", +[](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        if (!ws_parse_body(req, body) || !body.contains("id") || !body["id"].is_number_integer()) {
            ws_reply_error(res, "invalid task request");
            return;
        }
        int64_t raw_id = 0;
        if (body["id"].is_number_unsigned()) {
            const uint64_t unsigned_id = body["id"].get<uint64_t>();
            if (unsigned_id > static_cast<uint64_t>(std::numeric_limits<int>::max())) {
                ws_reply_error(res, "invalid task id");
                return;
            }
            raw_id = static_cast<int64_t>(unsigned_id);
        } else {
            raw_id = body["id"].get<int64_t>();
        }
        const std::string action = ws_json_string(body, "action");
        if (raw_id <= 0 || raw_id > std::numeric_limits<int>::max()) {
            ws_reply_error(res, "invalid task id");
            return;
        }
        if (action != "pause" && action != "resume" && action != "cancel") {
            ws_reply_error(res, "invalid task action");
            return;
        }
        if (!rt_set_task_state(static_cast<int>(raw_id), action)) {
            ws_reply_error(res, "task not found", 404);
            return;
        }
        nlohmann::json j;
        j["ok"] = true;
        ws_reply(res, j);
    });

    svr.Post("/api/ws/run", +[](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        std::string path = "main.lua";
        bool main_thread = true;
        if (!req.body.empty()) {
            if (!ws_parse_body(req, body) ||
                (body.contains("path") && !body["path"].is_string()) ||
                (body.contains("main") && !body["main"].is_boolean())) {
                ws_reply_error(res, "invalid run request");
                return;
            }
            std::string requested = ws_json_string(body, "path");
            if (!requested.empty()) path = requested;
            if (body.contains("main") && body["main"].is_boolean()) main_thread = body["main"].get<bool>();
        }
        nlohmann::json j;
        j["output"] = execute_lua_workspace(path, main_thread);
        ws_reply(res, j);
    });

}

}
