#include "vstdlib/coroutine.h"
#include "tier0/dbg.h"
#include <sys/mman.h>
#include <unistd.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <memory>
#include <unordered_map>

#ifdef DBGFLAG_VALIDATE
#error Android coroutine validator integration is not implemented
#endif

struct CoroutineContext
{
    uint64_t registers[12];
    uint64_t sp;
    uint64_t floating[8];
    uint64_t fpcr, fpsr;
};
static_assert(__builtin_offsetof(CoroutineContext, sp) == 96 && __builtin_offsetof(CoroutineContext, fpcr) == 168, "Assembly context layout");
extern "C" void Portal2CoroutineSwitch(CoroutineContext *, const CoroutineContext *);
extern "C" void Portal2CoroutineEntry();
struct AndroidCoroutine
{
    CoroutineContext context = {};
    CoroutineFunc_t function;
    void *parameter;
    void *mapping = MAP_FAILED;
    size_t mappingSize = 0;
    uintptr_t stackTop;
    HCoroutine handle;
    AndroidCoroutine *caller = nullptr;
    bool active = false, finished = false, debug = false;
    const char *debugMessage = nullptr;
    ~AndroidCoroutine() { if (mapping != MAP_FAILED) munmap(mapping, mappingSize); }
};
struct AndroidCoroutineManager
{
    CoroutineContext main = {};
    AndroidCoroutine *current = nullptr;
    uint32_t next = 1;
    std::unordered_map<HCoroutine, std::unique_ptr<AndroidCoroutine>> routines;
};
static thread_local std::unique_ptr<AndroidCoroutineManager> manager;
static AndroidCoroutineManager &Manager()
{
    if (!manager) manager.reset(new AndroidCoroutineManager);
    return *manager;
}
static AndroidCoroutine &Find(HCoroutine handle)
{
    auto &m = Manager();
    auto it = m.routines.find(handle);
    if (it == m.routines.end()) { Error("Invalid coroutine %d\n", handle); abort(); }
    return *it->second;
}
static void ReturnToCaller(AndroidCoroutine &routine)
{
    auto &m = Manager();
    m.current = routine.caller;
    Portal2CoroutineSwitch(&routine.context, routine.caller ? &routine.caller->context : &m.main);
}
static void DebugRequests(AndroidCoroutine &routine)
{
    while (routine.debug)
    {
        routine.debug = false;
        if (routine.debugMessage) { Warning("Coroutine: %s\n", routine.debugMessage); }
        DebuggerBreak();
        ReturnToCaller(routine);
    }
}
extern "C" __attribute__((visibility("hidden"), noreturn)) void Portal2CoroutineRun(AndroidCoroutine *routine)
{
    DebugRequests(*routine);
    routine->function(routine->parameter);
    routine->finished = true;
    ReturnToCaller(*routine);
    abort();
}
HCoroutine Coroutine_Create(CoroutineFunc_t function, void *parameter)
{
    if (!function) { Error("Null coroutine function\n"); abort(); }
    auto &m = Manager();
    if (m.next > INT32_MAX) { Error("Coroutine handles exhausted\n"); abort(); }
    auto routine = std::make_unique<AndroidCoroutine>();
    routine->function = function; routine->parameter = parameter;
    routine->handle = static_cast<HCoroutine>(m.next++);
    const size_t page = static_cast<size_t>(sysconf(_SC_PAGESIZE));
    const size_t stackSize = 1024 * 1024;
    routine->mappingSize = stackSize + 2 * page;
    routine->mapping = mmap(nullptr, routine->mappingSize, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (routine->mapping == MAP_FAILED || mprotect(static_cast<char *>(routine->mapping) + page, stackSize, PROT_READ | PROT_WRITE))
    { Error("Cannot allocate coroutine stack\n"); abort(); }
    routine->stackTop = reinterpret_cast<uintptr_t>(routine->mapping) + page + stackSize;
    routine->context.sp = routine->stackTop;
    routine->context.registers[0] = reinterpret_cast<uintptr_t>(routine.get());
    routine->context.registers[11] = reinterpret_cast<uintptr_t>(&Portal2CoroutineEntry);
    __asm__ __volatile__("mrs %0, fpcr" : "=r"(routine->context.fpcr));
    __asm__ __volatile__("mrs %0, fpsr" : "=r"(routine->context.fpsr));
    HCoroutine handle = routine->handle;
    m.routines.emplace(handle, std::move(routine));
    return handle;
}
bool Coroutine_Continue(HCoroutine handle, const char *)
{
    auto &m = Manager(); auto &routine = Find(handle);
    if (routine.active) { Error("Coroutine already active\n"); abort(); }
    routine.caller = m.current; routine.active = true; m.current = &routine;
    Portal2CoroutineSwitch(routine.caller ? &routine.caller->context : &m.main, &routine.context);
    m.current = routine.caller; routine.active = false;
    if (routine.finished) { m.routines.erase(handle); return false; }
    return true;
}
void Coroutine_YieldToMain()
{
    auto &m = Manager();
    if (!m.current) { Error("Coroutine yield outside coroutine\n"); abort(); }
    AndroidCoroutine &routine = *m.current;
    ReturnToCaller(routine);
    DebugRequests(routine);
}
void Coroutine_Cancel(HCoroutine handle)
{
    auto &routine = Find(handle);
    if (routine.active) { Error("Cannot cancel active coroutine\n"); abort(); }
    Manager().routines.erase(handle);
}
bool Coroutine_IsActive() { return manager && manager->current; }
HCoroutine Coroutine_GetCurrentlyActive() { return Coroutine_IsActive() ? manager->current->handle : -1; }
void Coroutine_DebugBreak(HCoroutine handle)
{
    Find(handle).debug = true; Find(handle).debugMessage = nullptr; Coroutine_Continue(handle);
}
void Coroutine_DebugAssert(HCoroutine handle, const char *message)
{
    Find(handle).debug = true; Find(handle).debugMessage = message; Coroutine_Continue(handle);
}
void Coroutine_ReleaseThreadMemory()
{
    if (Coroutine_IsActive()) { Error("Cannot release active coroutine stacks\n"); abort(); }
    manager.reset();
}
size_t Coroutine_GetStackDepth()
{
    if (!Coroutine_IsActive()) return 0;
    uintptr_t sp; __asm__ __volatile__("mov %0, sp" : "=r"(sp));
    return manager->current->stackTop - sp;
}
void Coroutine_ValidateGlobals(CValidator &) {}
static void TestRoutine(void *parameter)
{
    int *state = static_cast<int *>(parameter);
    *state = 1; Coroutine_YieldToMain(); *state = 2;
}
bool Coroutine_Test()
{
    int state = 0; HCoroutine handle = Coroutine_Create(TestRoutine, &state);
    if (!Coroutine_Continue(handle) || state != 1) return false;
    return !Coroutine_Continue(handle) && state == 2;
}
