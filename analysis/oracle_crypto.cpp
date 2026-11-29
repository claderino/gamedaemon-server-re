// Call the ORIGINAL Blowfish factory in GameDaemon.oracle.dll and dump its vtable.
#include <windows.h>
#include <cstdio>
#include <cstdint>

static HMODULE g_base;
static LONG WINAPI OnCrash(EXCEPTION_POINTERS* ep) {
    printf("CRASH code=%lx rip=%p rva=%llx\n", ep->ExceptionRecord->ExceptionCode,
           ep->ContextRecord->Rip,
           (unsigned long long)((uint64_t)ep->ContextRecord->Rip - (uint64_t)g_base));
    fflush(stdout);
    return EXCEPTION_CONTINUE_SEARCH;
}

typedef void* (*Factory)(void*, unsigned, int);

int main() {
    SetUnhandledExceptionFilter(OnCrash);
    g_base = LoadLibraryExA("C:\\serverside_re\\game\\analysis\\GameDaemon.oracle.dll", NULL, 0);
    if (!g_base) { printf("LoadLibrary failed %lu\n", GetLastError()); return 1; }
    printf("base %p\n", (void*)g_base);
    Factory f = (Factory)((char*)g_base + 0x549bf0);
    void* obj = f(NULL, 0x1060, 2);
    printf("Blowfish object %p\n", obj);
    if (!obj) return 2;
    uint64_t* vt = *(uint64_t**)obj;
    printf("vtable %p (rva %llx)\n", (void*)vt, (unsigned long long)((uint64_t)vt - (uint64_t)g_base));
    for (int i = 0; i < 16; ++i) {
        uint64_t p = vt[i];
        printf("  slot[%2d] +0x%02x = %p  rva=%llx\n", i, i * 8, (void*)p,
               p ? (unsigned long long)(p - (uint64_t)g_base) : 0ULL);
    }
    fflush(stdout);
    return 0;
}
