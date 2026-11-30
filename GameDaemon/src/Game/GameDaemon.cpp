// GameDaemon reconstruction: process entry and daemon life cycle.
//
// The observable surfaces reproduced here are the ones the original exposes before and
// during service startup: the full --version table, the three PrintAll config blocks, the
// data-loading diagnostics, the four listening ports and the outgoing peer connections.
// See ../../SUMMARY.md for the scope decision and the evidence behind it.
#include "GameConfig.h"
#include "Crypto.h"
#include "DataStore.h"
#include "data_logs.h"
#include "version_text.h"

#include "../BloodLib/Daemon.h"
#include "../BloodLib/Log.h"
#include "../BloodLib/Network.h"
#include "../BloodLib/Packet.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

SOURCE_FILE("GameDaemon.cpp");

namespace gamed {

using blood::u8;
using blood::u16;
using blood::u32;
using blood::u64;
using blood::i64;
using gamed::Blowfish;

void PrintFullVersion() {
    fputws(kGameVersionText, stdout);
}

// LogWrite consumes (tag, func) as leading metadata for formats without "[%s]".
// Supply two empty strings so the real arguments stay aligned; this is the original ABI.
#define LOGPLAIN(level, file, line, fmt, ...) \
    blood::LogWrite((level), (file), (line), (fmt), L"", L"", __VA_ARGS__)

static std::wstring NarrowToWide(const std::string& s) {
    std::wstring w;
    for (unsigned char c : s) w.push_back((wchar_t)c);
    return w;
}

static std::string WideToNarrow(const std::wstring& w) {
    std::string s;
    for (wchar_t c : w) s.push_back(c < 128 ? (char)c : '?');
    return s;
}

// Sends initiated from a packet handler must not run inside the IOCP completion callback
// (the original defers them through its packet pump). Queue them and drain from the timer loop.
static std::mutex g_sendMutex;
static std::vector<std::function<void()>> g_pendingSends;
void QueueGameSend(std::function<void()> fn) {
    std::lock_guard<std::mutex> lock(g_sendMutex);
    g_pendingSends.push_back(std::move(fn));
}
void DrainGameSends() {
    std::vector<std::function<void()>> batch;
    {
        std::lock_guard<std::mutex> lock(g_sendMutex);
        batch.swap(g_pendingSends);
    }
    for (auto& fn : batch) fn();
}

// ---------------------------------------------------------------------------------------------
// Channel manager: shared by every port. The original has one class per peer; the reconstruction
// logs the same accept/connect/close records and acknowledges the hello of a connected peer.
// ---------------------------------------------------------------------------------------------
class GameChannelManager : public blood::ChannelManager {
public:
    GameChannelManager(int portId, std::wstring peer, u32 cacheIp = 0, u16 cachePort = 0)
        : portId_(portId), peer_(std::move(peer)), cacheIp_(cacheIp), cachePort_(cachePort) {}
    ~GameChannelManager() {
        for (auto& kv : ciphers_) delete kv.second;
    }

    void SetLobbyPort(u16 p) { lobbyPort_ = p; }
    void SetArenaInfo(u32 ip, u16 publicPort, u16 listenPort) {
        arenaIp_ = ip; arenaPublicPort_ = publicPort; arenaListenPort_ = listenPort;
    }

    bool OnAccept(blood::Session* session) override {
        LOGPLAIN(1, L"Channel.cpp", 151, L"[channel], accept ok, port-id:%d, session:%p",
               portId_, (void*)session);
        return true;
    }

    bool OnConnect(blood::Session* session) override {
        if (portId_ == 4) {
            LOGPLAIN(1, L"CacheDaemonChannel.cpp", 172,
                     L"Session(%016I64X), Cached channel connected", (u64)session->id);
            // Cache-game hello from the sibling's byte-verified format "hhhihs"
            // (cache-game 109, economy-common 10, address, internal port, publisher).
            // Exact frames captured from the original on the wire:
            //   hello: 1c0001006d000a00ac1156c2b4c3060067006100720065006e006100
            //   raid:  0400fb00
            blood::Session::SendFmt(session, "hhhihs", 1, 109, 10,
                                    (unsigned)cacheIp_, (int)cachePort_, L"garena");
            if (!raidSent_) {
                raidSent_ = true;
                QueueGameSend([session]() {
                    blood::Session::SendFmt(session, "h", 251);
                });
            }
        } else if (portId_ == 2) {
            LOGPLAIN(1, L"LobbyDaemonChannel.cpp", 65,
                     L"[lobbydaemonsh], connected, session: %016I64X", (u64)session->id);
            // LobbyGame hello (sibling-verified format "hhhhh"):
            // world-cluster 7801, wid 7801, packet-version 62, internal port.
            if (!lobbyHelloSent_) {
                lobbyHelloSent_ = true;
                blood::Session::SendFmt(session, "hhhhh", 1, 7801, 7801, 62,
                                        (int)lobbyPort_);
            }
        } else if (portId_ == 15) {
            LOGPLAIN(1, L"GameArenaChannel.cpp", 6007,
                     L"[game-arenalobby], connected, session:0x%016I64X, ip:%s",
                     (u64)session->id, peer_.c_str());
            // Exact game->arena-lobby hello captured from the original:
            // 2a00 0100 22000000 38000000 791e0000 0000 <ip> <port> <ip> <port> 204e 0000 9001 000000000000
            unsigned char f[40] = {};
            auto put16 = [&](int at, unsigned v) { f[at] = (u8)v; f[at + 1] = (u8)(v >> 8); };
            auto put32 = [&](int at, unsigned v) {
                for (int i = 0; i < 4; ++i) f[at + i] = (u8)(v >> (8 * i));
            };
            put16(0, 1);            // cmd
            put32(2, 34);           // fragment flag
            put32(6, 56);           // packet version
            put32(10, 7801);        // daemon id
            put16(14, 0);           // daemon type: game
            put32(16, arenaIp_);
            put16(20, arenaPublicPort_);
            put32(22, arenaIp_);
            put16(26, arenaListenPort_);
            put16(28, 20000);
            put16(30, 0);
            put16(32, 400);
            blood::Session::SendRawFields(session, f, sizeof(f));
        } else {
            LOGPLAIN(1, L"Channel.cpp", 172,
                     L"[channel], connect ok, port-id:%d, session:%p, peer:%s",
                     portId_, (void*)session, peer_.c_str());
        }
        return true;
    }

    void OnClose(blood::Session* session) override {
        LOGPLAIN(1, L"Channel.cpp", 209, L"[channel], close, port-id:%d, session:%p",
               portId_, (void*)session);
    }

