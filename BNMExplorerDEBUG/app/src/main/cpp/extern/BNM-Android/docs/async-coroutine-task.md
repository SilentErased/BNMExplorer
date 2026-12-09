# Asynchronous, Coroutines & Tasks

BNM provides native C++20 support for Unity Coroutines (`IEnumerator`) and an awaitable wrapper for asynchronous C# `System.Threading.Tasks.Task<T>` and `Task`. `UniTask` is not implemented by this bridge.

---

## 1. Unity Coroutines (`BNM::Coroutine::IEnumerator`)

BNM allows you to write custom coroutines in C++ using C++20 `co_yield` that are pumped directly by Unity Engine's coroutine scheduler.

### A. Authoring Coroutine Functions
```cpp
#include <BNM/Coroutine.hpp>

// Define a C++20 coroutine returning BNM::Coroutine::IEnumerator
BNM::Coroutine::IEnumerator MyModCoroutine() {
    BNM_LOG_INFO("Coroutine Step 1: Starting");

    // 1. Wait for 2.0 seconds in Unity Engine
    co_yield BNM::Coroutine::WaitForSeconds(2.0f);

    BNM_LOG_INFO("Coroutine Step 2: 2 seconds elapsed");

    // 2. Wait for real-time seconds (ignores Time.timeScale)
    co_yield BNM::Coroutine::WaitForSecondsRealtime(1.0f);

    // 3. Wait for physics FixedUpdate step
    co_yield BNM::Coroutine::WaitForFixedUpdate();

    // 4. Wait until condition returns true
    co_yield BNM::Coroutine::WaitUntil([]() -> bool {
        return true; // Return custom condition
    });

    // 5. Wait while condition remains true
    co_yield BNM::Coroutine::WaitWhile([]() -> bool {
        return false;
    });

    // 6. Wait until end of rendered frame
    co_yield BNM::Coroutine::WaitForEndOfFrame();

    BNM_LOG_INFO("Coroutine Step 3: Finished!");
    co_return;
}
```

### B. Starting Coroutines on a `MonoBehaviour`
To pass the coroutine to Unity's `MonoBehaviour.StartCoroutine`, obtain the IL2CPP `IEnumerator *` object using `.Get()`, the call operator `()`, or implicit pointer conversion:

```cpp
void RunCoroutine(BNM::UnityEngine::MonoBehaviour *behaviour) {
    // 1. Using .Get()
    auto enumerator = MyModCoroutine().Get();
    behaviour->StartCoroutine(enumerator);

    // 2. Or using reflection StartCoroutine
    auto startCoroutineMethod = behaviour->GetClass().GetMethod("StartCoroutine", 1);
    startCoroutineMethod[behaviour](MyModCoroutine().Get());
}
```

### C. Typed `IEnumerator<T>` view
C# `System.Collections.Generic.IEnumerator<T>` maps to `BNM::Coroutine::Generic::IEnumerator<T>` - a typed view that derives from `BNM::Coroutine::IEnumerator` and adds no state of its own (the `T` is a compile-time tag):

```cpp
// Generated game bindings use it for IEnumerator<T> returns/parameters:
BNM::Coroutine::Generic::IEnumerator<BNM::IL2CPP::Il2CppObject> *e = gameObject->GetEnumerator();
behaviour->StartCoroutine(e);   // any Coroutine::* pointer is a valid IL2CPP IEnumerator
```

---

## 2. C++20 Task Bridge (`BNM::Task<T>`)

`BNM::Task<T>` wraps an existing managed `System.Threading.Tasks.Task<T>`, and `BNM::Task<void>` wraps `System.Threading.Tasks.Task`. The wrapper is an awaitable value, not a C++ coroutine return type. Use it with a C++20 coroutine type whose `promise_type` permits arbitrary awaitables. `BNM::Coroutine::IEnumerator` currently deletes `await_transform`, so it cannot directly `co_await` this wrapper.

### A. Awaiting a managed Task

```cpp
#include <BNM/Task.hpp>

NativeCoroutine DownloadPlayerDataAsync(int playerId) {
    auto task_object = BNM::Class("Game.Net", "NetworkManager")
        .GetMethod("FetchPlayerAsync", 1)
        .cast<BNM::IL2CPP::Il2CppObject *>()(playerId);

    BNM::Task<BNM::IL2CPP::Il2CppObject *> task(task_object);
    BNM::IL2CPP::Il2CppObject *player_data = co_await task;
    BNM_LOG_INFO("Task completed: %p", player_data);
}
```

`NativeCoroutine` above represents an application-defined C++20 coroutine return type with a compatible `promise_type`; it is not supplied by `BNM::Task`.

The bridge registers a managed `ContinueWith(Action<Task>)` continuation instead of spinning on `IsCompleted()`. When the current managed `SynchronizationContext` can provide a `TaskScheduler`, the continuation uses it. Otherwise it falls back to the one-argument `ContinueWith` overload, which may resume on a worker thread. Do not assume Unity API calls are safe from that fallback thread; marshal Unity work to the main thread when needed.

A faulted or canceled task causes `co_await` to throw `std::runtime_error`. For fault details, inspect the managed exception using `Task::GetException()` before awaiting or retain the managed task reference for diagnostics.

### B. Polling and result inspection

```cpp
BNM::Task<int> task = ...;

if (task.IsCompleted()) {
    if (task.IsCompletedSuccessfully()) {
        int result = task.GetResult();
        BNM_LOG_INFO("Task result: %d", result);
    } else if (task.IsFaulted()) {
        auto exception = task.GetException();
        BNM_LOG_ERR("Task failed with exception: %p", exception);
    } else if (task.IsCanceled()) {
        BNM_LOG_WARN("Task was canceled.");
    }
}
```

`IsCompleted()`, `IsFaulted()`, `IsCanceled()` and `IsCompletedSuccessfully()` are non-blocking status checks. `GetResult()` and `Wait()` are synchronous operations and can block the calling thread; avoid calling them on Unity's main thread while the task is incomplete.

---
