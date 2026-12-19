// SPDX-License-Identifier: GPL-3.0-or-later
// Modmee Garment Studio: finding the game's own folder (the one that holds packs.rpf) and talking to the player's
// vicerpf (https://github.com/0x000NULL/vicerpf, MIT). Pure logic here, tested offline; the Windows lookups at the end.
//
// Where the game folder is, in this order (each place only counts when it holds packs.rpf):
//  a. the running program's folder (the game's exe when it runs on its own);
//  b. the folders of the loaded modules (and up to two folders above each: a mod's DLL in <game>\mods);
//  c. the current folder;
//  d. what Vodka says: LARP_GAME_DIR, which the Vodka launcher sets for vodka.exe (skuza-oss/vodka v0.8.1,
//     launcher/src-tauri/src/process/environment.rs), and VICTORY_GAME_DIR (crates/larp-ultrawide); then, as a GUESS
//     used only as a fallback, "paths.gameDir" in the launcher's launcher-config.json beside vodka.exe or one folder
//     above it (a portable install; launcher/src-tauri/src/config.rs, Paths in camelCase);
//  e. game_dir= in modmee.ini (F5 -> Custom clothing -> Game files -> Choose the game folder).
#pragma once
#include "gs_reference.hpp"
#ifdef _WIN32
#include <tlhelp32.h>
#endif

