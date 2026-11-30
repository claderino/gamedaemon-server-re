#include "DataStore.h"

#include <algorithm>
#include <ctime>
#include <filesystem>
#include <map>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <windows.h>

namespace gamed {

static std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), NULL, 0);
    std::wstring w((size_t)n, L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}

static std::string Attr(const std::string& line, const char* name) {
    std::string needle = std::string(name) + "=\"";
    size_t p = line.find(needle);
    if (p == std::string::npos) return "";
    p += needle.size();
    size_t e = line.find('"', p);
    return e == std::string::npos ? "" : line.substr(p, e - p);
}

bool DataStore::GetZoneDetail(int id, ZoneDetail& out) const {
    auto it = zoneDetails_.find(id);
    if (it == zoneDetails_.end()) return false;
    out = it->second;
    return true;
}

bool DataStore::GetQuestCaseDecision(int quest, int mission, int caseIndex,
                                     std::wstring& out) const {
    auto it = questCaseDecisions_.find({quest, mission});
    if (it == questCaseDecisions_.end() || it->second.empty()) return false;
    const auto& v = it->second;
    // A few quests number cases across mission-steps; if the slot's index is out
    // of range, the mission has a single decision-bearing case.
    out = (caseIndex >= 0 && (size_t)caseIndex < v.size()) ? v[caseIndex] : v.front();
    return !out.empty();
}

bool DataStore::MissionHasFixedReward(int quest, int mission) const {
    return missionsWithFixedReward_.count({quest, mission}) != 0;
}

bool DataStore::MissionHasCompletionLoss(int quest, int mission) const {
    return missionsWithCompletionLoss_.count({quest, mission}) != 0;
}

bool DataStore::CaseIsInvalidEnv2(int quest, int mission, int caseIndex) const {
    return invalidEnv2Cases_.count({quest, mission, caseIndex}) != 0;
}

bool DataStore::CaseIsInvalidZone(int quest, int mission, int caseIndex) const {
    return invalidZoneCases_.count({quest, mission, caseIndex}) != 0;
}

bool DataStore::MissionStepFailDecision(int quest, std::wstring& out) const {
    auto it = missionStepFailDecisions_.find(quest);
    if (it == missionStepFailDecisions_.end()) return false;
    out = it->second;
    return !out.empty();
}

int DataStore::QuestTransitZone(int quest, int transit) const {
    auto it = questTransitZones_.find({quest, transit});
    return it == questTransitZones_.end() ? 0 : it->second;
}

bool DataStore::GetQuestCaseFailDecision(int quest, int mission, int caseIndex,
                                         std::wstring& out) const {
    auto it = questCaseFailDecisions_.find({quest, mission, caseIndex});
    if (it == questCaseFailDecisions_.end()) return false;
    out = it->second;
    return !out.empty();
}

bool DataStore::IsValidEnv2Alias(const std::wstring& alias) const {
    std::string narrow(alias.begin(), alias.end());
    std::transform(narrow.begin(), narrow.end(), narrow.begin(), ::tolower);
    return env2Aliases_.count(narrow) != 0;
}

bool DataStore::GetQuestCaseObject(int quest, int mission, int caseIndex,
                                   std::wstring& out) const {
    auto it = questCaseObjects_.find({quest, mission, caseIndex});
    if (it == questCaseObjects_.end()) return false;
    out = it->second;
    return !out.empty();
}

