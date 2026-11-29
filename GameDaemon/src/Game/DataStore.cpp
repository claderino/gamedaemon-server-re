#include "DataStore.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <regex>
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

    // --- name filter (banned-word filter input) ---
    nameFilterPath_ = dataPath + L"\\BnSFilterName.txt";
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
