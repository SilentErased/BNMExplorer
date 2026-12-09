#pragma once

#include <algorithm>
#include <atomic>
#include <new>
#include <mutex>
#include <stdexcept>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "UserSettings/GlobalSettings.hpp"
#include "Il2CppHeaders.hpp"
#include "Class.hpp"
#include "Method.hpp"
#include "Property.hpp"
#include "Utils.hpp"
#include "Defaults.hpp"
#include "Exceptions.hpp"
#include "Delegates.hpp"

#if __has_include(<coroutine>)
#include <coroutine>
#elif __has_include(<experimental/coroutine>)
#include <experimental/coroutine>
namespace std {
    template<typename T = void>
    using coroutine_handle = std::experimental::coroutine_handle<T>;
    using suspend_always = std::experimental::suspend_always;
    using suspend_never = std::experimental::suspend_never;
}
#endif

namespace BNM {

    template<typename T = void>
    struct Task;

    template<typename T>
    struct task_awaiter;

    namespace Detail {
        inline BNM::Class GetSystemTaskClass() {
            static auto cls = BNM::Class(BNM_OBFUSCATE("System.Threading.Tasks"), BNM_OBFUSCATE("Task"));
            return cls;
        }

        inline BNM::Class GetSystemGenericTaskClass() {
            static auto cls = BNM::Class(BNM_OBFUSCATE("System.Threading.Tasks"), BNM_OBFUSCATE("Task`1"));
            return cls;
        }

        template<typename Type, typename = void>
        struct TaskTypeResolver {
            static inline BNM::CompileTimeClass Get() {
                return Defaults::Get<Type>();
            }
        };

        template<typename Type>
        struct TaskTypeResolver<Type, std::void_t<decltype(Type::BNMCustomClass)>> {
            static inline BNM::CompileTimeClass Get() {
                return Type::BNMCustomClass._targetType;
            }
        };

        struct task_await_state {
            std::coroutine_handle<> handle{};
            std::atomic<uint8_t> phase{0};
            std::atomic<void*> task_handle{nullptr};

            explicit task_await_state(std::coroutine_handle<> coroutine) : handle(coroutine) {}
        };

        inline void destroy_task_await_state(task_await_state* state) noexcept {
            if (!state) return;
            void* task_handle = state->task_handle.exchange(nullptr, std::memory_order_acq_rel);
            if (task_handle) BNM::FreeGCHandle(task_handle);
            delete state;
        }

        inline void complete_task_await(task_await_state* state) noexcept {
            if (!state) return;
            uint8_t expected = 1;
            if (state->phase.compare_exchange_strong(expected, 3, std::memory_order_acq_rel)) {
                auto handle = state->handle;
                if (handle) {
                    try {
                        handle.resume();
                    } catch (...) {
                        BNM_LOG_ERR("BNM::Task coroutine resume raised a native exception");
                    }
                }
                destroy_task_await_state(state);
                return;
            }
            expected = 0;
            if (state->phase.compare_exchange_strong(expected, 2, std::memory_order_acq_rel)) return;
            expected = 4;
            if (state->phase.compare_exchange_strong(expected, 5, std::memory_order_acq_rel))
                destroy_task_await_state(state);
        }

        struct scoped_task_gc_handle {
            void* handle{};

            explicit scoped_task_gc_handle(IL2CPP::Il2CppObject* object) : handle(BNM::NewGCHandle(object, false)) {}
            scoped_task_gc_handle(const scoped_task_gc_handle&) = delete;
            scoped_task_gc_handle& operator=(const scoped_task_gc_handle&) = delete;
            ~scoped_task_gc_handle() {
                if (handle) BNM::FreeGCHandle(handle);
            }
        };

        inline std::mutex& task_await_registry_mutex() {
            static std::mutex mutex;
            return mutex;
        }

        inline std::unordered_map<IL2CPP::Il2CppObject*, std::vector<task_await_state*>>& task_await_registry() {
            static std::unordered_map<IL2CPP::Il2CppObject*, std::vector<task_await_state*>> registry;
            return registry;
        }