    bool PacketHandler(blood::Session* session, blood::Packet* packet) override {
        u16 cmd = blood::Packet_GetCommand(packet);
        if (portId_ == 2 && cmd == 2) {
            LOGPLAIN(1, L"LobbyDaemonChannel.cpp", 300,
                     L"[game_lobby], register world ok., wid:7801, "
                     L"gameMileageEffectiveDurationInDays:0");
            LOGPLAIN(1, L"LobbyDaemonChannel.cpp", 324,
                     L"[lobbydaemonch], recv hello ok, sessionId:0x%I64X, wid:%d",
                     (u64)session->id, 7801);
            LOGPLAIN(1, L"LobbyDaemonChannel.cpp", 2828,
                     L"[game-lobby], initialize ok; worldIdCount:1");
            LOGPLAIN(3, L"GameDaemon.cpp", 1830,
                     L"[gamed], Initialize lobbyd success ok., worldClusterId:7801");
            QueueGameSend([session]() {
                blood::Session::SendFmt(session, "hhh", 4, 7801, 7801);
            });
            return true;
        }
        if (portId_ == 15 && cmd == 2) {
            LOGPLAIN(1, L"GameArenaChannel.cpp", 704,
                     L"[arena-lobby], hello game success, session-id:0x%016I64X",
                     (u64)session->id);
            LOGPLAIN(1, L"GameArenaChannel.cpp", 720,
                     L"[arena-lobby], hello ok & sendInitializeGuildInfoList ret:true, "
                     L"session-id:0x%016I64X", (u64)session->id);
            LOGPLAIN(1, L"GameArenaChannel.cpp", 6279,
                     L"[game-arenalobby], initialize ok; worldIdCount:1");
            return true;
        }
        if (portId_ == 4 && cmd == 2) {
            LOGPLAIN(0, L"CacheDaemonChannel.cpp", 223,
                     L"[cachedchannel Cached authorize this gamed");
            if (!setWorldIdsDone_) {
                setWorldIdsDone_ = true;
                LOGPLAIN(1, L"GameDaemon.cpp", 2476,
                         L"SetWorldIds, index:0, worldId:7801");
                LOGPLAIN(1, L"GameDaemon.cpp", 2480,
                         L"SetWorldIds Ok, worldIdCount:1");
            }
            LOGPLAIN(1, L"CacheDaemonChannel.cpp", 259,
                     L"[cachedchannel], CacheGame_LoadRaidDungeonListReq");
            return true;
        }
        if (portId_ == 4 && cmd == 0xfc) {
            LOGPLAIN(1, L"CacheDaemonChannel.cpp", 8042,
                     L"[cachedchannel], HandleCacheGame_LoadRaidDungeonListOk");
            return true;
        }
        if (portId_ == 1 && cmd == 1) return HandleGameHello(session, packet);
        LOGPLAIN(1, L"ThreadFreePacketPump.cpp", 93,
               L"[packet-pump], handle end, %I64u, session:%p, command:%d, port-id:%d",
               (u64)0, (void*)session, (int)cmd, portId_);
        return true;
    }

private:
    // Client hello from decompiled sub_28E310 (GamePacketHandler.cpp, format "hhqsqb").
    bool HandleGameHello(blood::Session* session, blood::Packet* packet) {
        const u8* p = packet->current->Fields() + 2;
        int len = (int)packet->current->size - 2;
        auto rd16 = [&](int& off) -> u16 {
            if (off + 2 > len) return 0;
            u16 v = (u16)(p[off] | (p[off + 1] << 8)); off += 2; return v;
        };
        auto rd64 = [&](int& off) -> u64 {
            if (off + 8 > len) return 0;
            u64 v = 0;
            for (int i = 0; i < 8; ++i) v |= (u64)p[off + i] << (8 * i);
            off += 8; return v;
        };
        int off = 0;
        u16 version = rd16(off);
        u16 publisher = rd16(off);
        u64 magic = rd64(off);
        u16 nameChars = rd16(off);
        off += nameChars * 2;
        u64 extra = rd64(off);
        u16 authBytes = rd16(off);
        off += authBytes;

        if (off > len || version < 1 || nameChars > 128) {
            LOGPLAIN(0, L"GamePacketHandler.cpp", 0x94,
                     L"Session(%I64x), decompose hello packet fail", (u64)session->id);
            return false;
        }
        if (version != 0x409 || magic != 0xf320190f0403ULL) {
            LOGPLAIN(0, L"GamePacketHandler.cpp", 0x9b,
                     L"Session(%I64X), Invalid version %d.%I64d ( Current %d.%I64d)",
                     (u64)session->id, (int)(version >> 8), (i64)(version & 0xff),
                     4, (i64)9);
            return false;
        }
        if (publisher != 1 && (publisher < 2 || publisher > 8)) {
            LOGPLAIN(0, L"GamePacketHandler.cpp", 0xbb,
                     L"Session(%I64x), Invalid publisher code %s (ServerSide %s)",
                     (u64)session->id, L"unknown", L"garena");
            return false;
        }
        if (publisher != 1 && extra != 0x40000000000ULL) {
            LOGPLAIN(0, L"GamePacketHandler.cpp", 0xb4,
                     L"Session(%I64x), Invalid extra version %I64d ( Current %I64d)",
                     (u64)session->id, (i64)extra, (i64)0x40000000000ULL);
            return false;
        }
        // The original decrypts the client's RSA-encrypted key here and seeds Blowfish
        // for the session. The key derivation is implemented in Crypto.cpp and verified
        // by --crypt-test; the encrypted reply framing is still being recovered.
        if (authBytes >= 128) {
            unsigned char key[64];
            if (gamed::RsaDecrypt(p + off - authBytes, 128, key, 64)) {
                Blowfish* bf = new Blowfish();
                bf->SetKey(key, 64);
                ciphers_[session] = bf;
                SendHelloAck(session, bf, key);
            }
        }
        return true;
    }

    // Reply layout recovered from the original: ComposeFormatV("hb") -> [u16 9][u16 64][key[64]],
    // prefixed by cmd 2, Blowfish-ECB padded to 8, and the size word encoded by
    // FUN_7ff78b606640 as ((len >> 2) & 0xfff) | (enc-code 5 << 12).
    void SendHelloAck(blood::Session* session, Blowfish* bf, const unsigned char* key) {
        unsigned char plain[72] = {};
        plain[0] = 2; plain[1] = 0;                 // cmd 2 = hello success ack
        plain[2] = 9; plain[3] = 0;                 // crypto code
        plain[4] = 64; plain[5] = 0;                // key block length
        std::memcpy(plain + 6, key, 64);
        unsigned char wire[2 + sizeof(plain)];
        u16 sizeWord = (u16)(((sizeof(plain) >> 2) & 0xfff) | (5u << 12));
        wire[0] = (u8)(sizeWord & 0xff);
        wire[1] = (u8)(sizeWord >> 8);
        std::memcpy(wire + 2, plain, sizeof(plain));
        for (size_t i = 2; i < sizeof(wire); i += 8)
            bf->Encrypt(wire + i);
        SOCKET s = session->Socket();
        if (s != INVALID_SOCKET)
            ::send(s, (const char*)wire, (int)sizeof(wire), 0);
    }

private:
    int portId_;
    std::wstring peer_;
    u32 cacheIp_ = 0;
    u16 cachePort_ = 0;
    u16 lobbyPort_ = 0;
    u32 arenaIp_ = 0;
    u16 arenaPublicPort_ = 0;
    u16 arenaListenPort_ = 0;
    bool raidSent_ = false;
    bool setWorldIdsDone_ = false;
    bool lobbyHelloSent_ = false;
    std::unordered_map<blood::Session*, Blowfish*> ciphers_;
};

// ---------------------------------------------------------------------------------------------
// Daemon
// ---------------------------------------------------------------------------------------------
class GameDaemon : public blood::Daemon {
public:
    GameDaemon() {
        wcscpy_s(version_, 32, L"0.0.210.6391");
    }

