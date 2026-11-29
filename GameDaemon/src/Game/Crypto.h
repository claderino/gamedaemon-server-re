// GameDaemon reconstruction: the two ciphers recovered from the unpacked image.
// RSA private key blob at image RVA 0x591aa0: 4-byte bit count, 128-byte modulus,
// 4-byte bit count, 128-byte private exponent (all little-endian). Blowfish is the
// standard algorithm with its canonical pi tables (blowfish_tables.h).
#pragma once
#include <stdint.h>
#include <string>

namespace gamed {

class Blowfish {
public:
    Blowfish();
    void SetKey(const unsigned char* key, int bytes);
    void Encrypt(unsigned char* block) const;   // 8-byte ECB block
    void Decrypt(unsigned char* block) const;
private:
    void EncryptBlockSetup(unsigned int& l, unsigned int& r) const;
    unsigned int P_[18];
    unsigned int S_[1024];
};

// 1024-bit modular exponentiation recovered from HandshakePacketCrypt/RsaPrivate.
bool RsaDecrypt(const unsigned char* ciphertext, int bytes, unsigned char* out, int outBytes);
std::string CryptoSelfTest();   // returns a description of the self-test result

} // namespace gamed