        inline bool add_task_await_state(IL2CPP::Il2CppObject* task, task_await_state* state) {
            std::lock_guard<std::mutex> lock(task_await_registry_mutex());
            auto& registry = task_await_registry();
            try {
                registry[task].push_back(state);
                return true;
            } catch (...) {
                auto it = registry.find(task);
                if (it != registry.end() && it->second.empty()) registry.erase(it);
                return false;
            }
        }

        inline bool remove_task_await_state(IL2CPP::Il2CppObject* task, task_await_state* state) {
            std::lock_guard<std::mutex> lock(task_await_registry_mutex());
            auto& registry = task_await_registry();
            auto it = registry.find(task);
            if (it == registry.end()) return false;
            auto& states = it->second;
            auto state_it = std::find(states.begin(), states.end(), state);
            if (state_it == states.end()) return false;
            states.erase(state_it);
            if (states.empty()) registry.erase(it);
            return true;
        }

        inline task_await_state* take_task_await_state(IL2CPP::Il2CppObject* task) {
            std::lock_guard<std::mutex> lock(task_await_registry_mutex());
            auto& registry = task_await_registry();
            auto it = registry.find(task);
            if (it == registry.end() || it->second.empty()) return nullptr;
            task_await_state* state = it->second.back();
            it->second.pop_back();
            if (it->second.empty()) registry.erase(it);
            return state;
        }

        inline void complete_task_await_for_task(IL2CPP::Il2CppObject* task) noexcept {
            complete_task_await(take_task_await_state(task));
        }

        inline IL2CPP::Il2CppObject* get_current_task_scheduler() {
            static auto scheduler_class = BNM::Class("System.Threading.Tasks", "TaskScheduler");
            if (!scheduler_class.IsValid()) return nullptr;
            auto factory = scheduler_class.GetMethod("FromCurrentSynchronizationContext", 0);
            if (!factory.IsValid() || !factory.GetInfo() || !factory.GetInfo()->methodPointer) return nullptr;
            IL2CPP::Il2CppException* exception = nullptr;
            auto* scheduler = (IL2CPP::Il2CppObject*)BNM::RuntimeInvoke(factory.GetInfo(), nullptr, nullptr, &exception);
            return exception ? nullptr : scheduler;
        }

        struct task_continuation_delegate_root {
            IL2CPP::Il2CppObject* instance{};
            void* handle{};
        };

        inline task_continuation_delegate_root& get_task_continuation_delegate_root() {
            static task_continuation_delegate_root root = [] {
                static auto task_class = GetSystemTaskClass();
                static auto action_definition = BNM::Class("System", "Action`1");
                auto action_class = action_definition.GetGeneric({task_class.GetCompileTimeClass()});
                if (!action_class.IsValid()) return task_continuation_delegate_root{};
                auto* continuation = BNM::CreateDelegate<void, IL2CPP::Il2CppObject*>(action_class, [](IL2CPP::Il2CppObject* completed_task) {
                    complete_task_await_for_task(completed_task);
                });
                if (!continuation) return task_continuation_delegate_root{};
                void* handle = BNM::NewGCHandle(continuation, false);
                if (!handle) return task_continuation_delegate_root{};
                return task_continuation_delegate_root{(IL2CPP::Il2CppObject*)continuation, handle};
            }();
            return root;
        }

        inline void abort_task_await(IL2CPP::Il2CppObject* task, task_await_state* state) noexcept {
            bool removed = remove_task_await_state(task, state);
            uint8_t expected = 0;
            if (state->phase.compare_exchange_strong(expected, 4, std::memory_order_acq_rel)) {
                if (removed) destroy_task_await_state(state);
                return;
            }
            if (expected == 2) destroy_task_await_state(state);
        }

