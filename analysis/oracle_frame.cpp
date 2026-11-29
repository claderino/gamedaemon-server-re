// Spy on the ORIGINAL PacketBuffer encryption/send path (RVA 0x52F4D0) by
// supplying fake crypt/send vtables and a fake session object.
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstring>

static HMODULE g_base;
static LONG WINAPI OnCrash(EXCEPTION_POINTERS* ep) {
    printf("CRASH code=%lx rip=%p rva=%llx\n", ep->ExceptionRecord->ExceptionCode,
           ep->ContextRecord->Rip,
           (unsigned long long)((uint64_t)ep->ContextRecord->Rip - (uint64_t)g_base));
    fflush(stdout);
    return EXCEPTION_CONTINUE_SEARCH;
}

// vtable slot 8 of HandshakePacketCrypt: (obj, data, int* len, out)
static int __fastcall EncryptSpy(void*, unsigned char* data, int* len, void* outMode) {
    printf("ENCRYPT len=%d data=", *len);
    for (int i = 0; i < *len; ++i) printf("%02x", data[i]);
    printf("\n");
    fflush(stdout);
    // Simulate a successful cipher that pads to 8 and returns enc-code 0x41.
    *len = (*len + 7) & ~7;
    *(unsigned char*)outMode = 0x41;
    return 0;
}
// vtable slot 0x20 of the send manager: (obj, buffer, unsigned* outlen, unsigned size, unsigned mode)
static int __fastcall SendSpy(void*, unsigned char* buf, unsigned* outlen, unsigned size, unsigned mode) {
    printf("SEND outlen=%u size=%u mode=%u buf=", *outlen, size, mode);
    for (int i = 0; i < 24 && i < size; ++i) printf("%02x", buf[i]);
    printf("\n");
    fflush(stdout);
    return 0;
}

int main() {
    SetUnhandledExceptionFilter(OnCrash);
    g_base = LoadLibraryExA("C:\\serverside_re\\game\\analysis\\GameDaemon.oracle.dll", NULL, 0);
    if (!g_base) { printf("load failed %lu\n", GetLastError()); return 1; }
    printf("base %p\n", (void*)g_base);
    // Disable the original's log singleton so its LogWrite calls become no-ops.
    *(void**)((char*)g_base + 0xc27d00) = NULL;

    // The original calls [cryptVt+8] and [sendVt+0x20] (resolved from the
    // vtable pointer itself, i.e. element 1 and element 4).
    uint64_t cryptVt[16] = {}; cryptVt[1] = (uint64_t)&EncryptSpy;
    uint64_t sendVt[16] = {};  sendVt[4] = (uint64_t)&SendSpy;
    uint64_t cryptObj[2] = {(uint64_t)cryptVt, 0};
    uint64_t sendObj[2] = {(uint64_t)sendVt, 0};

    unsigned char session[0x1000];
    std::memset(session, 0, sizeof(session));
    unsigned char payload[8] = {0x02, 0x00, 0x09, 0x00, 0x04, 0x00, 0x01, 0x02};
    std::memcpy(session + 0x22, payload, sizeof(payload));
    *(uint16_t*)(session + 0x20) = (uint16_t)(sizeof(payload) + 2);

    typedef int (*EncryptFn)(void*, void*, void*);
    EncryptFn f = (EncryptFn)((char*)g_base + 0x5324d0);
    printf("calling original encrypt/send path\n"); fflush(stdout);
    int r = -1;
    __try { r = f(session, sendObj, cryptObj); }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        printf("SEH exception %lx\n", GetExceptionCode());
    }
    printf("return %d\n", r);
    fflush(stdout);
    return 0;
}
