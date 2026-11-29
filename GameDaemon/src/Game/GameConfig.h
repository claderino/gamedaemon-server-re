// GameDaemon reconstruction: configuration reader / PrintAll.
// The original loads three XML files and prints every option in file order with a source line
// number that depends on the option's type. kConfigLines was recovered from the original's own
// startup log (analysis/gen_config_tables.py), so PrintAll is byte-comparable to the original.
#pragma once
#include <string>
#include <vector>
#include <unordered_map>

namespace gamed {

struct ConfigEntry {
    std::wstring key;
    std::wstring value;
    int sourceLine = 156;
    std::wstring tag;
    bool section = false;
};

class GameConfig {
public:
    bool Load(const wchar_t* configDir);

    // Emits the three PrintAll blocks exactly as the original does.
    void PrintAll() const;

    // Typed accessors (the original'sXmlConfigDef-decoded values).
    const std::wstring& Get(const char* name) const;
    std::wstring GetW(const char* name) const;
    int GetInt(const char* name, int fallback = 0) const;
    bool GetBool(const char* name, bool fallback = false) const;
    bool Has(const char* name) const;

    const std::wstring& RootPath() const { return Get("root-path"); }
    const std::wstring& LogPath() const { return Get("log-path"); }
    const std::wstring& DataPath() const { return Get("data-path"); }
    std::string CertFile() const;
    const std::wstring& ConfigDir() const { return dir_; }

    const std::vector<ConfigEntry>& Entries() const { return entries_; }

private:
    bool LoadFile(const std::wstring& file, const wchar_t* tag, bool contentsRule);
    std::wstring dir_;
    std::vector<ConfigEntry> entries_;
    std::vector<ConfigEntry> contentsEntries_;
    std::unordered_map<std::string, std::wstring> values_;
    static const std::wstring empty_;
};

} // namespace gamed
