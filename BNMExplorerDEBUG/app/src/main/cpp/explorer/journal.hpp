/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                    ./journal.hpp
            Record interrupted operations
*/

#pragma once
#include <map>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

#include <mutex>
#include <string>
#include "autodetect/variant_namespace.hpp"

namespace explorer_storage {
inline std::mutex journal_mutex;
inline std::string journal_root;
inline std::map<std::string, unsigned> journal_counts;
inline std::map<std::string, std::string> journal_blocked;

inline void journal_start(const std::string& base) {
    std::lock_guard lock(journal_mutex);
    if (!journal_root.empty()) return;
    journal_root = base + "/.risk-";
    for (auto key : {"hook", "watch", "freeze", "dump", "assembly", "inspect", "tick", "dispatcher"}) {
        auto path = journal_root + key;
        int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
        if (fd < 0) continue;
        char note[192]{};
        auto n = read(fd, note, sizeof(note) - 1);
        close(fd);
        journal_blocked[key] = n > 0 ? note : key;
    }
}

struct journal_scope {
    std::string key;
    bool ok = false;
    explicit journal_scope(std::string feature, const std::string& detail = "") : key(std::move(feature)) {
        std::lock_guard lock(journal_mutex);
        if (journal_root.empty() || journal_blocked.count(key)) return;
        auto& count = journal_counts[key];
        if (!count) {
            auto path = journal_root + key;
            auto note = (key + " " + detail).substr(0, 191);
            int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
            if (fd < 0) return;
            bool stored = write(fd, note.data(), note.size()) == (ssize_t)note.size();
            if (close(fd) || !stored) { unlink(path.c_str()); return; }
        }
        ++count;
        ok = true;
    }
    journal_scope(const journal_scope&) = delete;
    ~journal_scope() {
        if (!ok) return;
        std::lock_guard lock(journal_mutex);
        if (!--journal_counts[key]) unlink((journal_root + key).c_str());
    }
};
}

namespace BNM_APP_NAMESPACE {
using namespace explorer_storage;
}
