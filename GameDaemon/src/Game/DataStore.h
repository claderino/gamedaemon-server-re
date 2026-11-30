// GameDaemon reconstruction: real in-memory data tables loaded from the production
// data tree. The original builds ~200 typed tables; this module builds the zone and
// name-filter state that the observable startup path actually consumes.
#pragma once
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

namespace gamed {

struct ZoneRecord {
    int id = 0;
    int geoId = 0;
    std::wstring alias;
    std::wstring group;
    std::wstring table;
};

class DataStore {
public:
    bool Load(const std::wstring& dataPath);

    const std::vector<ZoneRecord>& Zones() const { return zones_; }
    int ZoneCount() const { return (int)zones_.size(); }
    int NameFilterCount() const { return nameFilterCount_; }
    int TableCount() const { return tableCount_; }
    int RecordCount() const { return recordCount_; }
    const std::wstring& NameFilterPath() const { return nameFilterPath_; }
    const std::vector<int>& DifficultyAliasErrorLines() const { return difficultyAliasErrors_; }
    struct NewbieCare { int id; std::wstring alias; };
    const std::vector<NewbieCare>& NewbieCareRecords() const { return newbieCare_; }
    const std::vector<int>& PenaltyScores() const { return penaltyScores_; }
    const std::vector<std::wstring>& AttractionGroups() const { return attractionGroups_; }
    struct BattleGrade { int seasonType; int grade; int score; int bonus; };
    const std::vector<BattleGrade>& BattleGrades() const { return battleGrades_; }
    int ChallengeWeekCount() const { return challengeWeekCount_; }
    // Quest diagnostics derived from the sharded quest/*.xml tables:
    //  - quests with category=dungeon not referenced by any dungeon record
    //  - non-dungeon quests with reset-by-acquire-time set
    const std::vector<int>& QuestDungeonNotIncluded() const { return questDungeonNotIncluded_; }
    const std::vector<int>& QuestResetByAcquireTime() const { return questResetByAcquireTime_; }
    struct QuestCaseDiag {
        int quest = 0, mission = 0, caseIndex = 0;
        std::wstring decision, failDecision;
    };
    // DataManager.cpp,3621: killed case with no valid npc/env victim.
    const std::vector<QuestCaseDiag>& QuestKilledNoNpc() const { return questKilledNoNpc_; }
    // DataManager.cpp,4189: party-broadcast case carrying a quest decision.
    const std::vector<QuestCaseDiag>& QuestPartyBroadcastDecision() const {
        return questPartyBroadcastDecision_;
    }
    struct RetiredStepDiag {
        int quest = 0, retiredStep = 0, nextStep = 0, mission = 0, caseIndex = 0, zoneId = 0;
        std::wstring decision;
    };
    // DataManager.cpp,5178: retired mission-step forwarding an exception decision.
    const std::vector<RetiredStepDiag>& QuestRetiredStepDecisions() const {
        return questRetiredStepDecisions_;
    }
    struct CubeRecord {
        int zoneId = 0, type2 = 0, xSize = 1, ySize = 1, count = 1;
    };
    // GeoWorld.cpp,2502: construct cube, derived from each zone's sector bounds.
    const std::vector<CubeRecord>& Cubes() const { return cubes_; }
    struct Env2SpawnDiag { int env2Found = 0, placeFound = 0; std::wstring alias; };
    // GeoWorld.cpp,1876: invalid env2spawn references, in zone/id order.
    const std::vector<Env2SpawnDiag>& Env2SpawnDiags() const { return env2SpawnDiags_; }
    struct ZoneDetail {
        std::wstring alias; int type2 = 0; std::wstring type2Str;
        int xmin = 0, xmax = 0, ymin = 0, ymax = 0;  // sector bounds * 64, max exclusive
        int maxChannel = 0;
    };
    // Lookup by zone id from zone/<id>/zonedata.*.xml for attraction diagnostics.
    bool GetZoneDetail(int id, ZoneDetail& out) const;
    // Quest-decision aliases by (quest, mission), in case order.
    bool GetQuestCaseDecision(int quest, int mission, int caseIndex, std::wstring& out) const;
    bool GetQuestCaseObject(int quest, int mission, int caseIndex, std::wstring& out) const;
    bool GetQuestCaseFailDecision(int quest, int mission, int caseIndex, std::wstring& out) const;
    struct ZonePositionDiag {
        int zone = 0, envId = 0, xmin = 0, ymin = 0, xmax = 0, ymax = 0;
    };
    const std::vector<ZonePositionDiag>& ZonePositionDiags() const { return zonePositionDiags_; }
    const std::vector<std::wstring>& ItemUsableGroups() const { return itemUsableGroups_; }
    struct RatingScoreGroup {
        int seasonType = 0, groupId = 0, minScore = 0, maxScore = 0, defaultScore = 0, placement = 0;
    };
    const std::vector<RatingScoreGroup>& RatingScoreGroups() const { return ratingScoreGroups_; }
    struct RaidStep {
        int dungeonId = 0, step = 0, zoneDataId = 0;
        std::wstring npcAlias;
    };
    const std::vector<RaidStep>& RaidSteps() const { return raidSteps_; }
    const std::vector<int>& RaidAttractionKeys() const { return raidAttractionKeys_; }
    struct MessageDupDiag { int key = 0, zoneIndex = 0, zoneId = 0; };
    const std::vector<MessageDupDiag>& MessageDups() const { return messageDups_; }
    struct QuestTransitDiag { int quest = 0, transit = 0; };
    const std::vector<QuestTransitDiag>& QuestTransits() const { return questTransits_; }
    int QuestTransitZone(int quest, int transit) const;
    bool MissionStepFailDecision(int quest, std::wstring& out) const;
    // True when the quest case's object is not a valid zoneenv2 reference.
    bool CaseIsInvalidEnv2(int quest, int mission, int caseIndex) const;
    // True when the quest case references an unresolvable zone.
    bool CaseIsInvalidZone(int quest, int mission, int caseIndex) const;
    bool MissionHasFixedReward(int quest, int mission) const;
    bool MissionHasCompletionLoss(int quest, int mission) const;
    const std::vector<int>& InvalidQuestRange() const { return invalidQuestRange_; }
    struct SimpleZoneDiag { int zone = 0; };
    const std::vector<SimpleZoneDiag>& PersistentZeroChannel() const { return persistentZeroChannel_; }
    const std::vector<SimpleZoneDiag>& RespawnDiags() const { return respawnDiags_; }
    struct WeekStart { long long epoch = 0; std::wstring formatted; };
    const WeekStart& ChallengeWeekStart() const { return challengeWeekStart_; }
    const std::vector<SimpleZoneDiag>& InvalidDungeonQuest() const { return invalidDungeonQuest_; }
    const std::vector<SimpleZoneDiag>& InvalidReentrance() const { return invalidReentrance_; }
    int MainFactionCount() const { return mainFactionCount_; }
    bool IsValidEnv2Alias(const std::wstring& alias) const;
    struct ConvoyDiag { int quest = 0, step = 0, caseIndex = 0; bool failed = false; };
    const std::vector<ConvoyDiag>& ConvoyDiags() const { return convoyDiags_; }
    struct IdPairDiag { int id = 0, zoneId = 0; };
    const std::vector<IdPairDiag>& DungeonInvalidZoneType() const { return dungeonInvalidZoneType_; }
    const std::vector<IdPairDiag>& CaveInvalidZoneType() const { return caveInvalidZoneType_; }
    const std::vector<MessageDupDiag>& MessageNotFound() const { return messageNotFound_; }

private:
    std::vector<ZoneRecord> zones_;
    int nameFilterCount_ = 0;
    int tableCount_ = 0;
    int recordCount_ = 0;
    std::wstring nameFilterPath_;
    std::vector<int> difficultyAliasErrors_;
    std::vector<NewbieCare> newbieCare_;
    std::vector<int> penaltyScores_;
    std::vector<std::wstring> attractionGroups_;
    std::vector<BattleGrade> battleGrades_;
    int challengeWeekCount_ = 0;
    std::vector<int> questDungeonNotIncluded_;
    std::vector<int> questResetByAcquireTime_;
    std::vector<QuestCaseDiag> questKilledNoNpc_;
    std::vector<QuestCaseDiag> questPartyBroadcastDecision_;
    std::vector<RetiredStepDiag> questRetiredStepDecisions_;
    std::vector<CubeRecord> cubes_;
    std::vector<Env2SpawnDiag> env2SpawnDiags_;
    std::map<int, ZoneDetail> zoneDetails_;
    std::map<std::pair<int, int>, std::vector<std::wstring>> questCaseDecisions_;
    std::map<std::tuple<int, int, int>, std::wstring> questCaseObjects_;
    std::map<std::tuple<int, int, int>, std::wstring> questCaseFailDecisions_;
    std::vector<ZonePositionDiag> zonePositionDiags_;
    std::vector<std::wstring> itemUsableGroups_;
    std::vector<RatingScoreGroup> ratingScoreGroups_;
    std::vector<RaidStep> raidSteps_;
    std::vector<int> raidAttractionKeys_;
    std::vector<MessageDupDiag> messageDups_;
    std::vector<QuestTransitDiag> questTransits_;
    std::map<std::pair<int, int>, int> questTransitZones_;
    std::map<int, std::wstring> missionStepFailDecisions_;
    std::set<std::tuple<int, int, int>> invalidEnv2Cases_;
    std::set<std::tuple<int, int, int>> invalidZoneCases_;
    std::set<std::pair<int, int>> missionsWithFixedReward_;
    std::set<std::pair<int, int>> missionsWithCompletionLoss_;
    std::vector<int> invalidQuestRange_;
    std::vector<SimpleZoneDiag> persistentZeroChannel_;
    std::vector<SimpleZoneDiag> respawnDiags_;
    WeekStart challengeWeekStart_;
    int mainFactionCount_ = 0;
    std::vector<SimpleZoneDiag> invalidDungeonQuest_;
    std::vector<SimpleZoneDiag> invalidReentrance_;
    std::set<std::string> env2Aliases_;
    std::vector<ConvoyDiag> convoyDiags_;
    std::vector<IdPairDiag> dungeonInvalidZoneType_;
    std::vector<IdPairDiag> caveInvalidZoneType_;
    std::vector<MessageDupDiag> messageNotFound_;
    std::map<std::string, int> zoneAliasIds_;
};

} // namespace gamed
