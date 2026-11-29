// Call the ORIGINAL ComposeFormatV (RVA 0x531400) on the hello-ack format "hb".
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstring>

static HMODULE g_base;
typedef uint64_t (*ComposeFn)(void*, unsigned, const char*, uint64_t, void*);

int main() {
    g_base = LoadLibraryExA("C:\\serverside_re\\game\\analysis\\GameDaemon.oracle.dll", NULL, 0);
    if (!g_base) { printf("load failed %lu\n", GetLastError()); return 1; }
    *(void**)((char*)g_base + 0xc27d00) = NULL; // disable log
    ComposeFn f = (ComposeFn)((char*)g_base + 0x531400);
    unsigned char key[64]; for (int i = 0; i < 64; ++i) key[i] = (unsigned char)i;
    void* args[3] = {(void*)(uint64_t)9, key, (void*)(uint64_t)64};
    unsigned char dest[128]; std::memset(dest, 0xCC, sizeof(dest));
    uint64_t r = f(dest, sizeof(dest), "hb", (uint64_t)-1, args);
    printf("compose returned %llu bytes: ", (unsigned long long)r);
    for (unsigned i = 0; i < (unsigned)r && i < 128; ++i) printf("%02x", dest[i]);
    printf("\n");
    fflush(stdout);
    return 0;
}