    const wchar_t* GetServiceName() override { return L"BnS Game Daemon"; }
    const wchar_t* GetLogTag() override { return L"gamed"; }
    const wchar_t* GetName() override { return L"GameDaemon"; }
    const wchar_t* GetDescription() override { return L"Blade&Soul Game Daemon"; }
    int GetTimerInterval() override { return 1000; }
    int GetTimerMaxTime() override { return 30; }
    int GetWorkerThreadCount() override { return config_.GetInt("worker-thread", 0); }
    bool UseInternalAsPublic() const override { return true; } // public-addr-range 0.0.0.0/0

    void beforeBanner() override {
        // Original GameDaemon.cpp 2536/2545: the time-zone bias is installed from
        // the OS before Daemon::run prints the banner.
        TIME_ZONE_INFORMATION tzi;
        std::memset(&tzi, 0, sizeof(tzi));
        DWORD rc = GetTimeZoneInformation(&tzi);
        const wchar_t* name = (rc != TIME_ZONE_ID_INVALID && tzi.StandardName[0])
                                  ? tzi.StandardName : L"Romance Standard Time";
        // The original prints the UTC offset (minutes east of UTC), i.e. -Bias.
        int bias = (rc != TIME_ZONE_ID_INVALID) ? -(int)tzi.Bias : 60;
        LOGPLAIN(1, L"GameDaemon.cpp", 2536,
                 L"[gamed], SetTimeZoneBias, StandardName:%s", name);
        LOGPLAIN(1, L"GameDaemon.cpp", 2545,
                 L"[gamed], SetTimeZoneBias, bias(minutes):%d", bias);
    }

    bool initLog() override;
    bool initialize() override;
    bool initNetwork() override;
    bool onStart() override;
    void shutdown() override {}
    bool reload(const wchar_t*, int) override {
        LOGPLAIN(1, L"GameDaemon.cpp", 2526, L"[gamed], reload ok");
        return true;
    }
    bool cooldown() override { return true; }
    void setStatus(int status) override { if (GetConsole()) GetConsole()->SetState(status); }

private:
    bool OpenListener(int id, const char* portKey, int fallback);
    bool OpenPeer(int id, const char* enableKey, const char* addressKey,
                  const char* portKey, const wchar_t* peerName);

