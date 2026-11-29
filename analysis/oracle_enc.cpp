// Dump HandshakePacketCrypt vtable and probe no-arg slots for key length / enc-code.
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
static HMODULE g_base;
static LONG WINAPI OnCrash(EXCEPTION_POINTERS*) { return EXCEPTION_CONTINUE_SEARCH; }
typedef void* (*Ctor)(void*);
int main() {
    g_base = LoadLibraryExA("C:\\serverside_re\\game\\analysis\\GameDaemon.oracle.dll", NULL, 0);
    if (!g_base) { printf("load failed %lu\n", GetLastError()); return 1; }
    SetUnhandledExceptionFilter(OnCrash);
    *(void**)((char*)g_base + 0xc27d00) = NULL;
    Ctor ctor = (Ctor)((char*)g_base + 0x546200);
    static unsigned char obj[0x1800];
    std::memset(obj, 0, sizeof(obj));
    void* o = NULL;
    printf("calling ctor\n"); fflush(stdout);
    __try { o = ctor(obj); }
    __except (EXCEPTION_EXECUTE_HANDLER) { printf("ctor exception %lx\n", GetExceptionCode()); }
    printf("HandshakePacketCrypt obj %p\n", o);
    if (!o) return 2;
    uint64_t* vt = *(uint64_t**)o;
    printf("vtable RVA %llx\n", (unsigned long long)(vt[0] - 0x7ff78b0c0000ULL));
    for (int i = 0; i < 24; ++i) {
        uint64_t rva = vt[i] - 0x7ff78b0c0000ULL;
        int ret = -999;
        __try {
            typedef int (*F0)(void*);
            F0 f = (F0)((char*)g_base + rva);
            ret = f(o);
        } __except (EXCEPTION_EXECUTE_HANDLER) { ret = -1; }
        printf("slot %2d rva=%07llx ret=%d\n", i, rva, ret);
        fflush(stdout);
    }
    return 0;
}
