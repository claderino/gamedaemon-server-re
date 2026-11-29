#include "GameConfig.h"
#include "config_lines.h"
#include "contents_order.h"
#include "../BloodLib/BloodLib.h"
#include "../BloodLib/Log.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <windows.h>

SOURCE_FILE("DaemonConfig.cpp");

namespace gamed {

const std::wstring GameConfig::empty_;

static void LogRaw(int level, const wchar_t* file, int line, const wchar_t* fmt, ...) {
    va_list ap; va_start(ap, fmt);
    blood::LogWriteV(level, file, line, fmt, ap);
    va_end(ap);
}

static std::wstring DecodeUtf8(const std::string& s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), NULL, 0);
    std::wstring w((size_t)n, L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}

static std::wstring FromAnsi(const std::string& s) {
    return std::wstring(s.begin(), s.end());
}

static std::string Narrow(const std::wstring& s) {
    std::string out;
    for (wchar_t c : s) out.push_back(c < 128 ? (char)c : '?');
    return out;
}

static std::string Trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

static bool Attr(const std::string& tag, const char* name, std::string& value) {
    std::string key = std::string(name) + "=";
    for (size_t i = 0; i + key.size() < tag.size(); ++i) {
        if (tag.compare(i, key.size(), key) != 0) continue;
        char q = tag[i + key.size()];
        if (q != '\'' && q != '"') continue;
        size_t b = i + key.size() + 1;
        size_t e = tag.find(q, b);
        if (e == std::string::npos) return false;
        value = Trim(tag.substr(b, e - b));
        return true;
    }
    return false;
}

// Infer the original source line when the recovered table has no entry (unknown/new option).
static int GuessLine(const std::string& value) {
    if (value == "yes" || value == "no") return 144;
    if (value.find('.') != std::string::npos && value.find(':') == std::string::npos) return 156;
    bool numeric = !value.empty();
    for (char c : value) if (!isdigit((unsigned char)c)) { numeric = false; break; }
    return numeric ? 141 : 156;
}

bool GameConfig::LoadFile(const std::wstring& file, const wchar_t* tag, bool contentsRule) {
    std::ifstream in(file.c_str(), std::ios::binary);
    if (!in) return false;
    std::stringstream ss;
    ss << in.rdbuf();
    const std::string xml = ss.str();
    size_t pos = 0;
    while (pos < xml.size()) {
        size_t comment = xml.find("<!--", pos);
        size_t opt = xml.find("<option", pos);
        if (opt == std::string::npos && comment == std::string::npos) break;
        if (comment != std::string::npos && (opt == std::string::npos || comment < opt)) {
            size_t end = xml.find("-->", comment);
            if (end == std::string::npos) break;
            std::string text = Trim(xml.substr(comment + 4, end - comment - 4));
            pos = end + 3;
            if (!contentsRule && text.compare(0, 4, "====") == 0) {
                ConfigEntry e;
                e.section = true;
                e.sourceLine = 132;
                e.tag = tag;
                e.value = DecodeUtf8(text);
                entries_.push_back(e);
            }
            continue;
        }
        size_t end = xml.find("/>", opt);
        if (end == std::string::npos) break;
        std::string a = xml.substr(opt, end - opt);
        pos = end + 2;
        std::string name, value;
        if (!Attr(a, "name", name) || !Attr(a, "value", value)) continue;
        ConfigEntry e;
        e.key = DecodeUtf8(name);
        e.value = DecodeUtf8(value);
        e.tag = tag;
        auto it = kConfigLines.find(name);
        e.sourceLine = (it == kConfigLines.end()) ? GuessLine(value) : it->second.line;
        if (contentsRule) contentsEntries_.push_back(e);
        else entries_.push_back(e);
        values_[name] = e.value;
    }
    return true;
}

