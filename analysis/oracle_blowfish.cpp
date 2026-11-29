// Discover the original Blowfish vtable slots by calling them on a fresh object.
#include <windows.h>
#include <cstdio>
#include <cstdint>

static HMODULE g_base;
static uint64_t g_rip;
static LONG WINAPI OnCrash(EXCEPTION_POINTERS* ep) {
    g_rip = ep->ContextRecord->Rip;
    return EXCEPTION_CONTINUE_EXECUTION; // caller checks and aborts via flag
}
static volatile bool g_crashed = false;
static LONG WINAPI OnCrash2(EXCEPTION_POINTERS* ep) {
    g_crashed = true; g_rip = ep->ContextRecord->Rip;
    // Skip the faulting instruction crudely: advance RIP by 3 (typical call arg access)
    ep->ContextRecord->Rip += 3;
    return EXCEPTION_CONTINUE_EXECUTION;
}
typedef void* (*Factory)(void*, unsigned, int);
typedef void (*Fn3)(void*, void*, int);

int main() {
    SetUnhandledExceptionFilter(OnCrash2);
    g_base = LoadLibraryExA("C:\\serverside_re\\game\\analysis\\GameDaemon.oracle.dll", NULL, 0);
    if (!g_base) { printf("load failed %lu\n", GetLastError()); return 1; }
    Factory f = (Factory)((char*)g_base + 0x549bf0);
    unsigned char* obj = (unsigned char*)f(NULL, 0x1060, 2);
    printf("obj %p\n", (void*)obj);
    uint64_t* vt = *(uint64_t**)obj;
    auto fn = [&](int slot) -> uint64_t {
        uint64_t p = vt[slot];
        return p - 0x7ff78b0c0000ULL + (uint64_t)g_base;
    };
    unsigned char key[64]; for (int i = 0; i < 64; ++i) key[i] = (unsigned char)i;
    printf("initial P0 %08x\n", *(unsigned*)(obj + 0x14));
    for (int slot = 0; slot < 16; ++slot) {
        g_crashed = false;
        unsigned* p0before = (unsigned*)(obj + 0x14);
        unsigned before = *p0before;
        Fn3 call = (Fn3)fn(slot);
        call(obj, key, 64);
        unsigned after = *p0before;
        printf("slot %2d rva=%07llx -> P0 %08x -> %08x %s%s\n", slot,
               fn(slot) - (uint64_t)g_base, before, after,
               g_crashed ? "CRASH " : "", after != before ? "CHANGED" : "");
        fflush(stdout);
    }
    return 0;
}