        inline bool register_task_continuation(IL2CPP::Il2CppObject* task, std::coroutine_handle<> handle, task_await_state*& state_out) {
            if (!task || !handle) throw std::runtime_error("BNM::Task cannot await a null task or coroutine");
            auto* state = new (std::nothrow) task_await_state(handle);
            if (!state) throw std::bad_alloc();
            state->task_handle = BNM::NewGCHandle(task, false);
            if (!state->task_handle) {
                delete state;
                throw std::runtime_error("BNM::Task could not create a strong GC handle for the awaited task");
            }
            state_out = state;

            if (!add_task_await_state(task, state)) {
                destroy_task_await_state(state);
                state_out = nullptr;
                throw std::bad_alloc();
            }

            auto& continuation_root = get_task_continuation_delegate_root();
            if (!continuation_root.instance || !continuation_root.handle) {
                abort_task_await(task, state);
                state_out = nullptr;
                throw std::runtime_error("BNM::Task could not create the shared managed continuation delegate");
            }

            static auto task_class = GetSystemTaskClass();
            static auto action_class = BNM::Class("System", "Action`1").GetGeneric({task_class.GetCompileTimeClass()});
            static auto scheduler_class = BNM::Class("System.Threading.Tasks", "TaskScheduler");
            IL2CPP::Il2CppObject* scheduler = get_current_task_scheduler();
            void* scheduler_handle = scheduler ? BNM::NewGCHandle(scheduler, false) : nullptr;
            bool use_scheduler = scheduler && scheduler_handle && scheduler_class.IsValid();
            MethodBase continuation_method{};
            if (use_scheduler) {
                continuation_method = task_class.GetMethod("ContinueWith", {
                    action_class.GetCompileTimeClass(),
                    scheduler_class.GetCompileTimeClass()
                });
                use_scheduler = continuation_method.IsValid();
            }
            if (!use_scheduler) {
                continuation_method = task_class.GetMethod("ContinueWith", {action_class.GetCompileTimeClass()});
            }

            if (!continuation_method.IsValid() || !continuation_method.GetInfo() || !continuation_method.GetInfo()->methodPointer) {
                if (scheduler_handle) BNM::FreeGCHandle(scheduler_handle);
                abort_task_await(task, state);
                state_out = nullptr;
                throw std::runtime_error("BNM::Task could not resolve Task.ContinueWith(Action<Task>)");
            }

            IL2CPP::Il2CppException* invoke_exception = nullptr;
            void* continuation_argument = continuation_root.instance;
            void* scheduler_argument = scheduler;
            void* arguments_with_scheduler[] = {&continuation_argument, &scheduler_argument};
            void* arguments_without_scheduler[] = {&continuation_argument};
            auto* continuation_task = (IL2CPP::Il2CppObject*)BNM::RuntimeInvoke(
                continuation_method.GetInfo(), task, use_scheduler ? arguments_with_scheduler : arguments_without_scheduler, &invoke_exception);
            if (scheduler_handle) BNM::FreeGCHandle(scheduler_handle);

            if (invoke_exception || !continuation_task) {
                abort_task_await(task, state);
                state_out = nullptr;
                throw std::runtime_error(invoke_exception ? "BNM::Task managed ContinueWith call threw an exception" : "BNM::Task failed to register its managed continuation");
            }

            uint8_t expected = 0;
            if (state->phase.compare_exchange_strong(expected, 1, std::memory_order_acq_rel)) return true;
            if (expected == 2) {
                destroy_task_await_state(state);
                state_out = nullptr;
                return false;
            }
            state_out = nullptr;
            return false;
        }
    }

    template<typename T>
    struct Task {
        IL2CPP::Il2CppObject *_instance = nullptr;

        constexpr Task() = default;
        constexpr Task(IL2CPP::Il2CppObject *instance) : _instance(instance) {}
        constexpr Task(std::nullptr_t) : _instance(nullptr) {}

        [[nodiscard]] inline bool IsValid() const noexcept {
            return _instance != nullptr && CheckForNull((void *)_instance);
        }

        [[nodiscard]] inline explicit operator bool() const noexcept { return IsValid(); }
        inline operator IL2CPP::Il2CppObject *() const noexcept { return _instance; }

