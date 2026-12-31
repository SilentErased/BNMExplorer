/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                    ./journal.hpp
            Record interrupted operations
*/

#pragma once
#include <cerrno>
#include <cstring>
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
    if (base.empty() || !journal_root.empty()) return;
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

inline int journal_resume(const std::string& key) {
    std::lock_guard lock(journal_mutex);
    if (!journal_blocked.count(key)) return ENOENT;
    if (journal_counts[key]) return EBUSY;
    if (unlink((journal_root + key).c_str()) && errno != ENOENT) return errno;
    journal_blocked.erase(key);
    return 0;
}

struct journal_scope {
    std::string key;
    bool ok = false;
    bool interrupted = false;
    int storage_error = 0;
    std::string message() const {
        if (interrupted) return "An earlier export was interrupted. Re-enable assembly exports to try again.";
        if (!storage_error) return "Workspace storage has not initialized.";
        return std::string("Cannot save the recovery marker. ") + std::strerror(storage_error);
    }
    explicit journal_scope(std::string feature, const std::string& detail = "") : key(std::move(feature)) {
        std::lock_guard lock(journal_mutex);
        if (journal_root.empty()) return;
        auto path = journal_root + key;
        if (journal_blocked.count(key)) {
            struct stat state{};
            if (!lstat(path.c_str(), &state) || errno != ENOENT) {
                interrupted = true;
                return;
            }
            journal_blocked.erase(key);
        }
        auto& count = journal_counts[key];
        if (!count) {
            auto note = (key + " " + detail).substr(0, 191);
            auto create = [&]() {
                return open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
            };
            int fd = create();
            if (fd < 0 && errno == ENOENT) {
                auto base = journal_root.substr(0, journal_root.rfind('/'));
                if (!mkdir(base.c_str(), 0700) || errno == EEXIST) fd = create();
            }
            if (fd < 0) {
                storage_error = errno;
                if (storage_error == EEXIST) {
                    struct stat state{};
                    if (!lstat(path.c_str(), &state) && S_ISREG(state.st_mode)) {
                        journal_blocked[key] = key;
                        interrupted = true;
                    }
                }
                return;
            }
            ssize_t n;
            do { n = write(fd, note.data(), note.size()); } while (n < 0 && errno == EINTR);
            if (n != static_cast<ssize_t>(note.size())) storage_error = n < 0 ? errno : EIO;
            if (close(fd) && !storage_error) storage_error = errno;
            if (storage_error) { unlink(path.c_str()); return; }
        }
        ++count;
        ok = true;
    }
    journal_scope(const journal_scope&) = delete;
    ~journal_scope() {
        if (!ok) return;
        std::lock_guard lock(journal_mutex);
        if (!--journal_counts[key] && unlink((journal_root + key).c_str()) && errno != ENOENT)
            journal_blocked[key] = key;
    }
};
}

namespace BNM_APP_NAMESPACE {
using namespace explorer_storage;
}
