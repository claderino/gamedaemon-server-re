// BloodLib - the configuration definitions of market_readerd (original: the table next to
// DaemonConfig.cpp). Five group headers (offset -1) and ten options; the packed config prefix
// is 0x34 bytes.  Field order is the original XmlConfigDef binary layout.
#include "BloodLib.h"
#include "Daemon.h"
#include <stddef.h>

SOURCE_FILE("ConfigOptions.cpp");

namespace blood {

static_assert(offsetof(XmlConfigDef, offset) == 0x00, "XmlConfigDef ABI");
static_assert(offsetof(XmlConfigDef, name) == 0x08, "XmlConfigDef ABI");
static_assert(offsetof(XmlConfigDef, type) == 0x10, "XmlConfigDef ABI");
static_assert(offsetof(XmlConfigDef, flags) == 0x14, "XmlConfigDef ABI");
static_assert(offsetof(XmlConfigDef, description) == 0x20, "XmlConfigDef ABI");
static_assert(sizeof(XmlConfigDef) == 0x28, "XmlConfigDef ABI");

const XmlConfigDef kDaemonConfigDefs[23] = {
    { -1, L"", 0, 0, NULL, L"path" },
    {  0x00, L"root-path", 7, 1, NULL, L"full root path" },
    {  0x08, L"log-path", 7, 1, NULL, L"full log path" },
    {  0x10, L"config-path", 7, 1, NULL, L"full config path" },
    { -1, L"", 0, 0, NULL, L"certification" },
    {  0x18, L"cert-file", 8, 1, NULL, L"certification file path" },
    { -1, L"", 0, 0, NULL, L"system configuration" },
    {  0x20, L"worker-thread", 1, 0, NULL, L"0 is system recommend" },
    {  0x24, L"max-agent-session-count", 1, 0, NULL, L"0 is default" },
    {  0x28, L"max-world-session-count", 1, 0, L"100", L"0 is default" },
    {  0x2c, L"dump-type", 1, 0, L"2", L"0: no dump, 1: minimal dump(default), 2: full dump" },
    {  0x30, L"relay-timeout-interval", 1, 0, L"15", L"relay timeout interval(sec). default = 15" },
    {  0x34, L"ping-interval", 1, 0, L"60", L"ping interval with cached(sec). default = 60" },
    {  0x38, L"delivery-retry-interval", 1, 0, L"5", L"delivery retry interval(sec). default = 5" },
    { -1, L"", 0, 0, NULL, L"network configuration" },
    {  0x3c, L"agent-listen-port", 1, 0, L"20500", L"agent listen port" },
    {  0x40, L"world-listen-port", 1, 0, L"20501", L"world listen port" },
    {  0x44, L"manage-port", 1, 0, L"30500", L"daemon debug port" },
    { -1, L"", 0, 0, NULL, L"cachegate configuration" },
    {  0x48, L"cachegate-ip-address", 6, 0, L"127.0.0.1", L"cachegate ip address" },
    {  0x50, L"cachegate_listen-port", 1, 0, L"20800", L"cachegate listen port" },
    { -1, L"", 0, 0, NULL, L"economy service configuration" },
    {  0x54, L"service-world-id", 1, 1, L"10010", L"service world id" },
};

} // namespace blood