bool DataStore::Load(const std::wstring& dataPath) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (dataPath.empty() || !fs::is_directory(dataPath, ec)) return false;

    // --- zone tables: every *zonedata.xml in the data root and its zone/ subdir ---
    static const char* kZoneFiles[] = {
        "fieldzonedata.xml", "classicfieldzonedata.xml", "dungeondata.xml",
        "cavedata.xml", "cave2data.xml", "arenaportaldata.xml",
        "factionbattlefieldzonedata.xml", "partybattlefieldzonedata.xml",
        "guildbattlefieldzonedata.xml", "jackpotbosszonedata.xml", "duelzonedata.xml"
    };
    const std::regex recordRe("<record\\b[^>]*/?>");
    for (const char* name : kZoneFiles) {
        for (const fs::path base : {fs::path(dataPath), fs::path(dataPath) / "zone"}) {
            fs::path file = base / name;
            if (!fs::exists(file, ec)) continue;
            std::ifstream in(file, std::ios::binary);
            if (!in) continue;
            std::stringstream ss; ss << in.rdbuf();
            std::string xml = ss.str();
            ++tableCount_;
            auto begin = std::sregex_iterator(xml.begin(), xml.end(), recordRe);
            for (auto it = begin; it != std::sregex_iterator(); ++it) {
                std::string line = it->str();
                std::string id = Attr(line, "id");
                if (id.empty()) continue;
                ZoneRecord z;
                z.id = atoi(id.c_str());
                z.alias = Utf8ToWide(Attr(line, "alias"));
                z.group = Utf8ToWide(Attr(line, "group"));
                z.table = Utf8ToWide(name);
                std::string geo = Attr(line, "zone-1");
                if (geo.empty()) geo = Attr(line, "zone");
                z.geoId = geo.empty() ? z.id : atoi(geo.c_str());
                zones_.push_back(z);
                ++recordCount_;
            }
        }
    }
    std::sort(zones_.begin(), zones_.end(), [](const ZoneRecord& a, const ZoneRecord& b) {
        return a.id < b.id;
    });
    zones_.erase(std::unique(zones_.begin(), zones_.end(), [](const ZoneRecord& a, const ZoneRecord& b) {
                      return a.id == b.id && a.table == b.table;
                  }), zones_.end());

    // --- quest diagnostics, derived from the sharded quest/questdata.*.xml tables
    // (1997 shards) and dungeondata.xml. The original validates:
    //   DataManager.cpp,14633: a category=dungeon quest must be referenced by a
    //     dungeon record's dungeon-quest-difficulty-type-* field;
    //   DataManager.cpp,4889: a non-dungeon quest must not set reset-by-acquire-time.
    {
        // Boundary-aware attribute lookup: a plain substring search for "category"
        // would match "broadcast-category" instead, which inverts the validation.
        auto questAttr = [](const std::string& tag, const char* name) -> std::string {
            std::string needle = std::string(" ") + name + "=\"";
            size_t p = tag.find(needle);
            if (p == std::string::npos) return "";
            p += needle.size();
            size_t e = tag.find('"', p);
            return e == std::string::npos ? "" : tag.substr(p, e - p);
        };
        struct QuestAttrs {
            std::string category, dungeon, resetBy, alias, maxRepeat;
            int id = 0;
            bool retired = false;
        };
        std::vector<QuestAttrs> quests;
        std::vector<std::pair<int, std::string>> questShards;
        const std::regex questRe("<quest\\s[^>]*?/?>");
        fs::path questDir = fs::path(dataPath) / "quest";
        for (const auto& entry : fs::directory_iterator(questDir, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            std::string name = entry.path().filename().string();
            if (name.compare(0, 10, "questdata.") != 0 ||
                name.size() < 15 || name.substr(name.size() - 4) != ".xml") continue;
            std::ifstream in(entry.path(), std::ios::binary);
            if (!in) continue;
            std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            for (auto it = std::sregex_iterator(xml.begin(), xml.end(), questRe);
                 it != std::sregex_iterator(); ++it) {
                const std::string& tag = it->str();
                QuestAttrs q;
                q.id = atoi(questAttr(tag, "id").c_str());
                q.category = questAttr(tag, "category");
                q.dungeon = questAttr(tag, "dungeon");
                q.resetBy = questAttr(tag, "reset-by-acquire-time");
                q.alias = questAttr(tag, "alias");
                q.retired = questAttr(tag, "retired") == "y";
                q.maxRepeat = questAttr(tag, "max-repeat");
                if (q.id > 0 && !q.alias.empty()) {
                    quests.push_back(q);
                    questShards.emplace_back(q.id, xml);
                }
            }
        }
        std::sort(quests.begin(), quests.end(), [](const QuestAttrs& a, const QuestAttrs& b) {
            return a.alias < b.alias;
        });
        quests.erase(std::unique(quests.begin(), quests.end(),
            [](const QuestAttrs& a, const QuestAttrs& b) { return a.alias == b.alias; }),
            quests.end());

        // dungeon-quest references are case-insensitive (some shards use Q_sub_...).
        std::set<std::string> dungeonQuestRefs;
        {
            std::ifstream in(fs::path(dataPath) / "dungeondata.xml", std::ios::binary);
            if (in) {
                std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                const std::regex refRe("dungeon-quest-difficulty-type-[0-9]+=\"([^\"]+)\"",
                                       std::regex::icase);
                for (auto it = std::sregex_iterator(xml.begin(), xml.end(), refRe);
                     it != std::sregex_iterator(); ++it) {
                    std::string v = it->str(1);
                    std::transform(v.begin(), v.end(), v.begin(), ::tolower);
                    dungeonQuestRefs.insert(v);
                }
            }
        }

        std::vector<int> dungeonNotIncluded, resetByAcquireTime, invalidRange;
        for (const QuestAttrs& q : quests) {
            if (q.category == "attraction" && !q.maxRepeat.empty() && q.maxRepeat != "-1")
                invalidRange.push_back(q.id);
            std::string lowerAlias = q.alias;
            std::transform(lowerAlias.begin(), lowerAlias.end(), lowerAlias.begin(), ::tolower);
            if (q.category == "dungeon" && !q.retired &&
                dungeonQuestRefs.find(lowerAlias) == dungeonQuestRefs.end())
                dungeonNotIncluded.push_back(q.id);
            if (q.category != "dungeon" && !q.resetBy.empty() && q.resetBy != "none")
                resetByAcquireTime.push_back(q.id);
        }
        // The original emits dungeon-not-included records in ascending quest-id order.
        std::sort(dungeonNotIncluded.begin(), dungeonNotIncluded.end());
        std::sort(resetByAcquireTime.begin(), resetByAcquireTime.end());
        questDungeonNotIncluded_ = std::move(dungeonNotIncluded);
        questResetByAcquireTime_ = std::move(resetByAcquireTime);
        std::sort(invalidRange.begin(), invalidRange.end());
        invalidQuestRange_ = std::move(invalidRange);

        // Case-level validations from the same shards:
        //   3621 "all objects are not npc in killed case" - the original's
        //        local_384 counts npc/env victims whose alias resolves; faction
        //        and unresolved aliases leave the count at zero.
        //   4189 "quest-decision ... cannot be set for party-broadcast case".
        auto lower = [](std::string s) {
            std::transform(s.begin(), s.end(), s.begin(), ::tolower);
            return s;
        };
        std::set<std::string> npcAliases, envAliases;
        for (const auto& entry : fs::directory_iterator(dataPath, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            std::string name = entry.path().filename().string();
            auto collect = [&](const std::string& prefix, std::set<std::string>& out) {
                if (name.compare(0, prefix.size(), prefix) != 0 ||
                    name.size() < prefix.size() + 4 ||
                    name.substr(name.size() - 4) != ".xml") return;
                std::ifstream in(entry.path(), std::ios::binary);
                if (!in) return;
                std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                const std::regex aliasRe("alias=\"([^\"]+)\"");
                for (auto it = std::sregex_iterator(xml.begin(), xml.end(), aliasRe);
                     it != std::sregex_iterator(); ++it) out.insert(lower(it->str(1)));
            };
            collect("npcdata", npcAliases);
            collect("zoneenv2data", envAliases);
        }
        const std::regex missionRe("<mission\\s[^>]*\\bid=\"(\\d+)\"[^>]*>([\\s\\S]*?)</mission>");
        const std::regex caseRe("<case\\s([^>]*?)/?>");
        std::vector<QuestCaseDiag> killedNoNpc, partyBroadcast;
        for (const auto& shard : questShards) {
            int questId = shard.first;
            const std::string& xml = shard.second;
            for (auto mi = std::sregex_iterator(xml.begin(), xml.end(), missionRe);
                 mi != std::sregex_iterator(); ++mi) {
                int missionId = atoi((*mi)[1].str().c_str());
                const std::string body = (*mi)[2].str();
                int caseIndex = 0;
                for (auto ci = std::sregex_iterator(body.begin(), body.end(), caseRe);
                     ci != std::sregex_iterator(); ++ci, ++caseIndex) {
                    const std::string tag = (*ci)[1].str();
                    std::string type = questAttr("<case " + tag + ">", "type");
                    std::string decision = questAttr("<case " + tag + ">", "quest-decision");
                    std::string failDecision = questAttr("<case " + tag + ">", "fail-quest-decision");
                    questCaseDecisions_[{questId, missionId}].push_back(Utf8ToWide(decision));
                    {
                        std::string obj = questAttr("<case " + tag + ">", "object2");
                        if (obj.empty()) obj = questAttr("<case " + tag + ">", "object");
                        questCaseObjects_[{questId, missionId, caseIndex}] = Utf8ToWide(obj);
                        questCaseFailDecisions_[{questId, missionId, caseIndex}] =
                            Utf8ToWide(failDecision);
                        if (type == "env-entered" &&
                            obj.compare(0, 9, "zoneenv2:") != 0)
                            invalidEnv2Cases_.insert({questId, missionId, caseIndex});
                        if (type == "enter-zone" && obj.compare(0, 5, "zone:") == 0) {
                            std::string z = lower(obj.substr(5));
                            if (!zoneAliasIds_.count(z))
                                invalidZoneCases_.insert({questId, missionId, caseIndex});
                        }
                    }
                    if (!decision.empty() || !failDecision.empty()) {
                        std::string pb = questAttr("<case " + tag + ">", "party-broadcast");
                        if (pb == "y") {
                            QuestCaseDiag d;
                            d.quest = questId; d.mission = missionId; d.caseIndex = caseIndex;
                            d.decision = Utf8ToWide(decision);
                            d.failDecision = Utf8ToWide(failDecision);
                            partyBroadcast.push_back(d);
                        }
                    }
                    if (type != "killed") continue;
                    static const char* kObjAttrs[] = {"object2", "object2-1", "object2-2",
                                                      "object2-3", "object2-4", "object2-5"};
                    int valid = 0, present = 0;
                    for (const char* attr : kObjAttrs) {
                        std::string v = questAttr("<case " + tag + ">", attr);
                        if (v.empty()) continue;
                        ++present;
                        if (v.compare(0, 4, "npc:") == 0) {
                            if (npcAliases.count(lower(v.substr(4)))) ++valid;
                        } else if (v.compare(0, 9, "zoneenv2:") == 0) {
                            if (envAliases.count(lower(v.substr(9)))) ++valid;
                        }
                    }
                    if (present > 0 && valid == 0) {
                        QuestCaseDiag d;
                        d.quest = questId; d.mission = missionId; d.caseIndex = caseIndex;
                        killedNoNpc.push_back(d);
                    }
                }
            }
        }
        auto byCase = [](const QuestCaseDiag& a, const QuestCaseDiag& b) {
            if (a.quest != b.quest) return a.quest < b.quest;
            if (a.mission != b.mission) return a.mission < b.mission;
            return a.caseIndex < b.caseIndex;
        };
        std::sort(killedNoNpc.begin(), killedNoNpc.end(), byCase);
        std::sort(partyBroadcast.begin(), partyBroadcast.end(), byCase);
        questKilledNoNpc_ = std::move(killedNoNpc);
        questPartyBroadcastDecision_ = std::move(partyBroadcast);

        // DataManager.cpp,5178: for each retired mission-step, the original forwards
        // the exception decision of the next (lowest id greater) non-retired step.
        // "next" is by step id, not file order. Zone ids come from zone/<id>/zonedata.*.
        std::map<std::string, int> zoneIds;
        {
            fs::path zoneRoot = fs::path(dataPath) / "zone";
            for (const auto& dir : fs::directory_iterator(zoneRoot, ec)) {
                if (!dir.is_directory(ec)) continue;
                std::string dirName = dir.path().filename().string();
                if (dirName.empty() || !std::all_of(dirName.begin(), dirName.end(), ::isdigit)) continue;
                int zid = atoi(dirName.c_str());
                for (const auto& file : fs::directory_iterator(dir.path(), ec)) {
                    std::string fn = file.path().filename().string();
                    if (fn.compare(0, 9, "zonedata.") != 0 ||
                        fn.substr(fn.size() - 4) != ".xml") continue;
                    std::ifstream in(file.path(), std::ios::binary);
                    if (!in) continue;
                    std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                    const std::regex aliasRe("alias=\"([^\"]+)\"");
                    for (auto it = std::sregex_iterator(xml.begin(), xml.end(), aliasRe);
                         it != std::sregex_iterator(); ++it) zoneIds[lower(it->str(1))] = zid;
                }
            }
        }
        struct Step { int id; bool retired; std::string body; };
        const std::regex stepRe("<mission-step\\s([^>]*)>([\\s\\S]*?)</mission-step>");
        std::vector<RetiredStepDiag> retiredSteps;
        for (const auto& shard : questShards) {
            int questId = shard.first;
            const std::string& xml = shard.second;
            std::vector<Step> steps;
            for (auto si = std::sregex_iterator(xml.begin(), xml.end(), stepRe);
                 si != std::sregex_iterator(); ++si) {
                std::string tag = "<mission-step " + (*si)[1].str() + ">";
                int sid = atoi(questAttr(tag, "id").c_str());
                if (sid > 0) steps.push_back({sid, questAttr(tag, "retired") == "y", (*si)[2].str()});
            }
            std::sort(steps.begin(), steps.end(), [](const Step& a, const Step& b) {
                return a.id < b.id;
            });
            for (size_t i = 0; i < steps.size(); ++i) {
                if (!steps[i].retired) continue;
                const Step* next = nullptr;
                for (const Step& s : steps) if (s.id > steps[i].id && !s.retired) { next = &s; break; }
                if (!next) continue;
                std::smatch mm;
                if (!std::regex_search(next->body, mm, missionRe)) continue;
                int mid = atoi(mm[1].str().c_str());
                int caseIndex = 0;
                for (auto ci = std::sregex_iterator(next->body.begin(), next->body.end(), caseRe);
                     ci != std::sregex_iterator(); ++ci, ++caseIndex) {
                    std::string tag = "<case " + (*ci)[1].str() + ">";
                    std::string dec = questAttr(tag, "quest-decision");
                    std::string obj = questAttr(tag, "object");
                    if (dec.size() < 4 || dec.compare(dec.size() - 4, 4, "_exc") != 0 ||
                        obj.compare(0, 5, "zone:") != 0) continue;
                    auto zit = zoneIds.find(lower(obj.substr(5)));
                    if (zit == zoneIds.end()) continue;
                    RetiredStepDiag d;
                    d.quest = questId; d.retiredStep = steps[i].id; d.nextStep = next->id;
                    d.mission = mid; d.caseIndex = caseIndex; d.zoneId = zit->second;
                    d.decision = Utf8ToWide(dec);
                    retiredSteps.push_back(d);
                }
            }
        }
        std::sort(retiredSteps.begin(), retiredSteps.end(),
            [](const RetiredStepDiag& a, const RetiredStepDiag& b) {
                if (a.quest != b.quest) return a.quest < b.quest;
                if (a.retiredStep != b.retiredStep) return a.retiredStep < b.retiredStep;
                return a.nextStep < b.nextStep;
            });
        questRetiredStepDecisions_ = std::move(retiredSteps);

        // Convoy validations: cases whose object is not a zone.
        const std::regex stepFailRe("<mission-step-fail\\b[^>]*>([\\s\\S]*?)</mission-step-fail>");
        const std::regex stepRe2("<mission-step\\s([^>]*)\\bid=\"(\\d+)\"([^>]*)>([\\s\\S]*?)</mission-step>");
        for (const auto& shard : questShards) {
            int questId = shard.first;
            const std::string& xml = shard.second;
            for (auto mi = std::sregex_iterator(xml.begin(), xml.end(), missionRe);
                 mi != std::sregex_iterator(); ++mi) {
                int mid = atoi((*mi)[1].str().c_str());
                const std::string missionBody = (*mi)[2].str();
                if (missionBody.find("<fixed-reward") != std::string::npos)
                    missionsWithFixedReward_.insert({questId, mid});
                if (missionBody.find("<completion-loss") != std::string::npos)
                    missionsWithCompletionLoss_.insert({questId, mid});
                int ci = 0;
                for (auto it = std::sregex_iterator(missionBody.begin(), missionBody.end(), caseRe);
                     it != std::sregex_iterator(); ++it, ++ci) {
                    std::string tag = "<case " + (*it)[1].str() + ">";
                    if (questAttr(tag, "type") != "convoy-arrived") continue;
                    std::string obj = questAttr(tag, "object2");
                    if (obj.empty()) obj = questAttr(tag, "object");
                    if (obj.compare(0, 5, "zone:") == 0) continue;
                    convoyDiags_.push_back({questId, mid, ci, false});
                }
            }
            for (auto si = std::sregex_iterator(xml.begin(), xml.end(), stepRe2);
                 si != std::sregex_iterator(); ++si) {
                int sid = atoi((*si)[2].str().c_str());
                const std::string stepBody = (*si)[4].str();
                for (auto fi = std::sregex_iterator(stepBody.begin(), stepBody.end(), stepFailRe);
                     fi != std::sregex_iterator(); ++fi) {
                    const std::string failBody = (*fi)[1].str();
                    int ci = 0;
                    for (auto it = std::sregex_iterator(failBody.begin(), failBody.end(), caseRe);
                         it != std::sregex_iterator(); ++it, ++ci) {
                        std::string tag = "<case " + (*it)[1].str() + ">";
                        if (questAttr(tag, "type") != "convoy-failed") continue;
                        std::string obj = questAttr(tag, "object2");
                        if (obj.empty()) obj = questAttr(tag, "object");
                        if (obj.compare(0, 5, "zone:") == 0) continue;
                        convoyDiags_.push_back({questId, sid, ci, true});
                    }
                }
            }
        }
        std::sort(convoyDiags_.begin(), convoyDiags_.end(),
            [](const ConvoyDiag& a, const ConvoyDiag& b) {
                if (a.quest != b.quest) return a.quest < b.quest;
                if (a.failed != b.failed) return !a.failed;
                if (a.step != b.step) return a.step < b.step;
                return a.caseIndex < b.caseIndex;
            });
    }

    // --- GeoWorld.cpp,2502 "construct cube": derived from each zone's sector
    // bounds. The original divides the span into 22-unit sight cubes and forces
    // a single cube when both axes are below four cells.
    {
        fs::path zoneRoot = fs::path(dataPath) / "zone";
        for (const auto& dir : fs::directory_iterator(zoneRoot, ec)) {
            if (!dir.is_directory(ec)) continue;
            std::string dirName = dir.path().filename().string();
            if (dirName.empty() || !std::all_of(dirName.begin(), dirName.end(), ::isdigit)) continue;
            for (const auto& file : fs::directory_iterator(dir.path(), ec)) {
                std::string fn = file.path().filename().string();
                if (fn.compare(0, 9, "zonedata.") != 0 || fn.substr(fn.size() - 4) != ".xml") continue;
                std::ifstream in(file.path(), std::ios::binary);
                if (!in) continue;
                std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                std::smatch rec;
                if (!std::regex_search(xml, rec, recordRe)) continue;
                const std::string& line = rec.str();
                {
                    ZoneDetail detail;
                    detail.alias = Utf8ToWide(Attr(line, "alias"));
                    {
                        std::string za = Attr(line, "alias");
                        std::transform(za.begin(), za.end(), za.begin(), ::tolower);
                        zoneAliasIds_[za] = atoi(dirName.c_str());
                    }
                    std::string ty = Attr(line, "zone-type2");
                    detail.type2 = ty == "none" ? 0 : ty == "persistent" ? 1 :
                                   ty == "single" ? 2 : ty == "instant" ? 3 : 0;
                    std::string tyStr = ty == "none" ? "unknown" : ty;
                    tyStr.resize(10, ' ');  // original pads zone-type2-str to 10 chars
                    detail.type2Str = Utf8ToWide(tyStr);
                    detail.maxChannel = atoi(Attr(line, "max-channel").c_str());
                    detail.xmin = atoi(Attr(line, "sector-xmin").c_str()) * 64;
                    detail.xmax = (atoi(Attr(line, "sector-xmax").c_str()) + 1) * 64;
                    detail.ymin = atoi(Attr(line, "sector-ymin").c_str()) * 64;
                    detail.ymax = (atoi(Attr(line, "sector-ymax").c_str()) + 1) * 64;
                    zoneDetails_[atoi(dirName.c_str())] = detail;
                }
                int nx = 1, ny = 1;
                if (Attr(line, "sight-cube") == "y") {
                    auto span = [](const std::string& l, const char* lo, const char* hi) -> int {
                        return atoi(Attr(l, hi).c_str()) - atoi(Attr(l, lo).c_str());
                    };
                    int xs = span(line, "sector-xmin", "sector-xmax");
                    int ys = span(line, "sector-ymin", "sector-ymax");
                    auto cells = [](int s) { return (s + 23) / 22; };
                    nx = cells(xs); ny = cells(ys);
                    if (nx < 4 && ny < 4) nx = ny = 1;
                }
                const std::string ty = Attr(line, "zone-type2");
                CubeRecord c;
                c.zoneId = atoi(dirName.c_str());
                c.type2 = ty == "none" ? 0 : ty == "persistent" ? 1 :
                          ty == "single" ? 2 : ty == "instant" ? 3 : 0;
                c.xSize = nx; c.ySize = ny; c.count = nx * ny;
                cubes_.push_back(c);
            }
        }
        std::sort(cubes_.begin(), cubes_.end(), [](const CubeRecord& a, const CubeRecord& b) {
            return a.zoneId < b.zoneId;
        });
        for (const auto& z : zoneDetails_) {
            if (z.second.type2 == 1 && z.second.maxChannel == 0)
                persistentZeroChannel_.push_back({z.first});
        }
        std::sort(persistentZeroChannel_.begin(), persistentZeroChannel_.end(),
            [](const SimpleZoneDiag& a, const SimpleZoneDiag& b) { return a.zone < b.zone; });
    }

    // --- DataManager.cpp,11836: zones that define neither a <respawn/> element
    // nor a resolvable respawn-zone reference and are not referenced by any
    // respawn record (the original's runtime flag array).
    {
        std::set<std::string> respawnAliases;
        std::set<int> flaggedZones;
        fs::path zoneRoot = fs::path(dataPath) / "zone";
        for (const auto& dir : fs::directory_iterator(zoneRoot, ec)) {
            if (!dir.is_directory(ec)) continue;
            for (const auto& file : fs::directory_iterator(dir.path(), ec)) {
                std::string fn = file.path().filename().string();
                if (fn.compare(0, 15, "zonerespawndata") != 0 ||
                    fn.substr(fn.size() - 4) != ".xml") continue;
                std::ifstream in(file.path(), std::ios::binary);
                if (!in) continue;
                std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                const std::regex aliasRe("alias=\"([^\"]+)\"");
                for (auto it = std::sregex_iterator(xml.begin(), xml.end(), aliasRe);
                     it != std::sregex_iterator(); ++it) {
                    std::string v = it->str(1);
                    std::transform(v.begin(), v.end(), v.begin(), ::tolower);
                    respawnAliases.insert(v);
                }
                const std::regex zoneAttr("zone=\"([0-9]+)\"");
                for (auto it = std::sregex_iterator(xml.begin(), xml.end(), zoneAttr);
                     it != std::sregex_iterator(); ++it)
                    flaggedZones.insert(atoi((*it)[1].str().c_str()));
            }
        }
        for (const auto& dir : fs::directory_iterator(zoneRoot, ec)) {
            if (!dir.is_directory(ec)) continue;
            std::string name = dir.path().filename().string();
            if (name.empty() || !std::all_of(name.begin(), name.end(), ::isdigit)) continue;
            int zid = atoi(name.c_str());
            for (const auto& file : fs::directory_iterator(dir.path(), ec)) {
                std::string fn = file.path().filename().string();
                if (fn.compare(0, 9, "zonedata.") != 0 || fn.substr(fn.size() - 4) != ".xml") continue;
                std::ifstream in(file.path(), std::ios::binary);
                if (!in) continue;
                std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                if (xml.find("<respawn") != std::string::npos) continue;
                std::smatch rec;
                if (!std::regex_search(xml, rec, recordRe)) continue;
                std::string rp = Attr(rec.str(), "respawn");
                std::transform(rp.begin(), rp.end(), rp.begin(), ::tolower);
                bool resolvable = !rp.empty() && respawnAliases.count(rp);
                if (!resolvable && !flaggedZones.count(zid)) respawnDiags_.push_back({zid});
            }
        }
        std::sort(respawnDiags_.begin(), respawnDiags_.end(),
            [](const SimpleZoneDiag& a, const SimpleZoneDiag& b) { return a.zone < b.zone; });
    }

    // --- invalid zone-type for dungeons (none) and caves (persistent), and
    // message-district zone ids that do not resolve.
    {
        auto exactAttr = [](const std::string& tag, const char* name) -> std::string {
            std::string needle = std::string(" ") + name + "=\"";
            size_t p = tag.find(needle);
            if (p == std::string::npos) return "";
            p += needle.size();
            size_t e = tag.find('"', p);
            return e == std::string::npos ? "" : tag.substr(p, e - p);
        };
        auto zoneIdOf = [&](const std::string& value) -> int {
            std::string v = value;
            std::transform(v.begin(), v.end(), v.begin(), ::tolower);
            if (!v.empty() && std::all_of(v.begin(), v.end(), ::isdigit)) return atoi(v.c_str());
            auto it = zoneAliasIds_.find(v);
            return it == zoneAliasIds_.end() ? 0 : it->second;
        };
        auto zoneTypeOf = [&](int zid) -> int {
            auto it = zoneDetails_.find(zid);
            return it == zoneDetails_.end() ? -1 : it->second.type2;
        };
        for (const char* name : {"dungeondata.xml", "cavedata.xml"}) {
            std::ifstream in(fs::path(dataPath) / name, std::ios::binary);
            if (!in) continue;
            std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            for (auto it = std::sregex_iterator(xml.begin(), xml.end(), recordRe);
                 it != std::sregex_iterator(); ++it) {
                const std::string line = it->str();
                int id = atoi(exactAttr(line, "id").c_str());
                int zid = zoneIdOf(exactAttr(line, "zone-1"));
                int ty = zoneTypeOf(zid);
                if (ty == 0 && std::string(name) == "dungeondata.xml")
                    dungeonInvalidZoneType_.push_back({id, zid});
                if (ty == 1 && std::string(name) == "cavedata.xml")
                    caveInvalidZoneType_.push_back({id, zid});
            }
        }
        {
            std::ifstream in(fs::path(dataPath) / "messagebyitemdistrictdata.xml", std::ios::binary);
            if (in) {
                std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                const std::regex zoneAttr("zone[0-9]+-([0-9]+)=\"([0-9]+)\"");
                for (auto it = std::sregex_iterator(xml.begin(), xml.end(), recordRe);
                     it != std::sregex_iterator(); ++it) {
                    const std::string line = it->str();
                    int key = atoi(Attr(line, "id").c_str());
                    for (auto zi = std::sregex_iterator(line.begin(), line.end(), zoneAttr);
                         zi != std::sregex_iterator(); ++zi) {
                        int zid = atoi((*zi)[2].str().c_str());
                        if (zoneDetails_.count(zid)) continue;
                        messageNotFound_.push_back({key, atoi((*zi)[1].str().c_str()), zid});
                    }
                }
            }
        }
    }

    // --- DataManager.cpp,4318: quest transits whose zone alias does not resolve.
    // Some quest shards carry trailing garbage after the alias; the original
    // resolves the ASCII prefix, so match on that.
    {
        const std::regex transitRe("<transit\\s([^>]*?)/?>");
        const std::regex firstQuestRe("<quest\\s[^>]*/?>");
        fs::path questDir = fs::path(dataPath) / "quest";
        for (const auto& entry : fs::directory_iterator(questDir, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            std::string name = entry.path().filename().string();
            if (name.compare(0, 10, "questdata.") != 0 ||
                name.substr(name.size() - 4) != ".xml") continue;
            std::ifstream in(entry.path(), std::ios::binary);
            if (!in) continue;
            std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            std::smatch q;
            if (!std::regex_search(xml, q, firstQuestRe)) continue;
            int qid = atoi(Attr(q.str(), "id").c_str());
            for (auto it = std::sregex_iterator(xml.begin(), xml.end(), transitRe);
                 it != std::sregex_iterator(); ++it) {
                std::string tag = "<transit " + it->str(1) + ">";
                std::string zone = Attr(tag, "zone");
                if (zone.empty()) continue;
                std::string prefix;
                for (char ch : zone) {
                    if (isalnum((unsigned char)ch) || ch == '_') prefix.push_back(ch);
                    else break;
                }
                std::transform(prefix.begin(), prefix.end(), prefix.begin(), ::tolower);
                int tid = atoi(Attr(tag, "id").c_str());
                questTransitZones_[{qid, tid}] = zoneAliasIds_.count(prefix)
                    ? zoneAliasIds_[prefix] : 0;
                if (zoneAliasIds_.count(prefix)) continue;
                questTransits_.push_back({qid, tid});
            }
            const std::regex failRe("<mission-step-fail\\s([^>]*?)/?>");
            for (auto it = std::sregex_iterator(xml.begin(), xml.end(), failRe);
                 it != std::sregex_iterator(); ++it) {
                std::string dec = Attr(it->str(), "quest-decision");
                if (!dec.empty()) missionStepFailDecisions_[qid] = Utf8ToWide(dec);
            }
        }
        std::sort(questTransits_.begin(), questTransits_.end(),
            [](const QuestTransitDiag& a, const QuestTransitDiag& b) {
                if (a.quest != b.quest) return a.quest < b.quest;
                return a.transit < b.transit;
            });
    }

    // --- GeoWorld.cpp,1876 "invalid env2spawn": env2 is resolved in the global
    // zoneenv2data tables, env2place in the zone-scoped placedata tables. Only
    // spawns belonging to loaded zones are checked, in zone/id order.
    {
        auto lowerEnv = [](std::string s) {
            std::transform(s.begin(), s.end(), s.begin(), ::tolower);
            return s;
        };
        std::set<std::string> env2Aliases, placeAliases;
        std::map<std::string, std::pair<int, int>> placePositions;
        for (const char* name : {"zoneenv2data.xml", "zoneenv2data(nation).xml"}) {
            std::ifstream in(fs::path(dataPath) / name, std::ios::binary);
            if (!in) continue;
            std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            const std::regex aliasRe("alias=\"([^\"]+)\"");
            for (auto it = std::sregex_iterator(xml.begin(), xml.end(), aliasRe);
                 it != std::sregex_iterator(); ++it) {
                std::string v = it->str(1);
                std::transform(v.begin(), v.end(), v.begin(), ::tolower);
                env2Aliases.insert(v);
            }
        }
        env2Aliases_ = env2Aliases;
        {
            fs::path zoneRoot = fs::path(dataPath) / "zone";
            for (const auto& dir : fs::directory_iterator(zoneRoot, ec)) {
                if (!dir.is_directory(ec)) continue;
                for (const auto& file : fs::directory_iterator(dir.path(), ec)) {
                    std::string fn = file.path().filename().string();
                    if (fn.compare(0, 17, "zoneenv2placedata") != 0 ||
                        fn.substr(fn.size() - 4) != ".xml") continue;
                    std::ifstream in(file.path(), std::ios::binary);
                    if (!in) continue;
                    std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                    const std::regex aliasRe("alias=\"([^\"]+)\"");
                    for (auto it = std::sregex_iterator(xml.begin(), xml.end(), aliasRe);
                         it != std::sregex_iterator(); ++it) {
                        std::string v = it->str(1);
                        std::transform(v.begin(), v.end(), v.begin(), ::tolower);
                        placeAliases.insert(v);
                    }
                    const std::regex recRe("<record\\b[^>]*/?>");
                    for (auto it = std::sregex_iterator(xml.begin(), xml.end(), recRe);
                         it != std::sregex_iterator(); ++it) {
                        std::string alias = Attr(it->str(), "alias");
                        std::string point = Attr(it->str(), "action-point");
                        if (alias.empty() || point.empty()) continue;
                        std::stringstream ss(point);
                        std::vector<int> nums; std::string tok;
                        while (std::getline(ss, tok, ',')) nums.push_back(atoi(tok.c_str()));
                        if (nums.size() >= 2) placePositions[lowerEnv(alias)] = {nums[0], nums[1]};
                    }
                }
            }
        }
        std::set<int> loadedZones;
        for (const CubeRecord& c : cubes_) loadedZones.insert(c.zoneId);
        struct Spawn { int zone, id; std::string alias, env2, place; };
        std::vector<Spawn> spawns;
        {
            std::ifstream in(fs::path(dataPath) / "zoneenv2spawndata.xml", std::ios::binary);
            if (in) {
                std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                for (auto it = std::sregex_iterator(xml.begin(), xml.end(), recordRe);
                     it != std::sregex_iterator(); ++it) {
                    std::string line = it->str();
                    std::string alias = Attr(line, "alias");
                    if (alias.empty()) continue;
                    Spawn s;
                    s.zone = atoi(Attr(line, "zone").c_str());
                    s.id = atoi(Attr(line, "id").c_str());
                    s.alias = alias;
                    s.env2 = Attr(line, "env2");
                    s.place = Attr(line, "env2place");
                    if (loadedZones.count(s.zone)) spawns.push_back(s);
                }
            }
        }
        auto has = [](const std::set<std::string>& set, const std::string& key) {
            std::string k = key;
            std::transform(k.begin(), k.end(), k.begin(), ::tolower);
            return set.count(k) != 0;
        };
        struct Derived { int zone, id, e2, ep; std::wstring alias; };
        std::vector<Derived> derived;
        for (const Spawn& s : spawns) {
            int e2 = has(env2Aliases, s.env2) ? 1 : 0;
            int ep = has(placeAliases, s.place) ? 1 : 0;
            if (e2 && ep) continue;
            derived.push_back({s.zone, s.id, e2, ep, Utf8ToWide(s.alias)});
        }
        std::sort(derived.begin(), derived.end(), [](const Derived& a, const Derived& b) {
            if (a.zone != b.zone) return a.zone < b.zone;
            return a.id < b.id;
        });
        for (const Derived& d : derived)
            env2SpawnDiags_.push_back({d.e2, d.ep, d.alias});

        // DataManager.cpp,11911: each spawn's resolved env2place position must
        // lie inside the zone's sector bounds (scaled by 64, max exclusive).
        struct PosDiag { int zone, id, xmin, ymin, xmax, ymax; };
        std::vector<PosDiag> posDiags;
        for (const Spawn& s : spawns) {
            auto pit = placePositions.find(lowerEnv(s.place));
            if (pit == placePositions.end()) continue;
            int x = pit->second.first, y = pit->second.second;
            if (x == 0 && y == 0) continue;
            auto zit = zoneDetails_.find(s.zone);
            if (zit == zoneDetails_.end()) continue;
            const ZoneDetail& z = zit->second;
            if (x < z.xmin || x >= z.xmax || y < z.ymin || y >= z.ymax)
                posDiags.push_back({s.zone, s.id, z.xmin, z.ymin, z.xmax, z.ymax});
        }
        std::sort(posDiags.begin(), posDiags.end(), [](const PosDiag& a, const PosDiag& b) {
            if (a.zone != b.zone) return a.zone < b.zone;
            return a.id < b.id;
        });
        for (const PosDiag& d : posDiags)
            zonePositionDiags_.push_back({d.zone, d.id, d.xmin, d.ymin, d.xmax, d.ymax});
    }

    // --- the original's DifficultyNpcBrainCombatParametersTable reports one
    // "failed to read alias" record per <record> with no alias attribute, using the
    // source line number directly. Derive these from the real XML instead of replaying.
    {
        fs::path file = fs::path(dataPath) / "difficultytypenpcbraincombatparametersdata.xml";
        std::ifstream in(file);
        if (in) {
            std::string line;
            int lineNo = 0;
            while (std::getline(in, line)) {
                ++lineNo;
                if (line.find("<record") == std::string::npos) continue;
                if (line.find("alias=\"") == std::string::npos)
                    difficultyAliasErrors_.push_back(lineNo);
            }
        }
    }

    // --- challenge-list week count: the original logs one record with the number
    // of week* challenge-type rows.
    {
        fs::path file = fs::path(dataPath) / "challengelistdata.xml";
        std::ifstream in(file);
        if (in) {
            std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            const std::regex rec("<record\\b[^>]*/?>");
            for (auto it = std::sregex_iterator(xml.begin(), xml.end(), rec);
                 it != std::sregex_iterator(); ++it) {
                std::string type = Attr(it->str(), "challenge-type");
                if (type.compare(0, 4, "week") == 0) ++challengeWeekCount_;
            }
        }
    }

    // --- battlefield grades: the original validates by grade, emitting one record
    // per season type for each grade (occupation-war=4, capture-the-flag=7).
    {
        fs::path file = fs::path(dataPath) / "battlefieldgradedata.xml";
        std::ifstream in(file);
        if (in) {
            std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            const std::regex rec("<record\\b[^>]*/?>");
            std::vector<BattleGrade> byType[2];
            for (auto it = std::sregex_iterator(xml.begin(), xml.end(), rec);
                 it != std::sregex_iterator(); ++it) {
                std::string a = it->str();
                std::string type = Attr(a, "season-type");
                int slot = type == "party-battle-occupation-war" ? 0 :
                           type == "party-battle-capture-the-flag" ? 1 : -1;
                if (slot < 0) continue;
                BattleGrade g;
                g.seasonType = slot == 0 ? 4 : 7;
                g.grade = atoi(Attr(a, "grade").c_str());
                g.score = atoi(Attr(a, "score").c_str());
                g.bonus = atoi(Attr(a, "point-bonus-percent").c_str());
                byType[slot].push_back(g);
            }
            for (size_t i = 0; i < byType[0].size(); ++i) {
                battleGrades_.push_back(byType[0][i]);
                if (i < byType[1].size()) battleGrades_.push_back(byType[1][i]);
            }
        }
    }

    // --- attraction-group aliases: the original logs one "construct item usable"
    // record per XML row, in file order.
    {
        fs::path file = fs::path(dataPath) / "attractiongroupdata.xml";
        std::ifstream in(file);
        if (in) {
            std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            const std::regex rec("<record\\b[^>]*/?>");
            for (auto it = std::sregex_iterator(xml.begin(), xml.end(), rec);
                 it != std::sregex_iterator(); ++it) {
                std::string alias = Attr(it->str(), "alias");
                if (!alias.empty()) attractionGroups_.push_back(Utf8ToWide(alias));
            }
        }
    }

    // --- contents-escape penalty rows: the original logs one per XML record,
    // with contents-type being the 1-based record index.
    {
        fs::path file = fs::path(dataPath) / "contentsescapepenaltydata.xml";
        std::ifstream in(file);
        if (in) {
            std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            const std::regex rec("<record\\b[^>]*/?>");
            for (auto it = std::sregex_iterator(xml.begin(), xml.end(), rec);
                 it != std::sregex_iterator(); ++it) {
                std::string score = Attr(it->str(), "penalty-score");
                if (!score.empty()) penaltyScores_.push_back(atoi(score.c_str()));
            }
        }
    }

    // --- newbie-care rows that the original reports as having an invalid reward ---
    {
        fs::path file = fs::path(dataPath) / "newbiecaredata.xml";
        std::ifstream in(file);
        if (in) {
            std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            const std::regex rec("<record\\b[^>]*/?>");
            for (auto it = std::sregex_iterator(xml.begin(), xml.end(), rec);
                 it != std::sregex_iterator(); ++it) {
                std::string line = it->str();
                std::string id = Attr(line, "id");
                std::string alias = Attr(line, "alias");
                if (!id.empty()) {
                    NewbieCare n; n.id = atoi(id.c_str()); n.alias = Utf8ToWide(alias);
                    newbieCare_.push_back(n);
                }
            }
        }
    }

    // --- DataManager.cpp,9359: one record per item-usable-group in file order.
    {
        std::ifstream in(fs::path(dataPath) / "itemusablegroupdata.xml", std::ios::binary);
        if (in) {
            std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            for (auto it = std::sregex_iterator(xml.begin(), xml.end(), recordRe);
                 it != std::sregex_iterator(); ++it) {
                std::string alias = Attr(it->str(), "alias");
                if (!alias.empty()) itemUsableGroups_.push_back(Utf8ToWide(alias));
            }
        }
    }

    // --- DataManager.cpp,11398: default rating score groups. The numeric
    // season-contents-type mapping and the next group's min-1 as max come from
    // the decompiled loader.
    {
        std::ifstream in(fs::path(dataPath) / "defaultratingscoregroupdata.xml", std::ios::binary);
        if (in) {
            std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            struct Row { std::string season; int group, min, def, placement; };
            std::vector<Row> rows;
            for (auto it = std::sregex_iterator(xml.begin(), xml.end(), recordRe);
                 it != std::sregex_iterator(); ++it) {
                const std::string line = it->str();
                Row r;
                r.season = Attr(line, "season-contents-type");
                r.group = atoi(Attr(line, "group-id").c_str());
                r.min = atoi(Attr(line, "min-rating-score").c_str());
                r.def = atoi(Attr(line, "default-rating-score").c_str());
                r.placement = Attr(line, "is-placement-test") == "y" ? 1 : 0;
                rows.push_back(r);
            }
            auto seasonNum = [](const std::string& s) {
                if (s == "duel-death-match-1vs1") return 1;
                if (s == "duel-tag-match-3vs3") return 3;
                if (s == "party-battle-capture-the-flag") return 4;
                if (s == "party-battle-occupation-war") return 7;
                return 0;
            };
            for (size_t i = 0; i < rows.size(); ++i) {
                int mx = 2147483647;
                for (const Row& n : rows) {
                    if (n.season == rows[i].season && n.group == rows[i].group + 1) {
                        mx = n.min - 1; break;
                    }
                }
                ratingScoreGroups_.push_back({seasonNum(rows[i].season), rows[i].group,
                    rows[i].min, mx, rows[i].def, rows[i].placement});
            }
            std::sort(ratingScoreGroups_.begin(), ratingScoreGroups_.end(),
                [](const RatingScoreGroup& a, const RatingScoreGroup& b) {
                    if (a.groupId != b.groupId) return a.groupId < b.groupId;
                    return a.seasonType < b.seasonType;
                });
        }
    }

    // --- raid dungeon hidden fields: one record per boss step, with the boss's
    // full alias resolved from bossnpcdata.xml and the zone id from its alias.
    {
        std::set<std::wstring> bossAliases;
        {
            std::ifstream in(fs::path(dataPath) / "bossnpcdata.xml", std::ios::binary);
            if (in) {
                std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                const std::regex aliasRe("alias=\"([^\"]+)\"");
                for (auto it = std::sregex_iterator(xml.begin(), xml.end(), aliasRe);
                     it != std::sregex_iterator(); ++it) bossAliases.insert(Utf8ToWide(it->str(1)));
            }
        }
        std::ifstream in(fs::path(dataPath) / "raiddungeondata.xml", std::ios::binary);
        if (in) {
            std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            for (auto it = std::sregex_iterator(xml.begin(), xml.end(), recordRe);
                 it != std::sregex_iterator(); ++it) {
                const std::string line = it->str();
                int rid = atoi(Attr(line, "id").c_str());
                if (rid <= 0) continue;
                for (int step = 1; step <= 4; ++step) {
                    std::string base = Attr(line, ("boss-npc-" + std::to_string(step)).c_str());
                    if (base.empty()) continue;
                    std::string wbase = base;
                    std::transform(wbase.begin(), wbase.end(), wbase.begin(), ::towlower);
                    std::wstring full;
                    for (const std::wstring& a : bossAliases) {
                        std::string narrow(a.begin(), a.end());
                        std::transform(narrow.begin(), narrow.end(), narrow.begin(), ::tolower);
                        if (narrow.compare(0, wbase.size() + 5, wbase + "_boss") == 0) {
                            full = a; break;
                        }
                    }
                    if (full.empty()) full = Utf8ToWide(base + "_BossNPC");
                    std::string zone = Attr(line, ("zone-" + std::to_string(step)).c_str());
                    std::transform(zone.begin(), zone.end(), zone.begin(), ::tolower);
                    int zid = zoneAliasIds_.count(zone) ? zoneAliasIds_[zone] : 0;
                    raidSteps_.push_back({rid, step, zid, full});
                    raidAttractionKeys_.push_back(rid);
                }
            }
        }
    }

    // --- DataManager.cpp,10569/10594: duplicate zone ids in the message-by-item
    // district table, reported in zone-index order with the record's id as key.
    {
        std::ifstream in(fs::path(dataPath) / "messagebyitemdistrictdata.xml", std::ios::binary);
        if (in) {
            std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            const std::regex zoneAttr("zone[0-9]+-([0-9]+)=\"([0-9]+)\"");
            std::set<int> seen;
            for (auto it = std::sregex_iterator(xml.begin(), xml.end(), recordRe);
                 it != std::sregex_iterator(); ++it) {
                const std::string line = it->str();
                int key = atoi(Attr(line, "id").c_str());
                std::vector<std::pair<int, int>> zones;
                for (auto zi = std::sregex_iterator(line.begin(), line.end(), zoneAttr);
                     zi != std::sregex_iterator(); ++zi)
                    zones.push_back({atoi((*zi)[1].str().c_str()), atoi((*zi)[2].str().c_str())});
                std::sort(zones.begin(), zones.end());
                for (const auto& z : zones) {
                    if (seen.count(z.second)) messageDups_.push_back({key, z.first, z.second});
                    else seen.insert(z.second);
                }
            }
        }
    }

    // --- DataManager.cpp,11659: dungeons whose quest reference does not resolve.
    {
        std::set<int> questIds;
        fs::path questDir = fs::path(dataPath) / "quest";
        for (const auto& e : fs::directory_iterator(questDir, ec)) {
            if (!e.is_regular_file(ec)) continue;
            std::string fn = e.path().filename().string();
            if (fn.compare(0, 10, "questdata.") != 0 || fn.substr(fn.size() - 4) != ".xml") continue;
            std::ifstream in(e.path(), std::ios::binary);
            if (!in) continue;
            std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            std::smatch m;
            if (std::regex_search(xml, m, std::regex("<quest\\s[^>]*\\bid=\"(\\d+)\"")))
                questIds.insert(atoi(m[1].str().c_str()));
        }
        std::ifstream in(fs::path(dataPath) / "dungeondata.xml", std::ios::binary);
        if (in) {
            std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            for (auto it = std::sregex_iterator(xml.begin(), xml.end(), recordRe);
                 it != std::sregex_iterator(); ++it) {
                const std::string line = it->str();
                bool bad = false;
                const std::regex refRe("dungeon-quest-[a-z0-9-]*=\"q_sub_(\\d+)\"", std::regex::icase);
                for (auto ri = std::sregex_iterator(line.begin(), line.end(), refRe);
                     ri != std::sregex_iterator(); ++ri)
                    if (!questIds.count(atoi((*ri)[1].str().c_str()))) bad = true;
                if (bad) {
                    std::string needle = " id=\"";
                    size_t p = line.find(needle);
                    int did = (p == std::string::npos) ? 0 :
                        atoi(line.c_str() + p + needle.size());
                    invalidDungeonQuest_.push_back({did});
                }
            }
        }
    }
    // --- DataManager.cpp,11673: instant dungeons with unresolvable reentrance pcspawn.
    {
        std::set<std::string> pcspawns;
        fs::path zoneRoot = fs::path(dataPath) / "zone";
        for (const auto& dir : fs::directory_iterator(zoneRoot, ec)) {
            if (!dir.is_directory(ec)) continue;
            for (const auto& f : fs::directory_iterator(dir.path(), ec)) {
                std::string fn = f.path().filename().string();
                if (fn.compare(0, 15, "zonepcspawndata") != 0 ||
                    fn.substr(fn.size() - 4) != ".xml") continue;
                std::ifstream in(f.path(), std::ios::binary);
                if (!in) continue;
                std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                const std::regex pcAliasRe("alias=\"([^\"]+)\"");
                for (auto it = std::sregex_iterator(xml.begin(), xml.end(), pcAliasRe);
                     it != std::sregex_iterator(); ++it) {
                    std::string v = it->str(1);
                    std::transform(v.begin(), v.end(), v.begin(), ::tolower);
                    pcspawns.insert(v);
                }
            }
        }
        for (const auto& z : zoneDetails_) {
            if (z.second.type2 != 3) continue;  // instant
            // The alias is stored in a companion table; look it up from zonedata.
            std::ifstream in(fs::path(dataPath) / "zone" /
                (std::to_string(z.first) + "\\zonedata." + std::to_string(z.first) + ".xml"),
                std::ios::binary);
            if (!in) continue;
            std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            std::smatch rec;
            if (!std::regex_search(xml, rec, recordRe)) continue;
            std::string rp = Attr(rec.str(), "reentrance-pcspawn");
            if (rp.empty()) continue;
            std::transform(rp.begin(), rp.end(), rp.begin(), ::tolower);
            if (!pcspawns.count(rp)) invalidReentrance_.push_back({z.first});
        }
    }

    // --- DataManager.cpp,16713: challenge week start date/time. The original
    // converts the XML local time (Romance Standard Time, UTC+1) to epoch.
    {
        std::ifstream in(fs::path(dataPath) / "challengelistdata.xml", std::ios::binary);
        if (in) {
            std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            std::smatch m;
            if (std::regex_search(xml, m, std::regex("week-start-date-time=\"([^\"]+)\""))) {
                std::string s = m[1].str();
                std::tm tm = {};
                if (sscanf_s(s.c_str(), "%d-%d-%d %d:%d:%d", &tm.tm_year, &tm.tm_mon,
                             &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec) == 6) {
                    tm.tm_year -= 1900; tm.tm_mon -= 1;
                    challengeWeekStart_.epoch = (long long)_mkgmtime(&tm) - 3600;
                    char buf[128] = {};
                    strftime(buf, sizeof(buf), "%a %b %d %H:%M:%S %Y", &tm);
                    challengeWeekStart_.formatted = Utf8ToWide(buf);
                }
            }
        }
    }
    // --- DataManager.cpp,18420: number of main factions.
    {
        std::ifstream in(fs::path(dataPath) / "factiondata.xml", std::ios::binary);
        if (in) {
            std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            for (auto it = std::sregex_iterator(xml.begin(), xml.end(), recordRe);
                 it != std::sregex_iterator(); ++it) {
                const std::string line = it->str();
                if (line.find("main-faction=\"y\"") != std::string::npos ||
                    line.find("faction-type=\"main\"") != std::string::npos)
                    ++mainFactionCount_;
            }
        }
    }

    // --- name filter (banned-word filter input) ---
    nameFilterPath_ = dataPath + L"BnSFilterName.txt";
    std::ifstream nf(nameFilterPath_, std::ios::binary);
    if (nf) {
        std::string line;
        while (std::getline(nf, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty()) ++nameFilterCount_;
        }
    }
    // Count the remaining tables without loading their contents: the original's
    // DataManager materialises all of them at startup.
    for (const auto& entry : fs::directory_iterator(dataPath, ec)) {
        if (entry.is_regular_file(ec) && entry.path().extension() == ".xml") {
            ++tableCount_;
            std::ifstream in(entry.path(), std::ios::binary);
            if (in) {
                std::stringstream ss; ss << in.rdbuf();
                std::string xml = ss.str();
                recordCount_ += (int)std::count(xml.begin(), xml.end(), '<') / 3;
            }
        }
    }
    return !zones_.empty() || nameFilterCount_ > 0;
}

} // namespace gamed
