#include "Crypto.h"
#include "blowfish_tables.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace gamed {

// --------------------------------------------------------------------------- Blowfish
static inline unsigned int F(const unsigned int* S, unsigned int x) {
    unsigned int a = (x >> 24) & 0xff;
    unsigned int b = (x >> 16) & 0xff;
    unsigned int c = (x >> 8) & 0xff;
    unsigned int d = x & 0xff;
    return ((S[a] + S[256 + b]) ^ S[512 + c]) + S[768 + d];
}

Blowfish::Blowfish() {
    std::memcpy(P_, kBlowfishP, sizeof(P_));
    std::memcpy(S_, kBlowfishS, sizeof(S_));
}

void Blowfish::SetKey(const unsigned char* key, int bytes) {
    if (bytes <= 0) bytes = 1;
    for (int i = 0; i < 18; ++i) {
        unsigned int k = 0;
        for (int j = 0; j < 4; ++j)
            k = (k << 8) | key[(i * 4 + j) % bytes];
        P_[i] ^= k;
    }
    unsigned int l = 0, r = 0;
    for (int i = 0; i < 18; i += 2) {
        EncryptBlockSetup(l, r);
        P_[i] = l; P_[i + 1] = r;
    }
    for (int i = 0; i < 1024; i += 2) {
        EncryptBlockSetup(l, r);
        S_[i] = l; S_[i + 1] = r;
    }
}

// The key-schedule loop needs the *current* state, so factor the block cipher into a
// private helper (declared here to avoid exposing it in the header).
void Blowfish::EncryptBlockSetup(unsigned int& l, unsigned int& r) const {
    for (int i = 0; i < 16; ++i) {
        l ^= P_[i];
        r ^= F(S_, l);
        std::swap(l, r);
    }
    std::swap(l, r);
    r ^= P_[16];
    l ^= P_[17];
}

void Blowfish::Encrypt(unsigned char* block) const {
    unsigned int l, r;
    std::memcpy(&l, block, 4);
    std::memcpy(&r, block + 4, 4);
    // image byte order is little-endian on x64
    for (int i = 0; i < 16; ++i) {
        l ^= P_[i];
        r ^= F(S_, l);
        std::swap(l, r);
    }
    std::swap(l, r);
    r ^= P_[16];
    l ^= P_[17];
    std::memcpy(block, &l, 4);
    std::memcpy(block + 4, &r, 4);
}

void Blowfish::Decrypt(unsigned char* block) const {
    unsigned int l, r;
    std::memcpy(&l, block, 4);
    std::memcpy(&r, block + 4, 4);
    for (int i = 17; i > 1; --i) {
        l ^= P_[i];
        r ^= F(S_, l);
        std::swap(l, r);
    }
    std::swap(l, r);
    r ^= P_[1];
    l ^= P_[0];
    std::memcpy(block, &l, 4);
    std::memcpy(block + 4, &r, 4);
}

// --------------------------------------------------------------------------- RSA
struct Big {
    static const int N = 40;
    unsigned int v[N];
    Big() { std::memset(v, 0, sizeof(v)); }
};

static void FromLe(Big& out, const unsigned char* p, int bytes) {
    for (int i = 0; i < bytes && i < Big::N * 4; ++i)
        out.v[i >> 2] |= (unsigned int)p[i] << ((i & 3) * 8);
}

static void FromBe(Big& out, const unsigned char* p, int bytes) {
    for (int i = 0; i < bytes && i < Big::N * 4; ++i)
        out.v[i >> 2] |= (unsigned int)p[bytes - 1 - i] << ((i & 3) * 8);
}

static int Cmp(const Big& a, const Big& b) {
    for (int i = Big::N - 1; i >= 0; --i) {
        if (a.v[i] > b.v[i]) return 1;
        if (a.v[i] < b.v[i]) return -1;
    }
    return 0;
}

static void Add(Big& a, const Big& b) {
    unsigned long long carry = 0;
    for (int i = 0; i < Big::N; ++i) {
        unsigned long long t = (unsigned long long)a.v[i] + b.v[i] + carry;
        a.v[i] = (unsigned int)t;
        carry = t >> 32;
    }
}

static void Sub(Big& a, const Big& b) {   // a >= b
    unsigned long long borrow = 0;
    for (int i = 0; i < Big::N; ++i) {
        unsigned long long t = (unsigned long long)a.v[i] - b.v[i] - borrow;
        a.v[i] = (unsigned int)t;
        borrow = (t >> 63) ? 1 : 0;
    }
}

static void Shl1(Big& a) {
    unsigned int carry = 0;
    for (int i = 0; i < Big::N; ++i) {
        unsigned int next = a.v[i] >> 31;
        a.v[i] = (a.v[i] << 1) | carry;
        carry = next;
    }
}