        static inline BNM::Class StaticClass() {
            static auto genericClass = []() -> BNM::Class {
                auto baseGeneric = Detail::GetSystemGenericTaskClass();
                if constexpr (std::is_void_v<T>) {
                    return Detail::GetSystemTaskClass();
                } else {
                    return baseGeneric.GetGeneric({ Detail::TaskTypeResolver<T>::Get() });
                }
            }();
            return genericClass;
        }

        [[nodiscard]] inline bool IsCompleted() const {
            if (!IsValid()) return false;
            static auto prop = Detail::GetSystemTaskClass().GetProperty(BNM_OBFUSCATE("IsCompleted")).template cast<bool>();
            return prop[(void *)_instance].Get();
        }

        [[nodiscard]] inline bool IsFaulted() const {
            if (!IsValid()) return false;
            static auto prop = Detail::GetSystemTaskClass().GetProperty(BNM_OBFUSCATE("IsFaulted")).template cast<bool>();
            return prop[(void *)_instance].Get();
        }

        [[nodiscard]] inline bool IsCanceled() const {
            if (!IsValid()) return false;
            static auto prop = Detail::GetSystemTaskClass().GetProperty(BNM_OBFUSCATE("IsCanceled")).template cast<bool>();
            return prop[(void *)_instance].Get();
        }

        [[nodiscard]] inline bool IsCompletedSuccessfully() const {
            return IsCompleted() && !IsFaulted() && !IsCanceled();
        }

        [[nodiscard]] inline IL2CPP::Il2CppException *GetException() const {
            if (!IsValid()) return nullptr;
            static auto prop = Detail::GetSystemTaskClass().GetProperty(BNM_OBFUSCATE("Exception")).template cast<IL2CPP::Il2CppException *>();
            return prop[(void *)_instance].Get();
        }

        inline void Wait() const {
            if (!IsValid()) return;
            static auto method = Detail::GetSystemTaskClass().GetMethod(BNM_OBFUSCATE("Wait"), 0).template cast<void>();
            method[(void *)_instance]();
        }

        [[nodiscard]] inline T GetResult() const {
            if (!IsValid()) return T{};
            static auto prop = StaticClass().GetProperty(BNM_OBFUSCATE("Result")).template cast<T>();
            return prop[(void *)_instance].Get();
        }

        [[nodiscard]] inline T Result() const { return GetResult(); }

        [[nodiscard]] task_awaiter<T> operator co_await() const;

        template<typename Target>
        inline Target *As() const {
            if (!IsValid()) return nullptr;
            return (Target *)_instance;
        }

        template<typename Target>
        inline bool IsA() const {
            if (!IsValid()) return false;
            return BNM::IsA(_instance, Target::StaticClass());
        }
    };

    template<>
    struct Task<void> {
        IL2CPP::Il2CppObject *_instance = nullptr;

        constexpr Task() = default;
        constexpr Task(IL2CPP::Il2CppObject *instance) : _instance(instance) {}
        constexpr Task(std::nullptr_t) : _instance(nullptr) {}

        [[nodiscard]] inline bool IsValid() const noexcept {
            return _instance != nullptr && CheckForNull((void *)_instance);
        }

        [[nodiscard]] inline explicit operator bool() const noexcept { return IsValid(); }
        inline operator IL2CPP::Il2CppObject *() const noexcept { return _instance; }

        static inline BNM::Class StaticClass() {
            return Detail::GetSystemTaskClass();
        }

        [[nodiscard]] inline bool IsCompleted() const {
            if (!IsValid()) return false;
            static auto prop = Detail::GetSystemTaskClass().GetProperty(BNM_OBFUSCATE("IsCompleted")).template cast<bool>();
            return prop[(void *)_instance].Get();
        }

        [[nodiscard]] inline bool IsFaulted() const {
            if (!IsValid()) return false;
            static auto prop = Detail::GetSystemTaskClass().GetProperty(BNM_OBFUSCATE("IsFaulted")).template cast<bool>();
            return prop[(void *)_instance].Get();
        }