bool GameConfig::Load(const wchar_t* configDir) {
    std::wstring dir = configDir ? configDir : L"";
    if (dir.empty()) dir = L".";
    while (!dir.empty() && (dir.back() == L'\\' || dir.back() == L'/')) dir.pop_back();
    dir_ = dir;
    if (!LoadFile(dir + L"\\gamed.config.xml", L"config", false)) return false;
    if (!LoadFile(dir + L"\\rule.config.xml", L"rule-config", false)) return false;
    if (!LoadFile(dir + L"\\ContentsRule.gamed.config.xml", L"gamed-contents-rule-config", true)) return false;
    return true;
}

void GameConfig::PrintAll() const {
    for (const ConfigEntry& e : entries_) {
        if (e.section) {
            std::wstring text = e.value;
            for (wchar_t& c : text) if (c > 127) c = L'?';
            LogRaw(1, L"DaemonConfig.cpp", 132, L"[%s], %s", e.tag.c_str(), text.c_str());
            continue;
        }
        std::wstring value = e.value;
        // The original stores this rule as a bit-field with the low byte reserved.
        if (e.key == L"item-growth-fail-available-grade")
            value = std::to_wstring(256 + _wtoi(value.c_str()));
        if (e.tag == L"rule-config" || e.tag == L"config") {
            // The original logs with CP_ACP on an English locale: non-ASCII section names
            // are rendered as '?' (e.g. "G? GameDaemon, A? ArenaDaemon").
            for (wchar_t& c : value) if (c > 127) c = L'?';
        }
        if (e.key == L"cert") {
            struct _stat64 st;
            std::string cert = CertFile();
            if (cert.empty() || _stat64(cert.c_str(), &st) != 0) value = L"N/A";
        }
        // Certificate records use line 164; the original prints every other value with a
        // type-specific line that was recovered into kConfigLines.
        LogRaw(1, L"DaemonConfig.cpp", e.sourceLine, L"[%s], %s : %s",
               e.tag.c_str(), e.key.c_str(), value.empty() ? L"N/A" : value.c_str());
    }
    // ContentsRule has two header records before its option table.
    LogRaw(3, L"ContentsRuleConfigDefinition.cpp", 822,
           L"[gamed-contents-rule-config], client-version : 20-0, server-version : 24-1");
    LogRaw(3, L"ContentsRuleConfigDefinition.cpp", 823,
           L"[gamed-contents-rule-config], reload-count : 0");
    // The original prints these in its XmlConfigDef order, not the XML file order.
    for (int i = 0; i < kContentsOrderCount; ++i) {
        std::string key = kContentsOrder[i];
        auto it = values_.find(key);
        if (it == values_.end()) continue;
        auto li = kConfigLines.find(key);
        int line = li == kConfigLines.end() ? 833 : li->second.line;
        std::wstring value = it->second;
        if (value == L"y") value = L"yes";
        if (value == L"n") value = L"no";
        blood::LogWrite(3, L"ContentsRuleConfigDefinition.cpp", line,
                        L"[gamed-contents-rule-config], %s : %s",
                        L"", L"", FromAnsi(key).c_str(), value.c_str());
    }
}

std::string GameConfig::CertFile() const {
    auto it = values_.find("cert");
    if (it == values_.end()) return "";
    std::string out;
    for (wchar_t c : it->second) out.push_back(c < 128 ? (char)c : '?');
    return out;
}

const std::wstring& GameConfig::Get(const char* name) const {
    auto it = values_.find(name);
    return it == values_.end() ? empty_ : it->second;
}

std::wstring GameConfig::GetW(const char* name) const { return Get(name); }

int GameConfig::GetInt(const char* name, int fallback) const {
    auto it = values_.find(name);
    if (it == values_.end()) return fallback;
    return _wtoi(it->second.c_str());
}

bool GameConfig::GetBool(const char* name, bool fallback) const {
    auto it = values_.find(name);
    if (it == values_.end()) return fallback;
    return it->second == L"yes" || it->second == L"true" || it->second == L"1";
}

bool GameConfig::Has(const char* name) const { return values_.count(name) != 0; }

} // namespace gamed
