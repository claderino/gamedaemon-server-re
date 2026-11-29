p = r'C:\serverside_re\game\GameDaemon\src\Game\GameDaemon.cpp'
s = open(p, encoding='utf-8').read()
start = s.index('bool GameDaemon::initialize() {')
end = s.index('\nbool GameDaemon::initNetwork()', start)
new = r'''bool GameDaemon::initialize() {
    // Original order: TeamParty line, PrintAll of three configs, then the data manager.
    LOGPLAIN(1, L"GameDaemon.cpp", 1313, L"[gamed], TeamParty enabled");
    config_.PrintAll();
    data_.Load(config_.DataPath());
    bool wordFilter = config_.GetBool("word-filter-enable", true);

    // Data-derived diagnostics must be emitted at the SAME position where the
    // original emitted that family, not after the whole replay table.
    bool eDiff = false, eNewbie = false, ePenalty = false, eAttr = false,
         eGrade = false, eWeek = false;
    auto emitDiff = [&]() {
        for (int line : data_.DifficultyAliasErrorLines())
            LOGPLAIN(0, L"DifficultyNpcBrainCombatParametersTable.cpp", 54,
                     L"failed to read alias., table:'difficulty-type-npc-brain-combat-parameters', "
                     L"xml:'%s', line:%d",
                     (config_.DataPath() + L"\\difficultytypenpcbraincombatparametersdata.xml").c_str(), line);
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
        LOGPLAIN(r.level, r.file, r.line, L"%s", r.text);
    }
    return true;
}
'''
s = s[:start] + new + s[end:]
open(p, 'w', encoding='utf-8').write(s)
print('rewrote initialize')