        [[nodiscard]] inline bool IsCanceled() const {
            if (!IsValid()) return false;
            static auto prop = Detail::GetSystemTaskClass().GetProperty(BNM_OBFUSCATE("IsCanceled")).template cast<bool>();
            return prop[(void *)_instance].Get();
        }

        [[nodiscard]] inline bool IsCompletedSuccessfully() const {
            return IsCompleted() && !IsFaulted() && !IsCanceled();
        }

        [[nodiscard]] inline IL2CPP::Il2CppException *GetException() const {
            if (!IsValid()) return nullptr;
            static auto prop = Detail::GetSystemTaskClass().GetProperty(BNM_OBFUSCATE("Exception")).template cast<IL2CPP::Il2CppException *>();
            return prop[(void *)_instance].Get();
        }

        inline void Wait() const {
            if (!IsValid()) return;
            static auto method = Detail::GetSystemTaskClass().GetMethod(BNM_OBFUSCATE("Wait"), 0).template cast<void>();
            method[(void *)_instance]();
        }

        [[nodiscard]] task_awaiter<void> operator co_await() const;

        template<typename Target>
        inline Target *As() const {
            if (!IsValid()) return nullptr;
            return (Target *)_instance;
        }

        template<typename Target>
        inline bool IsA() const {
            if (!IsValid()) return false;
            return BNM::IsA(_instance, Target::StaticClass());
        }
    };

    template<typename T>
    struct task_awaiter {
        IL2CPP::Il2CppObject* _instance{};
        Detail::task_await_state* _state{};

        explicit task_awaiter(IL2CPP::Il2CppObject* instance) : _instance(instance) {}
        task_awaiter(const task_awaiter&) = delete;
        task_awaiter& operator=(const task_awaiter&) = delete;
        task_awaiter(task_awaiter&& other) noexcept : _instance(other._instance), _state(std::exchange(other._state, nullptr)) {}

        ~task_awaiter() {
            auto* state = _state;
            _state = nullptr;
            if (!state) return;
            uint8_t expected = 1;
            if (state->phase.compare_exchange_strong(expected, 4, std::memory_order_acq_rel)) {
                void* task_handle = state->task_handle.exchange(nullptr, std::memory_order_acq_rel);
                if (task_handle) BNM::FreeGCHandle(task_handle);
                return;
            }
            expected = 0;
            if (state->phase.compare_exchange_strong(expected, 4, std::memory_order_acq_rel)) {
                void* task_handle = state->task_handle.exchange(nullptr, std::memory_order_acq_rel);
                if (task_handle) BNM::FreeGCHandle(task_handle);
            }
        }

        [[nodiscard]] bool await_ready() const {
            if (!_instance) return true;
            Task<T> task(_instance);
            return task.IsCompleted();
        }

        bool await_suspend(std::coroutine_handle<> handle) {
            Task<T> task(_instance);
            if (!task.IsValid()) throw std::runtime_error("BNM::Task cannot await an invalid managed task");
            if (task.IsCompleted()) return false;
            return Detail::register_task_continuation(_instance, handle, _state);
        }

        T await_resume() {
            if (!_instance) throw std::runtime_error("BNM::Task cannot read a null managed task");
            Detail::scoped_task_gc_handle task_handle(_instance);
            Task<T> task(_instance);
            if (!task.IsValid()) throw std::runtime_error("BNM::Task managed task is no longer valid");
            if (!task.IsCompleted()) throw std::runtime_error("BNM::Task continuation resumed before task completion");
            if (task.IsCanceled()) throw std::runtime_error("BNM::Task was canceled");
            if (task.IsFaulted()) throw std::runtime_error("BNM::Task faulted; inspect Task::GetException() for the managed exception");
            if constexpr (!std::is_void_v<T>) return task.GetResult();
        }
    };

    template<typename T>
    task_awaiter<T> Task<T>::operator co_await() const {
        return task_awaiter<T>(_instance);
    }

    inline task_awaiter<void> Task<void>::operator co_await() const {
        return task_awaiter<void>(_instance);
    }
}