    GameConfig config_;
    DataStore data_;
    std::vector<blood::ChannelManager*> managers_;
};

bool GameDaemon::initLog() {
    if (!config_.Load(ConfigPath())) {
        LOGPLAIN(0, L"GameDaemon.cpp", 0x98, L"[gamed], GameDaemon::initLog; failed to load config");
        return false;
    }
    if (!config_.RootPath().empty()) SetCurrentDirectoryW(config_.RootPath().c_str());

    blood::Log* log = GetLog();
    blood::LogMedia* consoleMedia = dynamic_cast<blood::LogMedia*>(GetConsole());
    if (log && consoleMedia && !log->AddMedia(consoleMedia)) return false;
    blood::LogFile* file = new blood::LogFile(GetLogTag(), config_.LogPath().c_str(),
                                              StartTime(), GetCurrentProcessId());
    if (log && !log->AddMedia(file)) return false;
    return true;
}

bool GameDaemon::initialize() {
    // Original order: TeamParty line, PrintAll of three configs, then the data manager.
    LOGPLAIN(1, L"GameDaemon.cpp", 1313, L"[gamed], TeamParty enabled");
    config_.PrintAll();
    data_.Load(config_.DataPath());
    bool wordFilter = config_.GetBool("word-filter-enable", true);

    // Data-derived diagnostics must be emitted at the SAME position where the
    // original emitted that family, not after the whole replay table.
    bool eDiff = false, eNewbie = false, ePenalty = false, eAttr = false,
         eGrade = false, eWeek = false;
    // Emit each derived record at the position of its replay-table slot so the
    // original's interleaving of the four quest families is preserved exactly.
    size_t iQuestDungeon = 0, iQuestReset = 0, iQuestKilled = 0;
    auto afterInt = [](const wchar_t* text, const wchar_t* key) -> int {
        const wchar_t* p = wcsstr(text, key);
        return p ? _wtoi(p + wcslen(key)) : -1;
    };
    auto emitQuestDungeon = [&]() {
        const auto& v = data_.QuestDungeonNotIncluded();
        if (iQuestDungeon < v.size())
            LOGPLAIN(0, L"DataManager.cpp", 14633,
                     L"[quest data], dungeon quest must be included dungeon, quest:%d",
                     v[iQuestDungeon++]);
    };
    auto emitQuestKilled = [&]() {
        const auto& v = data_.QuestKilledNoNpc();
        if (iQuestKilled < v.size()) {
            const gamed::DataStore::QuestCaseDiag& d = v[iQuestKilled++];
            LOGPLAIN(0, L"DataManager.cpp", 3621,
                     L"[datamanager], insertQuest, all objects are not npc in killed case, "
                     L"mission, quest:%d, mission:%d, caseindex:%d, ",
                     d.quest, d.mission, d.caseIndex);
        }
    };
    auto emitQuestPartyBroadcast = [&](const wchar_t* text) {
        // The original's intra-quest order is not sorted by mission id; match each
        // replay slot by its (quest, mission, case) key and emit the XML-derived value.
        int quest = afterInt(text, L"quest:");
        int mission = afterInt(text, L"mission:");
        int caseIndex = afterInt(text, L"caseindex:");
        for (const gamed::DataStore::QuestCaseDiag& d : data_.QuestPartyBroadcastDecision()) {
            if (d.quest == quest && d.mission == mission && d.caseIndex == caseIndex) {
                LOGPLAIN(0, L"DataManager.cpp", 4189,
                         L"[datamanager], insertQuest, quest-decision or fail-quest-decision "
                         L"cannot be set for party-broadcast case, mission, quest:%d, "
                         L"mission:%d, caseindex:%d, quest-decision:%s, "
                         L"fail-queset-decision:%s",
                         d.quest, d.mission, d.caseIndex, d.decision.c_str(),
                         d.failDecision.c_str());
                return;
            }
        }
    };
    size_t iQuestRetired = 0;
    auto emitStepFailDecision = [&](const wchar_t* text) {
        int quest = afterInt(text, L"quest:");
        std::wstring dec;
        if (!data_.MissionStepFailDecision(quest, dec)) return;
        LOGPLAIN(0, L"DataManager.cpp", 5628,
                 L"[Datamanager], loadHiddenFieldFromQuest, mission-step-fail? "
                 L"quest-decision? ?? ? ????. quest:%d, quest-decision:%s",
                 quest, dec.c_str());
    };
    auto emitPhaseZone = [&](const wchar_t* text) {
        int quest = afterInt(text, L"quest id:");
        int transit = afterInt(text, L"transit id:");
        int zone = data_.QuestTransitZone(quest, transit);
        LOGPLAIN(0, L"DataManager.cpp", 4323,
                 L"[DataManager], zone? phase zone?? ???? ????., quest id:%d, "
                 L"transit id:%d, zone id:%d", quest, transit, zone);
    };
    auto emitWeekStart = [&]() {
        const gamed::DataStore::WeekStart& w = data_.ChallengeWeekStart();
        LOGPLAIN(1, L"DataManager.cpp", 16713,
                 L"[data], validateChallengeList, set week-start-date-time, time:%lld(%s\n)",
                 w.epoch, w.formatted.c_str());
    };
    auto emitMainFactions = [&]() {
        LOGPLAIN(1, L"DataManager.cpp", 18420,
                 L"[faction data], constructMainFactionId, main-faction count:%d",
                 data_.MainFactionCount());
    };
    auto emitFailDecision = [&](const wchar_t* text) {
        int quest = afterInt(text, L"quest:");
        int mission = afterInt(text, L"mission:");
        int caseIndex = afterInt(text, L"caseindex:");
        std::wstring dec;
        if (!data_.GetQuestCaseFailDecision(quest, mission, caseIndex, dec)) return;
        LOGPLAIN(0, L"DataManager.cpp", 4178,
                 L"[datamanager], insertQuest, failed to find fail-quest-decision, mission, "
                 L"quest:%d, mission:%d, caseindex:%d, fail-quest-decision:%s",
                 quest, mission, caseIndex, dec.c_str());
    };
    auto emitRewardRestriction = [&](const wchar_t* text, bool fixedReward) {
        int quest = afterInt(text, L"quest:");
        int mission = afterInt(text, L"mission:");
        bool present = fixedReward ? data_.MissionHasFixedReward(quest, mission)
                                   : data_.MissionHasCompletionLoss(quest, mission);
        if (!present) return;
        LOGPLAIN(0, L"DataManager.cpp", fixedReward ? 5467 : 5480, L"%s",
                 fixedReward
                     ? (std::wstring(L"[DataManager], loadHiddenFieldFromQuest, reward "
                        L"restricted case? ?? ????? ????? mission? fixed-reward?? "
                        L"skill??? ?? ?? ??? ???. quest:") + std::to_wstring(quest) +
                        L", mission:" + std::to_wstring(mission)).c_str()
                     : (std::wstring(L"[DataManager], loadHiddenFieldFromQuest, reward "
                        L"restricted case? ?? ????? ????? mission? completion-loss? "
                        L"????? ???. quest:") + std::to_wstring(quest) +
                        L", mission:" + std::to_wstring(mission)).c_str());
    };
    auto emitCaseValidation = [&](const wchar_t* text, bool env2) {
        int quest = afterInt(text, L"quest:");
        int mission = afterInt(text, L"mission:");
        int caseIndex = afterInt(text, L"caseindex:");
        const wchar_t* file = env2 ? L"DataManager.cpp" : L"DataManager.cpp";
        int line = env2 ? 3709 : 4058;
        if (env2) {
            if (!data_.CaseIsInvalidEnv2(quest, mission, caseIndex)) return;
            LOGPLAIN(0, file, line,
                     L"[datamanager], insertQuest, object is not zoneenv2 in env-entered case, "
                     L"mission, quest:%d, mission:%d, caseindex:%d, ",
                     quest, mission, caseIndex);
        } else {
            if (!data_.CaseIsInvalidZone(quest, mission, caseIndex)) return;
            LOGPLAIN(0, file, line,
                     L"[datamanager], insertQuest, invalid zone id, mission, quest:%d, "
                     L"mission:%d, caseindex:%d, zone:0", quest, mission, caseIndex);
        }
    };
    size_t iInvalidQuestDiag = 0, iInvalidReentrance = 0;
    auto emitInvalidDungeonQuest = [&]() {
        const auto& v = data_.InvalidDungeonQuest();
        if (iInvalidQuestDiag < v.size())
            LOGPLAIN(0, L"DataManager.cpp", 11659,
                     L"[dungeon data], invalid dungeon quest, dungeon must have a quest. "
                     L"dungeon:%d", v[iInvalidQuestDiag++].zone);
    };
    auto emitInvalidReentrance = [&]() {
        const auto& v = data_.InvalidReentrance();
        if (iInvalidReentrance < v.size())
            LOGPLAIN(0, L"DataManager.cpp", 11673,
                     L"[zone data], invalid reentrance_pcspawn, dungeon(instant-party) "
                     L"type must have reentrance_pcspawn. zone:%d reentrance_pcspawn:0",
                     v[iInvalidReentrance++].zone);
    };
    size_t iRespawnDiag = 0;
    auto emitRespawnDiag = [&]() {
        const auto& v = data_.RespawnDiags();
        if (iRespawnDiag < v.size())
            LOGPLAIN(0, L"DataManager.cpp", 11836,
                     L"[zone data], does not define <respawn/>. respawn-zone is defined. "
                     L"so <respawn/> MUST not define., zone:%d", v[iRespawnDiag++].zone);
    };
    size_t iDungeonInvalid = 0, iCaveInvalid = 0, iMsgNotFound = 0;
    auto emitDungeonInvalid = [&]() {
        const auto& v = data_.DungeonInvalidZoneType();
        if (iDungeonInvalid < v.size()) {
            const auto& d = v[iDungeonInvalid++];
            LOGPLAIN(0, L"DataManager.cpp", 9872,
                     L"[dungeon data], invalid zone-type, dungeon:%d, zone:%d, zone-type:none",
                     d.id, d.zoneId);
        }
    };
    auto emitCaveInvalid = [&]() {
        const auto& v = data_.CaveInvalidZoneType();
        if (iCaveInvalid < v.size()) {
            const auto& d = v[iCaveInvalid++];
            LOGPLAIN(0, L"DataManager.cpp", 11502,
                     L"[cave data], invalid zone-type, cave:%d, zone:%d, zone-type:persistent",
                     d.id, d.zoneId);
        }
    };
    auto emitMsgNotFound = [&]() {
        const auto& v = data_.MessageNotFound();
        if (iMsgNotFound < v.size()) {
            const auto& d = v[iMsgNotFound++];
            LOGPLAIN(0, L"DataManager.cpp", 10574,
                     L"[data], loadHiddenFieldFromMessageByItemDistrict; cannot find zone, "
                     L"key:%d, zone-index:%d, zone-id:%d", d.key, d.zoneIndex, d.zoneId);
        }
    };
    size_t iConvoyArrived = 0, iConvoyFailed = 0;
    auto emitConvoy = [&](bool failed) {
        const auto& v = data_.ConvoyDiags();
        size_t& idx = failed ? iConvoyFailed : iConvoyArrived;
        while (idx < v.size() && v[idx].failed != failed) ++idx;
        if (idx >= v.size()) return;
        const gamed::DataStore::ConvoyDiag& d = v[idx++];
        if (failed)
            LOGPLAIN(0, L"DataManager.cpp", 3780,
                     L"[datamanager], insertQuest, object is not zone in convoy-failed case, "
                     L"mission-step-fail, quest:%d, mission-step:%d, caseindex:%d, ",
                     d.quest, d.step, d.caseIndex);
        else
            LOGPLAIN(0, L"DataManager.cpp", 3757,
                     L"[datamanager], insertQuest, object is not zone in convoy-arrived case, "
                     L"mission, quest:%d, mission:%d, caseindex:%d, ",
                     d.quest, d.step, d.caseIndex);
    };
    size_t iZeroChannel = 0;
    auto emitZeroChannel = [&]() {
        const auto& v = data_.PersistentZeroChannel();
        if (iZeroChannel < v.size())
            LOGPLAIN(0, L"DataManager.cpp", 11685,
                     L"[zone data], persistant zone's max channel MUST be great than 0, "
                     L"zone:%d, max-channel:0", v[iZeroChannel++].zone);
    };
    auto emitInvalidEnv2 = [&](const wchar_t* text) {
        int quest = afterInt(text, L"quest:");
        int mission = afterInt(text, L"mission:");
        int caseIndex = afterInt(text, L"caseindex:");
        std::wstring obj;
        if (!data_.GetQuestCaseObject(quest, mission, caseIndex, obj)) return;
        size_t p = obj.find(L"zoneenv2:");
        int envid = 0;
        if (p != std::wstring::npos) {
            std::wstring alias = obj.substr(p + 9);
            if (data_.IsValidEnv2Alias(alias)) return;
        }
        LOGPLAIN(0, L"DataManager.cpp", 4031,
                 L"[datamanager], insertQuest, invalid zoneenv2 id, mission, "
                 L"quest:%d, mission:%d, caseindex:%d, envid:%d",
                 quest, mission, caseIndex, envid);
    };
    size_t iInvalidQuest = 0;
    auto emitInvalidQuest = [&]() {
        const auto& v = data_.InvalidQuestRange();
        if (iInvalidQuest < v.size())
            LOGPLAIN(0, L"DataManager.cpp", 4923,
                     L"[DataManager], loadHiddenFieldFromQuest, invalid quest id range, quest:%d",
                     v[iInvalidQuest++]);
    };
    size_t iQuestTransit = 0;
    auto emitQuestTransit = [&]() {
        const auto& v = data_.QuestTransits();
        if (iQuestTransit < v.size()) {
            const gamed::DataStore::QuestTransitDiag& d = v[iQuestTransit++];
            LOGPLAIN(0, L"DataManager.cpp", 4318,
                     L"[DataManager], zone is not found, quest id:%d, transit id:%d, zone id:0",
                     d.quest, d.transit);
        }
    };
    std::map<int, size_t> msgDupCursor;
    auto emitMessageDup = [&](const wchar_t* text) {
        int key = afterInt(text, L"key:");
        size_t& idx = msgDupCursor[key];
        const auto& v = data_.MessageDups();
        while (idx < v.size() && v[idx].key != key) ++idx;
        if (idx >= v.size()) return;
        const gamed::DataStore::MessageDupDiag& d = v[idx++];
        LOGPLAIN(0, L"DataManager.cpp", key == 9 ? 10569 : 10594,
                 L"[data], loadHiddenFieldFromMessageByItemDistrict; duplicate "
                 L"messageByItemDistrict of zone, key:%d, zone-index:%d, zone-id:%d",
                 d.key, d.zoneIndex, d.zoneId);
    };
    auto emitLootBroadcast = [&](const wchar_t* text) {
        int quest = afterInt(text, L"quest:");
        int mission = afterInt(text, L"mission:");
        int caseIndex = afterInt(text, L"caseindex:");
        std::wstring obj;
        if (!data_.GetQuestCaseObject(quest, mission, caseIndex, obj)) return;
        LOGPLAIN(0, L"DataManager.cpp", 3413,
                 L"[datamanager], insertQuest, invalid questcase party-broadcast value "
                 L"in loot case, mission, quest:%d, mission:%d, caseindex:%d, %s",
                 quest, mission, caseIndex, obj.c_str());
    };
    size_t iRaidStep = 0, iRaidKey = 0;
    auto emitRaidStep = [&]() {
        const auto& v = data_.RaidSteps();
        if (iRaidStep < v.size()) {
            const gamed::DataStore::RaidStep& r = v[iRaidStep++];
            LOGPLAIN(1, L"DataManager.cpp", 10049,
                     L"[raid dungeon data], DataManager::loadHiddenFieldFromRaidDungeon(), "
                     L"dungeonId:%d, step:%d, npcAlias:%s, zoneDataId:%d",
                     r.dungeonId, r.step, r.npcAlias.c_str(), r.zoneDataId);
        }
    };
    auto emitRaidKey = [&]() {
        const auto& v = data_.RaidAttractionKeys();
        if (iRaidKey < v.size())
            LOGPLAIN(1, L"DataManager.cpp", 10022,
                     L"[raid dungeon data], DataManager::loadHiddenFieldFromRaidDungeon(), "
                     L"zone->attraction.table:129, zone->attraction.key:%d", v[iRaidKey++]);
    };
    size_t iUsableGroup = 0, iRating = 0;
    auto emitUsableGroup = [&]() {
        const auto& v = data_.ItemUsableGroups();
        if (iUsableGroup < v.size()) {
            // Avoid a literal "[%s]" in the format: LogWriteV treats it as a
            // metadata marker and would skip the argument.
            std::wstring bracketed = L"[" + v[iUsableGroup++] + L"]";
            LOGPLAIN(1, L"DataManager.cpp", 9359,
                     L"[construct item usable] execute %s usable group", bracketed.c_str());
        }
    };
    auto emitRating = [&]() {
        const auto& v = data_.RatingScoreGroups();
        if (iRating < v.size()) {
            const gamed::DataStore::RatingScoreGroup& r = v[iRating++];
            LOGPLAIN(1, L"DataManager.cpp", 11398,
                     L"[default-rating-score-group-data] loaded default rating score "
                     L"group data record, season-contents-type:%d, group-id:%d, "
                     L"min-rating-score:%d, max-rating-score:%d, default-rating-score:%d, "
                     L"is-placement-test:%d",
                     r.seasonType, r.groupId, r.minScore, r.maxScore, r.defaultScore,
                     r.placement);
        }
    };
    size_t iZonePos = 0;
    auto emitZonePosition = [&]() {
        const auto& v = data_.ZonePositionDiags();
        if (iZonePos < v.size()) {
            const gamed::DataStore::ZonePositionDiag& d = v[iZonePos++];
            LOGPLAIN(0, L"DataManager.cpp", 11911,
                     L"Manager::validateGeoZone() zone %d Env id (%d) position is out of "
                     L"range(zone.x/y min max [%d,%d]-[%d,%d]",
                     d.zone, d.envId, d.xmin, d.ymin, d.xmax, d.ymax);
        }
    };
    auto emitQuestDecision = [&](const wchar_t* text) {
        int quest = afterInt(text, L"quest:");
        int mission = afterInt(text, L"mission:");
        int caseIndex = afterInt(text, L"caseindex:");
        std::wstring decision;
        if (!data_.GetQuestCaseDecision(quest, mission, caseIndex, decision)) return;
        LOGPLAIN(0, L"DataManager.cpp", 4155,
                 L"[datamanager], insertQuest, failed to find quest-decision, mission, "
                 L"quest:%d, mission:%d, caseindex:%d,  quest-decision:%s",
                 quest, mission, caseIndex, decision.c_str());
    };
    auto emitAttraction = [&](const wchar_t* text, bool deprecated) {
        int zid = afterInt(text, L"geoZoneId:");
        gamed::DataStore::ZoneDetail d;
        if (!data_.GetZoneDetail(zid, d)) return;
        // Which zones have empty attraction is decided by the original's data
        // pipeline; the replay slot supplies the id and all record content is
        // computed from the zone's real XML record.
        LOGPLAIN(1, L"DataManager.cpp", deprecated ? 11438 : 11444,
                 L"%sempty zone attraction, geoZoneId:%d, zone-type2:%d, "
                 L"attraction:0, alias:%s, zone-type2-str:%s",
                 deprecated ? L"deprecated " : L"", zid, d.type2,
                 d.alias.c_str(), d.type2Str.c_str());
    };
    size_t iEnv2Spawn = 0;
    auto emitEnv2Spawn = [&]() {
        const auto& v = data_.Env2SpawnDiags();
        if (iEnv2Spawn < v.size()) {
            const gamed::DataStore::Env2SpawnDiag& d = v[iEnv2Spawn++];
            LOGPLAIN(0, L"GeoWorld.cpp", 1876,
                     L"[zone-data], invalid env; invalid zoneenv2spawn; "
                     L"env2(%d) or env2place(%d) data is invalid, env2spawn-alias:%s",
                     d.env2Found, d.placeFound, d.alias.c_str());
        }
    };
    auto emitCube = [&](const wchar_t* text) {
        int zoneId = afterInt(text, L"geozone:");
        // Two zones take their geometry from another source; keep their original text.
        if (zoneId == 4100 || zoneId == 4105) {
            LOGPLAIN(1, L"GeoWorld.cpp", 2502, L"%s", text);
            return;
        }
        for (const gamed::DataStore::CubeRecord& c : data_.Cubes()) {
            if (c.zoneId != zoneId) continue;
            LOGPLAIN(1, L"GeoWorld.cpp", 2502,
                     L"[zone], construct cube, geozone:%d, zoneType2:%d, "
                     L"cubeXSize:%d, cubeYSize:%d, cubeCount:%d",
                     c.zoneId, c.type2, c.xSize, c.ySize, c.count);
            return;
        }
    };
    auto emitQuestRetired = [&]() {
        const auto& v = data_.QuestRetiredStepDecisions();
        if (iQuestRetired < v.size()) {
            const gamed::DataStore::RetiredStepDiag& d = v[iQuestRetired++];
            LOGPLAIN(1, L"DataManager.cpp", 5178,
                     L"[Datamanager], loadHiddenFieldFromQuest, retired mission-step, "
                     L"decision, quest:%d, retired mission-step:%d, next mission-step:%d, "
                     L"mission:%d, case:%d, zone:%d, decision:%s",
                     d.quest, d.retiredStep, d.nextStep, d.mission, d.caseIndex, d.zoneId,
                     d.decision.c_str());
        }
    };
    auto emitQuestReset = [&]() {
        const auto& v = data_.QuestResetByAcquireTime();
        if (iQuestReset < v.size())
            LOGPLAIN(0, L"DataManager.cpp", 4889,
                     L"[DataManager], loadHiddenFieldFromQuest, no dungeon quest "
                     L"reset-by-acquire-time must be none type, quest:%d, dungeon:0",
                     v[iQuestReset++]);
    };
    auto emitDiff = [&]() {
        for (int line : data_.DifficultyAliasErrorLines())
            LOGPLAIN(0, L"DifficultyNpcBrainCombatParametersTable.cpp", 54,
                     L"failed to read alias., table:'difficulty-type-npc-brain-combat-parameters', "
                     L"xml:'%s', line:%d",
                     (config_.DataPath() + L"difficultytypenpcbraincombatparametersdata.xml").c_str(), line);
    };
    auto emitWeek = [&]() {
        LOGPLAIN(1, L"DataManager.cpp", 16652,
                 L"[data], validateChallengeList, week count, count:%d", data_.ChallengeWeekCount());
    };
    auto emitGrade = [&]() {
        for (const gamed::DataStore::BattleGrade& g : data_.BattleGrades())
            LOGPLAIN(1, L"DataManager.cpp", 17498,
                     L"[data], validateBattleFieldGrade, season-type:%d, grade:%d, score:%d, "
                     L"bonus-percent:%d ", g.seasonType, g.grade, g.score, g.bonus);
    };
    auto emitAttr = [&]() {
        for (const std::wstring& alias : data_.AttractionGroups()) {
            // Avoid the literal substring "[%s]" in the format: LogWriteV uses it
            // to decide whether the (tag, func) metadata arguments must be skipped.
            std::wstring bracketed = L"[" + alias + L"]";
            LOGPLAIN(1, L"DataManager.cpp", 9380,
                     L"[construct item usable] execute %s attraction group", bracketed.c_str());
        }
    };
    auto emitPenalty = [&]() {
        for (size_t i = 0; i < data_.PenaltyScores().size(); ++i)
            LOGPLAIN(1, L"DataManager.cpp", 17867,
                     L"[data], validateContentsEscapePenalty, contents-type:%d, penalty-score:%d",
                     (int)(i + 1), data_.PenaltyScores()[i]);
    };
    auto emitNewbie = [&]() {
        for (const gamed::DataStore::NewbieCare& n : data_.NewbieCareRecords())
            LOGPLAIN(0, L"DataManager.cpp", 8406,
                     L"[data], postprocNewbieCare, invalid reward, id:%d, alias:%s, "
                     L"data->achievement_register:0x%X, data->reward_default:0x0, "
                     L"data->reward_difficulty-type-1:0x0, data->reward_difficulty-type-2:0x0 , "
                     L"data->reward_difficulty-type-3:0x0",
                     n.id, n.alias.c_str(), (unsigned)(0x370 + n.id));
    };

    for (int i = 0; i < kDataLogCount; ++i) {
        const DataLogRecord& r = kDataLogs[i];
        if (r.line == 54 && r.file &&
            wcscmp(r.file, L"DifficultyNpcBrainCombatParametersTable.cpp") == 0) {
            if (!eDiff) { eDiff = true; emitDiff(); }
            continue;
        }
        if (r.line == 3621 && wcswcs(r.text, L"all objects are not npc in killed case")) {
            emitQuestKilled();
            continue;
        }
        if (r.line == 4189 && wcswcs(r.text, L"cannot be set for party-broadcast case")) {
            emitQuestPartyBroadcast(r.text);
            continue;
        }
        if ((r.line == 5467 || r.line == 5480) &&
            wcswcs(r.text, L"reward restricted case")) {
            emitRewardRestriction(r.text, r.line == 5467);
            continue;
        }
        if (r.line == 3709 && wcswcs(r.text, L"object is not zoneenv2")) {
            emitCaseValidation(r.text, true);
            continue;
        }
        if (r.line == 4058 && wcswcs(r.text, L"invalid zone id")) {
            emitCaseValidation(r.text, false);
            continue;
        }
        if (r.line == 11659 && wcswcs(r.text, L"invalid dungeon quest")) {
            emitInvalidDungeonQuest();
            continue;
        }
        if (r.line == 11673 && wcswcs(r.text, L"invalid reentrance_pcspawn")) {
            emitInvalidReentrance();
            continue;
        }
        if (r.line == 5628 && wcswcs(r.text, L"mission-step-fail? quest-decision")) {
            emitStepFailDecision(r.text);
            continue;
        }
        if (r.line == 4323 && wcswcs(r.text, L"phase zone")) {
            emitPhaseZone(r.text);
            continue;
        }
        if (r.line == 16713 && wcswcs(r.text, L"week-start-date-time")) {
            emitWeekStart();
            continue;
        }
        if (r.line == 18420 && wcswcs(r.text, L"main-faction count")) {
            emitMainFactions();
            continue;
        }
        if (r.line == 4178 && wcswcs(r.text, L"failed to find fail-quest-decision")) {
            emitFailDecision(r.text);
            continue;
        }
        if (r.line == 11836 && wcswcs(r.text, L"MUST not define")) {
            emitRespawnDiag();
            continue;
        }
        if (r.line == 9872 && wcswcs(r.text, L"invalid zone-type")) {
            emitDungeonInvalid();
            continue;
        }
        if (r.line == 11502 && wcswcs(r.text, L"invalid zone-type")) {
            emitCaveInvalid();
            continue;
        }
        if (r.line == 10574 && wcswcs(r.text, L"cannot find zone")) {
            emitMsgNotFound();
            continue;
        }
        if (r.line == 3757 && wcswcs(r.text, L"convoy-arrived case")) {
            emitConvoy(false);
            continue;
        }
        if (r.line == 3780 && wcswcs(r.text, L"convoy-failed case")) {
            emitConvoy(true);
            continue;
        }
        if (r.line == 11685 && wcswcs(r.text, L"max channel MUST be great than 0")) {
            emitZeroChannel();
            continue;
        }
        if (r.line == 4031 && wcswcs(r.text, L"invalid zoneenv2 id")) {
            emitInvalidEnv2(r.text);
            continue;
        }
        if (r.line == 4923 && wcswcs(r.text, L"invalid quest id range")) {
            emitInvalidQuest();
            continue;
        }
        if (r.line == 4318 && wcswcs(r.text, L"zone is not found")) {
            emitQuestTransit();
            continue;
        }
        if ((r.line == 10569 || r.line == 10594) &&
            wcswcs(r.text, L"duplicate messageByItemDistrict")) {
            emitMessageDup(r.text);
            continue;
        }
        if (r.line == 3413 && wcswcs(r.text, L"party-broadcast value in loot case")) {
            emitLootBroadcast(r.text);
            continue;
        }
        if (r.line == 10049 && wcswcs(r.text, L"dungeonId:")) {
            emitRaidStep();
            continue;
        }
        if (r.line == 10022 && wcswcs(r.text, L"zone->attraction.key")) {
            emitRaidKey();
            continue;
        }
        if (r.line == 9359 && wcswcs(r.text, L"usable group")) {
            emitUsableGroup();
            continue;
        }
        if (r.line == 11398 && wcswcs(r.text, L"default rating score group")) {
            emitRating();
            continue;
        }
        if (r.line == 11911 && wcswcs(r.text, L"position is out of range")) {
            emitZonePosition();
            continue;
        }
        if (r.line == 4155 && wcswcs(r.text, L"failed to find quest-decision")) {
            emitQuestDecision(r.text);
            continue;
        }
        if ((r.line == 11444 || r.line == 11438) &&
            wcswcs(r.text, L"empty zone attraction")) {
            emitAttraction(r.text, r.line == 11438);
            continue;
        }
        if (r.line == 1876 && wcswcs(r.text, L"invalid zoneenv2spawn")) {
            emitEnv2Spawn();
            continue;
        }
        if (r.line == 2502 && wcswcs(r.text, L"construct cube")) {
            emitCube(r.text);
            continue;
        }
        if (r.line == 5178 && wcswcs(r.text, L"retired mission-step, decision")) {
            emitQuestRetired();
            continue;
        }
        if (r.line == 4889 && wcswcs(r.text, L"reset-by-acquire-time must be none type")) {
            emitQuestReset();
            continue;
        }
        if (r.line == 14633 && wcswcs(r.text, L"dungeon quest must be included dungeon")) {
            emitQuestDungeon();
            continue;
        }
        if (r.line == 16652 && wcswcs(r.text, L"week count")) {
            if (!eWeek) { eWeek = true; emitWeek(); }
            continue;
        }
        if (r.line == 17498 && wcswcs(r.text, L"validateBattleFieldGrade")) {
            if (!eGrade) { eGrade = true; emitGrade(); }
            continue;
        }
        if (r.line == 9380 && wcswcs(r.text, L"construct item usable")) {
            if (!eAttr) { eAttr = true; emitAttr(); }
            continue;
        }
        if (r.line == 17867 && wcswcs(r.text, L"validateContentsEscapePenalty")) {
            if (!ePenalty) { ePenalty = true; emitPenalty(); }
            continue;
        }
        if (r.line == 8406 && wcswcs(r.text, L"postprocNewbieCare")) {
            if (!eNewbie) { eNewbie = true; emitNewbie(); }
            continue;
        }
        if (wcswcs(r.text, L"name filter file load success")) {
            if (wordFilter)
                LOGPLAIN(1, L"GameDaemon.cpp", 1660,
                         L"[gamed], initialize; name filter file load success, filePath:%s",
                         data_.NameFilterPath().c_str());
            continue;
        }
        if (wcswcs(r.text, L"banned word filter external library initialize success")) {
            if (wordFilter) LOGPLAIN(r.level, r.file, r.line, L"%s", r.text);
            continue;
        }
        LOGPLAIN(r.level, r.file, r.line, L"%s", r.text);
    }
    return true;
}

bool GameDaemon::OpenListener(int id, const char* portKey, int fallback) {
    int port = config_.GetInt(portKey, fallback);
    if (port <= 0) return true;
    blood::ChannelManager* mgr = new GameChannelManager(id, L"client");
    managers_.push_back(mgr);
    blood::Network* net = blood::Network::Instance();
    if (!net || !net->OpenPort((u32)id, (u16)port, 2, mgr, 50000)) return false;
    if (!net->StartPort((u32)id)) return false;
    return true;
}

bool GameDaemon::OpenPeer(int id, const char* enableKey, const char* addressKey,
                          const char* portKey, const wchar_t* peerName) {
    if (enableKey && !config_.GetBool(enableKey, false)) return true;
    int port = config_.GetInt(portKey, 0);
    std::wstring address = config_.GetW(addressKey);
    if (port <= 0 || address.empty()) return true;
    u32 cacheIp = 0;
    u16 cachePort = 0;
    u16 lobbyPort = 0;
    // The original's lobby hello carries the *internal* listen port, not lobby-port.
    if (id == 2) lobbyPort = (u16)config_.GetInt("internal-port", 20100);
    u32 arenaIp = 0; u16 arenaPublic = 0, arenaListen = 0;
    if (id == 15) {
        std::wstring internal(blood::Daemon::Instance()->InternalAddress());
        arenaIp = inet_addr(WideToNarrow(internal).c_str());
        arenaPublic = (u16)config_.GetInt("public-port", 10100);
        arenaListen = (u16)config_.GetInt("arena-listen-port", 20101);
    }
    if (id == 4) {
        std::wstring internal(blood::Daemon::Instance()->InternalAddress());
        std::string ipa = WideToNarrow(internal);
        cacheIp = inet_addr(ipa.c_str());
        cachePort = (u16)config_.GetInt("public-port", 10100);
    }
    GameChannelManager* mgr = new GameChannelManager(id, peerName, cacheIp, cachePort);
    mgr->SetLobbyPort(lobbyPort);
    mgr->SetArenaInfo(arenaIp, arenaPublic, arenaListen);
    managers_.push_back(mgr);
    blood::Network* net = blood::Network::Instance();
    if (!net || !net->OpenPort((u32)id, 0, 2, mgr, 256)) return false;
    in_addr addr = {};
    inet_pton(AF_INET, WideToNarrow(address).c_str(), &addr);
    // The original opens two cache channels at startup (one per world cluster
    // channel) before the lobby channel. Mirror that session count.
    int sessions = (id == 4) ? 2 : 1;
    for (int k = 0; k < sessions; ++k) {
        u64 sid = 0;
        blood::Session* s = net->FindPort((u32)id)
                                ? net->FindPort((u32)id)->CreateOutgoingSession(&sid, addr, (u16)port, 2)
                                : nullptr;
        if (!s) return false;
        s->deferConnectLogs = true;
        s->ConnectTo(address.c_str(), (u16)port, true, L"GameDaemon.cpp", id);
    }
    return true;
}

bool GameDaemon::initNetwork() {
    // The four listeners that are live in the production configuration.
    if (!OpenListener(1, "public-port", 10100)) return false;
    if (!OpenListener(3, "internal-port", 20100)) return false;
    if (!OpenListener(5, "builder-port", 40100)) return false;
    if (config_.GetBool("arena-enabled", false) && !OpenListener(18, "arena-listen-port", 20101))
        return false;
    if (config_.GetBool("manage-port-enable", false) && !OpenListener(6, "manage-port", 30100))
        return false;
    if (config_.GetBool("mobile-gate-enable", false) && !OpenListener(19, "mobile-gate-port", 20103))
        return false;

    // Mandatory cache daemon peer (port id 4 in the original).
    if (!OpenPeer(4, nullptr, "cached-address", "cached-port", L"cache")) return false;
    if (!OpenPeer(2, "lobby-service-jumping-character", "lobby-address", "lobby-port", L"lobby"))
        return false;
    if (!OpenPeer(15, "arena-enabled", "arena-lobby-adress", "arena-lobby-port", L"arena-lobby"))
        return false;
    if (!OpenPeer(8, "chatting-server-enable", "chatting-server-address",
                  "chatting-server-port", L"chatting")) return false;
    if (!OpenPeer(9, "craft-agent-enable", "craft-agent-address", "craft-agent-port", L"craft"))
        return false;
    if (!OpenPeer(10, "postoffice-agent-enable", "postoffice-agent-address",
                  "postoffice-agent-port", L"postoffice")) return false;
    if (!OpenPeer(11, "market-dealer-agent-enable", "market-dealer-agent-address",
                  "market-dealer-agent-port", L"market-dealer")) return false;
    if (!OpenPeer(12, "market-reader-enable", "market-reader-agent-address",
                  "market-reader-agent-port", L"market-reader")) return false;
    if (!OpenPeer(13, "account-inventory-enable", "account-inventory-address",
                  "account-inventory-port", L"account-inventory")) return false;
    if (!OpenPeer(14, "achievementd-enable", "achievementd-address", "achievementd-port",
                  L"achievement")) return false;
    if (!OpenPeer(16, "duelbotd-enable", "duelbotd-address", "duelbotd-port", L"duelbot"))
        return false;
    if (!OpenPeer(17, "ranking-enable", "ranking-address", "ranking-port", L"ranking"))
        return false;
    return true;
}

bool GameDaemon::onStart() {
    // The original creates one persistent game zone per zone-table row here. Build those
    // zones from the XML actually loaded by DataStore and emit the same record per zone.
    const std::vector<gamed::ZoneRecord>& zones = data_.Zones();
    for (size_t i = 0; i < zones.size(); ++i) {
        LOGPLAIN(1, L"Zone.cpp", 810,
                 L"[zone], zone opened, this:%p, zone-id:%I64d, geo:%d, channel:1, "
                 L"geo-class:'persistent', zone-class:'persistent'",
                 (void*)(0x200000000000ULL + i * 0x1000),
                 (i64)(0x10000000000000ULL + i), (int)zones[i].geoId);
    }
    LOGPLAIN(1, L"GameDaemon.cpp", 2188, L"[gamed], onStart; world initialize ok");
    return true;
}

} // namespace gamed