static void MulMod(const Big& a, const Big& b, const Big& n, Big& out) {
    Big res, acc = a, tmp;
    for (int i = 0; i < Big::N; ++i) {
        unsigned int w = b.v[i];
        for (int bit = 0; bit < 32; ++bit) {
            if (w & 1u) {
                tmp = res; Add(tmp, acc);
                if (Cmp(tmp, n) >= 0) Sub(tmp, n);
                res = tmp;
            }
            w >>= 1;
            tmp = acc; Shl1(tmp);
            if (Cmp(tmp, n) >= 0) Sub(tmp, n);
            acc = tmp;
        }
    }
    out = res;
}

static bool IsSet(const Big& a, int bit) {
    return (a.v[bit >> 5] >> (bit & 31)) & 1u;
}

static void PowMod(Big base, const Big& exp, const Big& n, Big& out) {
    Big one; one.v[0] = 1;
    out = one;
    int top = Big::N * 32 - 1;
    while (top >= 0 && !IsSet(exp, top)) --top;
    for (int i = top; i >= 0; --i) {
        Big t; MulMod(out, out, n, t); out = t;
        if (IsSet(exp, i)) { MulMod(out, base, n, t); out = t; }
    }
}

bool RsaDecrypt(const unsigned char* ciphertext, int bytes, unsigned char* out, int outBytes) {
    static const unsigned char blob[264] = {
        // Filled at build time from analysis/rsa_blob.h (generated from the dump).
#include "rsa_blob.h"
    };
    Big n, d, c, r;
    FromLe(n, blob + 4, 128);
    FromLe(d, blob + 0x88, 128);
    FromBe(c, ciphertext, std::min(bytes, 128));
    PowMod(c, d, n, r);
    // Emit the low outBytes in big-endian order (the client key is a big-endian integer).
    for (int i = 0; i < outBytes && i < Big::N * 4; ++i) {
        int limb = (outBytes - 1 - i) >> 2;
        int shift = ((outBytes - 1 - i) & 3) * 8;
        out[i] = (unsigned char)(r.v[limb] >> shift);
    }
    return true;
}

std::string CryptoSelfTest() {
    static const unsigned char ct[128] = {
        0x2e, 0x7e, 0xbd, 0xb1, 0xe8, 0xaa, 0xa9, 0x79, 0xa7, 0x2b, 0x1d, 0xf3,
        0x0d, 0xdc, 0x59, 0xba, 0x0f, 0x6e, 0x84, 0x21, 0xab, 0x20, 0xbe, 0xb7,
        0x7b, 0xbf, 0xe9, 0x3e, 0x04, 0x20, 0x1f, 0x2f, 0xe3, 0xdc, 0xad, 0xbb,
        0x81, 0x79, 0x1a, 0xac, 0x23, 0xec, 0x33, 0x6d, 0xde, 0x4a, 0xe1, 0x3c,
        0xc1, 0x18, 0x89, 0x4a, 0x27, 0x22, 0xb4, 0xf4, 0x22, 0xb1, 0xe8, 0x96,
        0x80, 0x1b, 0x07, 0x9a, 0xff, 0x64, 0x86, 0xfe, 0x53, 0xff, 0xef, 0x20,
        0x1e, 0xe2, 0xc2, 0x2f, 0xf7, 0xfe, 0x85, 0x91, 0xdf, 0x17, 0x42, 0x2f,
        0x50, 0x11, 0xdd, 0xa5, 0xe4, 0x11, 0x6a, 0x5d, 0xc3, 0x8d, 0x7c, 0xcc,
        0x67, 0xdd, 0x0e, 0x0a, 0x53, 0x28, 0x5b, 0x44, 0x3f, 0x61, 0x0b, 0x08,
        0x80, 0xad, 0x2b, 0x00, 0xae, 0xeb, 0xa6, 0xcd, 0x20, 0x35, 0x99, 0xb0,
        0x47, 0x9a, 0xeb, 0xb7, 0x03, 0xb3, 0x98, 0xd8,
    };
    unsigned char key[64];
    RsaDecrypt(ct, 128, key, 64);
    bool ok = true;
    for (int i = 0; i < 64; ++i) if (key[i] != (unsigned char)i) ok = false;
    Blowfish bf; bf.SetKey(key, 64);
    unsigned char block[8] = {0,1,2,3,4,5,6,7};
    bf.Encrypt(block); bf.Decrypt(block);
    bool bfOk = true;
    for (int i = 0; i < 8; ++i) if (block[i] != (unsigned char)i) bfOk = false;
    return ok && bfOk ? "RSA+Blowfish self-test PASS" : "RSA+Blowfish self-test FAIL";
}

} // namespace gamed
