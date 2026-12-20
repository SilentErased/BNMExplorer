/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                   ./fs_access.hpp
           Read files under game data roots
*/

#pragma once
#include <string>
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <climits>
#include <dirent.h>
#include <sys/stat.h>
#include "json.hpp"
#include "httplib.h"
#include "workspace.hpp"

#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

static const size_t fs_max_read = 16 * 1024 * 1024;

static std::string fs_package_name() {
    std::string pkg = ws_read_package_name();
    size_t colon = pkg.find(':');
    if (colon != std::string::npos) pkg.resize(colon);
    return pkg;
}

static std::vector<std::string> fs_roots() {
    std::vector<std::string> out;
    const std::string pkg = fs_package_name();
    if (pkg.empty()) return out;
    const char* bases[] = {
        "/storage/emulated/0/Android/data/", "/storage/emulated/0/Android/obb/",
        "/data/user/0/", "/data/data/"
    };
    for (const char* base : bases) {
        char resolved[PATH_MAX];
        std::string candidate = std::string(base) + pkg;
        if (realpath(candidate.c_str(), resolved)) {
            std::string r = resolved;
            if (std::find(out.begin(), out.end(), r) == out.end()) out.push_back(r);
        }
    }
    return out;
}

static std::string fs_default_root() {
    const auto roots = fs_roots();
    return roots.empty() ? "" : roots.front();
}

static bool fs_resolve(const std::string& input, std::string& resolved_out, std::string& error) {
    const auto roots = fs_roots();
    if (roots.empty()) {
        error = "package directories are not available";
        return false;
    }
    std::string path = input.empty() ? roots.front() : input;
    if (!path.empty() && path.front() != '/') path = roots.front() + "/" + path;
    char resolved[PATH_MAX];
    if (!realpath(path.c_str(), resolved)) {
        error = "path not found or not accessible: " + path;
        return false;
    }
    const std::string r = resolved;
    for (const auto& root : roots) {
        if (r == root || (r.size() > root.size() && r.compare(0, root.size(), root) == 0 && r[root.size()] == '/')) {
            resolved_out = r;
            return true;
        }
    }
    error = "path is outside the game's own data directories";
    return false;
}

struct fs_item {
    std::string name;
    bool dir = false;
    long long size = 0;
    long long mtime = 0;
};

static bool fs_list(const std::string& input, std::string& resolved, std::vector<fs_item>& items, std::string& error) {
    if (!fs_resolve(input, resolved, error)) return false;
    DIR* d = opendir(resolved.c_str());
    if (!d) {
        error = "cannot open directory (permission denied?)";
        return false;
    }
    while (dirent* e = readdir(d)) {
        std::string name = e->d_name;
        if (name == "." || name == "..") continue;
        struct stat st;
        fs_item item;
        item.name = name;
        if (stat((resolved + "/" + name).c_str(), &st) == 0) {
            item.dir = S_ISDIR(st.st_mode);
            item.size = (long long)st.st_size;
            item.mtime = (long long)st.st_mtime;
        }
        items.push_back(std::move(item));
    }
    closedir(d);
    std::sort(items.begin(), items.end(), [](const fs_item& a, const fs_item& b) {
        if (a.dir != b.dir) return a.dir;
        return a.name < b.name;
    });
    return true;
}

static bool fs_read(const std::string& input, size_t max_bytes, std::string& data, long long& total, std::string& error) {
    std::string resolved;
    if (!fs_resolve(input, resolved, error)) return false;
    struct stat st;
    if (stat(resolved.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) {
        error = "not a regular file";
        return false;
    }
    total = (long long)st.st_size;
    int fd = open(resolved.c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    struct stat opened{};
    if (fd < 0 || fstat(fd, &opened) || opened.st_dev != st.st_dev || opened.st_ino != st.st_ino) {
        if (fd >= 0) close(fd);
        error = "file changed or inaccessible, refresh the directory";
        return false;
    }
    FILE* f = fdopen(fd, "rb");
    if (!f) close(fd);
    if (!f) {
        error = "cannot open file (permission denied?)";
        return false;
    }
    size_t want = std::min<size_t>(max_bytes ? max_bytes : fs_max_read, fs_max_read);
    want = std::min<size_t>(want, (size_t)total);
    data.assign(want, '\0');
    size_t got = want ? fread(&data[0], 1, want, f) : 0;
    bool failed = ferror(f) || got != want;
    fclose(f);
    if (failed) { error = "short read, refresh and retry"; return false; }
    data.resize(got);
    return true;
}

static bool fs_looks_binary(const std::string& data) {
    const size_t n = std::min<size_t>(data.size(), 4096);
    for (size_t i = 0; i < n; i++)
        if (data[i] == '\0') return true;
    return false;
}

static void register_fs_routes(httplib::Server& svr) {
    svr.Get("/api/fs/list", [](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json j;
        std::string resolved, error;
        std::vector<fs_item> items;
        j["roots"] = fs_roots();
        if (!fs_list(req.get_param_value("path"), resolved, items, error)) {
            res.status = 400;
            j["error"] = error;
        } else {
            j["path"] = resolved;
            nlohmann::json list = nlohmann::json::array();
            for (const auto& it : items)
                list.push_back({{"name", it.name}, {"dir", it.dir}, {"size", it.size}, {"mtime", it.mtime}});
            j["items"] = std::move(list);
        }
        res.set_content(j.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace), "application/json");
    });

    svr.Get("/api/fs/read", [](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json j;
        std::string data, error;
        long long total = 0;
        size_t max_bytes = (size_t)std::strtoull(req.get_param_value("max").c_str(), nullptr, 10);
        if (!fs_read(req.get_param_value("path"), max_bytes ? max_bytes : 1024 * 1024, data, total, error)) {
            res.status = 400;
            j["error"] = error;
        } else {
            j["size"] = total;
            j["truncated"] = (long long)data.size() < total;
            j["binary"] = fs_looks_binary(data);
            if (!j["binary"].get<bool>()) j["content"] = data;
        }
        res.set_content(j.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace), "application/json");
    });

    svr.Get("/api/fs/raw", [](const httplib::Request& req, httplib::Response& res) {
        std::string data, error;
        long long total = 0;
        if (!fs_read(req.get_param_value("path"), fs_max_read, data, total, error)) {
            res.status = 400;
            res.set_content(error, "text/plain");
            return;
        }
        if (total != static_cast<long long>(data.size())) {
            res.status = 413;
            res.set_content("file exceeds download size limit", "text/plain");
            return;
        }
        res.set_content(data, "application/octet-stream");
    });
}

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