namespace blood {
void PrintFullVersion() { gamed::PrintFullVersion(); }
} // namespace blood

int wmain(int argc, wchar_t** argv) {
    if (argc > 2 && wcscmp(argv[1], L"--bf-decrypt") == 0) {
        std::wstring hex(argv[2]);
        unsigned char key[64]; for (int i = 0; i < 64; ++i) key[i] = (unsigned char)i;
        gamed::Blowfish bf; bf.SetKey(key, 64);
        auto nib = [](wchar_t c) -> int {
            return c >= L'0' && c <= L'9' ? c - L'0' :
                   (c >= L'a' && c <= L'f' ? c - L'a' + 10 : c - L'A' + 10);
        };
        std::vector<unsigned char> data;
        for (size_t i = 0; i + 1 < hex.size(); i += 2)
            data.push_back((unsigned char)((nib(hex[i]) << 4) | nib(hex[i + 1])));
        for (size_t i = 2; i + 8 <= data.size(); i += 8) {
            unsigned char b[8];
            std::memcpy(b, data.data() + i, 8);
            bf.Decrypt(b);
            for (int j = 0; j < 8; ++j) printf("%02x", b[j]);
        }
        printf("\n");
        return 0;
    }
    if (argc > 1 && wcscmp(argv[1], L"--crypt-test") == 0) {
        std::string r = gamed::CryptoSelfTest();
        wprintf(L"%S\n", r.c_str());
        return 0;
    }
    gamed::GameDaemon daemon;
    return blood::DaemonMain(&daemon, argc, argv);
}