namespace mgs::gamefiles {

inline constexpr const char* GAME_EXE = "game_scarlett_master.exe";
inline constexpr int VICERPF_MIN[3] = {0, 2, 1};  // the first release whose `ls --json` rows carry "virtual"
inline constexpr const char* VICERPF_URL = "github.com/0x000NULL/vicerpf";

inline bool is_game_dir(const fs::path& d)
{
    std::error_code ec;
    return !d.empty() && d.is_absolute() && fs::is_regular_file(d / "packs.rpf", ec) && !is_link(d / "packs.rpf");
}

// GUESS (not seen on a player's PC): Vodka's launcher-config.json, {"paths": {"gameDir": "..."}}; a UTF-8 BOM is allowed.
inline std::string vodka_launcher_game_dir(std::string text)
{
    if (text.size() >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB && (unsigned char)text[2] == 0xBF)
        text.erase(0, 3);
    try {
        const json::Value v = json::parse(text);
        return v["paths"]["gameDir"].str();
    } catch (const Error&) {
        return {};
    }
}

struct Inputs {
    fs::path exe_dir;
    std::vector<fs::path> modules;          // folders of the loaded modules
    fs::path cwd;
    std::vector<fs::path> vodka_env;        // LARP_GAME_DIR, VICTORY_GAME_DIR (set ones only)
    std::vector<fs::path> launcher_configs; // launcher-config.json files that exist (GUESS, fallback)
    fs::path ini_game_dir;                  // modmee.ini game_dir=
};
struct Place {
    fs::path dir;
    std::string from;
};

// Every place to look, in order, without repeats.
inline std::vector<Place> places(const Inputs& in)
{
    std::vector<Place> out;
    auto add = [&](fs::path d, const char* from) {
        if (d.empty())
            return;
        d = d.lexically_normal();
        if (!d.empty() && !d.has_filename() && d.has_parent_path() && d != d.root_path())
            d = d.parent_path();  // (no trailing separator)
        for (const auto& p : out)
            if (lower(u8(p.dir)) == lower(u8(d)))
                return;
        out.push_back({d, from});
    };
    add(in.exe_dir, "the program's folder");
    for (const auto& m : in.modules) {
        add(m, "a loaded module's folder");
        if (m.has_parent_path() && m.parent_path() != m) {
            add(m.parent_path(), "a loaded module's folder");
            if (m.parent_path().has_parent_path() && m.parent_path().parent_path() != m.parent_path())
                add(m.parent_path().parent_path(), "a loaded module's folder");
        }
    }
    add(in.cwd, "the current folder");
    for (const auto& e : in.vodka_env)
        add(e, "Vodka's game folder");
    for (const auto& c : in.launcher_configs) {
        std::string text;
        try {
            text = read_text(c, 1 << 20);
        } catch (const Error&) {
            continue;
        }
        const std::string g = vodka_launcher_game_dir(text);
        if (!g.empty())
            add(from_u8(g), "Vodka's launcher settings");
    }
    add(in.ini_game_dir, "modmee.ini game_dir");
    return out;
}

// The first place that holds packs.rpf; {} when none does.
inline Place find(const Inputs& in, const std::function<bool(const fs::path&)>& ok = is_game_dir)
{
    for (const auto& p : places(in))
        if (ok(p.dir))
            return p;
    return {};
}

// A folder the player chose: it, or the folder above it (a pick of <game>\mods), when that holds packs.rpf.
inline fs::path chosen_game_dir(const fs::path& picked, const std::function<bool(const fs::path&)>& ok = is_game_dir)
{
    if (ok(picked))
        return picked;
    if (picked.has_parent_path() && picked.parent_path() != picked && ok(picked.parent_path()))
        return picked.parent_path();
    return {};
}

inline const char* NOT_FOUND =
    "Modmee could not find the game folder (the one with packs.rpf; with Vodka it is the folder Vodka runs the game from). "
    "Choose it once with Choose the game folder.";

// ---------------------------------------------------------------- vicerpf
// One separator style for the whole path: the system's own (vicerpf reads either).
inline std::string archive_arg(const fs::path& game, const std::string& archive)
{
    std::string a = archive;
    const char sep = char(fs::path::preferred_separator);
    for (auto& c : a)
        if (c == '/' || c == '\\')
            c = sep;
    std::string g = u8(game);
    while (g.size() > 1 && (g.back() == '/' || g.back() == '\\'))
        g.pop_back();
    return g + sep + a;
}
// Global options go before the command (vicerpf's own form: `vicerpf --json ls <path>`). The keys come from the
// game's exe: named when it is in the game folder, so vicerpf does not have to search for it.
inline std::vector<std::string> ls_args(const fs::path& keys_exe, const std::string& arch)
{
    std::vector<std::string> a{"--json"};
    if (!keys_exe.empty())
        a.insert(a.end(), {"--exe", u8(keys_exe)});
    a.insert(a.end(), {"ls", arch});
    return a;
}
// One entry by its path (vicerpf finds it by its name's hash: no name list needed).
inline std::vector<std::string> extract_args(const fs::path& keys_exe, const std::string& arch, const std::string& file, const fs::path& out)
{
    std::vector<std::string> a;
    if (!keys_exe.empty())
        a.insert(a.end(), {"--exe", u8(keys_exe)});
    a.insert(a.end(), {"extract", arch + char(fs::path::preferred_separator) + file, "-o", u8(out)});
    return a;
}

// "vicerpf 0.3.0" -> {0, 3, 0}; false when the text has no such line.
inline bool parse_version(const std::string& out, int v[3])
{
    for (const auto& line : split(out, '\n')) {
        const auto w = words(trim(line));
        if (w.size() < 2 || lower(w[0]) != "vicerpf")
            continue;
        const auto parts = split(w[1], '.');
        if (parts.size() < 3)
            continue;
        bool ok = true;
        for (int i = 0; i < 3; ++i) {
            const std::string p = parts[size_t(i)];
            ok = ok && !p.empty() && p.size() < 6 && std::all_of(p.begin(), p.end(), [](char c) { return c >= '0' && c <= '9'; });
            v[i] = ok ? atoi(p.c_str()) : 0;
        }
        if (ok)
            return true;
    }
    return false;
}
inline bool version_ok(const int v[3])
{
    for (int i = 0; i < 3; ++i)
        if (v[i] != VICERPF_MIN[i])
            return v[i] > VICERPF_MIN[i];
    return true;
}
inline std::string version_text(const int v[3])
{
    return std::to_string(v[0]) + "." + std::to_string(v[1]) + "." + std::to_string(v[2]);
}

// The player's home folder in a message becomes %USERPROFILE% (screenshots and logs get shared).
inline std::string mask_home(std::string text, const std::string& home)
{
    if (home.size() < 4)
        return text;
    const std::string lh = lower(home);
    for (size_t at = 0; (at = lower(text).find(lh, at)) != std::string::npos;) {
        text.replace(at, home.size(), "%USERPROFILE%");
        at += 13;
    }
    return text;
}
// What vicerpf said last: its "error:" line, else its last two lines; one line, at most `max` characters.
inline std::string said(const std::string& out, size_t max = 300)
{
    std::vector<std::string> lines;
    std::string error;
    for (const auto& l : split(out, '\n')) {
        const std::string t = trim(l);
        if (t.empty() || t[0] == '{')
            continue;
        lines.push_back(t);
        if (lower(t).rfind("error:", 0) == 0)
            error = t;
    }
    std::string s = error;
    if (s.empty())
        for (size_t i = lines.size() > 2 ? lines.size() - 2 : 0; i < lines.size(); ++i)
            s += (s.empty() ? "" : " / ") + lines[i];
    for (auto& c : s)
        if ((unsigned char)c < 32)
            c = ' ';
    if (s.size() > max)
        s = s.substr(0, max - 3) + "...";
    return s;
}
// The game keeps the archive open without sharing it (Windows errors 32 and 33).
inline bool locked(const std::string& said_text)
{
    const std::string l = lower(said_text);
    return l.find("os error 32") != std::string::npos || l.find("os error 33") != std::string::npos ||
           l.find("being used by another process") != std::string::npos || l.find("a program has the file open") != std::string::npos;
}

// One row of `vicerpf --json ls`: a wanted file by its name, or, without vicerpf's name list, by its hash.
struct Row {
    std::string name;  // the wanted name (no extension)
    std::string hash;  // 16 hex digits
    long long virt = 0;
    std::string type;
};
inline std::map<std::string, Row> match_rows(const std::string& out, const std::vector<std::string>& wanted)
{
    std::map<std::string, std::string> by_hash;
    for (const auto& w : wanted)
        by_hash[hex64(name64(w))] = w;
    std::map<std::string, Row> rows;
    for (const auto& line : split(out, '\n')) {
        const std::string l = trim(line);
        if (l.empty() || l[0] != '{')
            continue;
        try {
            const auto j = json::parse(l);
            const std::string type = j["type"].str();
            if (!type.empty() && lower(type) != "zdd")
                continue;
            std::string w;
            std::string n = lower(j["name"].str());
            if (n.size() > 4 && n.compare(n.size() - 4, 4, ".zdd") == 0)
                n.resize(n.size() - 4);
            for (const auto& x : wanted)
                if (lower(x) == n)
                    w = x;
            const std::string h = lower(j["hash"].str());
            if (w.empty() && by_hash.count(h))
                w = by_hash[h];
            if (w.empty())
                continue;
            Row r;
            r.name = w, r.hash = h.empty() ? hex64(name64(w)) : h, r.virt = j["virtual"].index(), r.type = type;
            if (r.virt < 0)
                r.virt = 0;
            rows[w] = r;
        } catch (const Error&) {
        }
    }
    return rows;
}
// The file one `extract` wrote for `name`: by its name, by its hash (no name list), or the only file there.
inline fs::path extracted(const fs::path& dir, const std::string& name)
{
    std::error_code ec;
    const std::string want = lower(name + ".zdd"), hashed = hex64(name64(name)) + ".zdd";
    fs::path by_name, by_hash, only;
    int files = 0;
    for (auto i = fs::recursive_directory_iterator(dir, ec); !ec && i != fs::recursive_directory_iterator(); i.increment(ec)) {
        if (!i->is_regular_file(ec) || is_link(i->path()))
            continue;
        ++files, only = i->path();
        const std::string f = lower(u8(i->path().filename()));
        if (f == want)
            by_name = i->path();
        else if (f == hashed)
            by_hash = i->path();
    }
    return !by_name.empty() ? by_name : !by_hash.empty() ? by_hash : files == 1 ? only : fs::path();
}

#ifdef _WIN32
// ---------------------------------------------------------------- the Windows lookups (the F5 side)
inline fs::path env_dir(const wchar_t* name)
{
    wchar_t b[4096];
    const DWORD n = GetEnvironmentVariableW(name, b, 4096);
    return n > 0 && n < 4096 ? fs::path(std::wstring(b, n)) : fs::path();
}
inline Inputs windows_inputs(const fs::path& ini_file)
{
    Inputs in;
    std::error_code ec;
    wchar_t b[MAX_PATH * 4]{};
    fs::path main_exe;
    if (const DWORD n = GetModuleFileNameW(nullptr, b, MAX_PATH * 4); n > 0 && n < MAX_PATH * 4)
        main_exe = fs::path(std::wstring(b, n)), in.exe_dir = main_exe.parent_path();
    if (HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId()); s != INVALID_HANDLE_VALUE) {
        MODULEENTRY32W m{};
        m.dwSize = sizeof m;
        for (BOOL more = Module32FirstW(s, &m); more && in.modules.size() < 512; more = Module32NextW(s, &m)) {
            const fs::path dir = fs::path(m.szExePath).parent_path();
            if (!dir.empty() && std::find(in.modules.begin(), in.modules.end(), dir) == in.modules.end())
                in.modules.push_back(dir);
        }
        CloseHandle(s);
    }
    // the current folder by GetFullPathNameW("."): fs::current_path() would add GetCurrentDirectoryW from an API set
    // that is not in the core's reviewed import list (tools/release_pe.py)
    if (const DWORD n = GetFullPathNameW(L".", MAX_PATH * 4, b, nullptr); n > 0 && n < MAX_PATH * 4)
        in.cwd = fs::path(std::wstring(b, n));
    for (const wchar_t* v : {L"LARP_GAME_DIR", L"VICTORY_GAME_DIR"})
        if (auto d = env_dir(v); !d.empty())
            in.vodka_env.push_back(d);
    if (!main_exe.empty())
        for (const fs::path& d : {in.exe_dir, in.exe_dir.parent_path()})
            if (fs::is_regular_file(d / L"launcher-config.json", ec))
                in.launcher_configs.push_back(d / L"launcher-config.json");
    try {
        if (fs::is_regular_file(ini_file, ec)) {
            const std::string v = ref::ini_value(read_text(ini_file, 1 << 20), "game_dir");
            if (!v.empty())
                in.ini_game_dir = from_u8(v);
        }
    } catch (const Error&) {
    }
    return in;
}
#endif

}  // namespace mgs::gamefiles
