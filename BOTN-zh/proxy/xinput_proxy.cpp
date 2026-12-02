// xinput1_3 proxy DLL for OBF:
//  - forwards XInput exports (ordinals 1..7, 100..103) to xinput1_3_orig.dll
//  - hooks FText::ToString to replace strings via obf_zh_dict.txt
//  - hooks FT_New_Memory_Face to feed a CJK font in place of the game's Latin-only face
#include <windows.h>
#include <dbghelp.h>
#include <stdio.h>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <mutex>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include "MinHook.h"

#pragma comment(lib, "dbghelp.lib")

static HMODULE g_orig = nullptr;
static void* gp_name(const char* n) { if (!g_orig) g_orig = LoadLibraryA("xinput1_3_orig.dll"); return g_orig ? (void*)GetProcAddress(g_orig, n) : nullptr; }
static void* gp_ord(int o) { if (!g_orig) g_orig = LoadLibraryA("xinput1_3_orig.dll"); return g_orig ? (void*)GetProcAddress(g_orig, (LPCSTR)(ULONG_PTR)o) : nullptr; }

typedef DWORD(WINAPI* P_GetState)(DWORD, void*);
typedef DWORD(WINAPI* P_SetState)(DWORD, void*);
typedef void(WINAPI* P_Enable)(BOOL);
typedef DWORD(WINAPI* P_GetCaps)(DWORD, DWORD, void*);
typedef DWORD(WINAPI* P_GetBat)(DWORD, BYTE, void*);
typedef DWORD(WINAPI* P_GetKey)(DWORD, DWORD, void*);
typedef DWORD(WINAPI* P_GetDSound)(DWORD, void*, void*);
typedef DWORD(WINAPI* P_Ord2)(DWORD, void*);
typedef DWORD(WINAPI* P_Ord0)();

extern "C" {
__declspec(dllexport) DWORD WINAPI XInputGetState(DWORD i, void* s) { auto f=(P_GetState)gp_name("XInputGetState"); return f?f(i,s):1167; }
__declspec(dllexport) DWORD WINAPI XInputSetState(DWORD i, void* v) { auto f=(P_SetState)gp_name("XInputSetState"); return f?f(i,v):1167; }
__declspec(dllexport) DWORD WINAPI XInputGetCapabilities(DWORD i, DWORD fl, void* c) { auto f=(P_GetCaps)gp_name("XInputGetCapabilities"); return f?f(i,fl,c):1167; }
__declspec(dllexport) void WINAPI XInputEnable(BOOL e) { auto f=(P_Enable)gp_name("XInputEnable"); if(f) f(e); }
__declspec(dllexport) DWORD WINAPI XInputGetDSoundAudioDeviceGuids(DWORD i, void* r, void* c) { auto f=(P_GetDSound)gp_name("XInputGetDSoundAudioDeviceGuids"); return f?f(i,r,c):1167; }
__declspec(dllexport) DWORD WINAPI XInputGetBatteryInformation(DWORD i, BYTE d, void* b) { auto f=(P_GetBat)gp_name("XInputGetBatteryInformation"); return f?f(i,d,b):1167; }
__declspec(dllexport) DWORD WINAPI XInputGetKeystroke(DWORD i, DWORD fl, void* k) { auto f=(P_GetKey)gp_name("XInputGetKeystroke"); return f?f(i,fl,k):1167; }
__declspec(dllexport) DWORD WINAPI XInputGetStateEx(DWORD i, void* s) { auto f=(P_Ord2)gp_ord(100); return f?f(i,s):1167; }
__declspec(dllexport) DWORD WINAPI XInputWaitForGuideButton(DWORD i, DWORD fl, void* p) { auto f=(P_GetKey)gp_ord(101); return f?f(i,fl,p):1167; }
__declspec(dllexport) DWORD WINAPI XInputCancelGuideButtonWait(DWORD i) { auto f=(P_Ord0)gp_ord(102); return f?f():1167; }
__declspec(dllexport) DWORD WINAPI XInputPowerOffController(DWORD i) { auto f=(P_Ord2)gp_ord(103); return f?f(i,nullptr):1167; }
}

static FILE* g_log = nullptr;
static void logf(const char* fmt, ...) {
    if (!g_log) return;
    va_list ap; va_start(ap, fmt); vfprintf(g_log, fmt, ap); va_end(ap);
    fputc('\n', g_log); fflush(g_log);
}

struct FStringLite { wchar_t* Data; int Num; int Max; };

static std::unordered_map<std::wstring, std::wstring> g_dict;
static std::unordered_set<std::wstring> g_seen;
static std::mutex g_mu;
// hot reload + substring fallback
static std::vector<std::pair<std::wstring, std::wstring>> g_subPairs;
static std::vector<std::pair<std::wstring, std::wstring>> g_wordPairs;
static std::unordered_map<std::wstring, std::wstring> g_subCache;
static FILETIME g_dictTime = {};
static bool g_dictTimeValid = false;
static int g_hitsLogged = 0;
static thread_local FStringLite g_out;
static thread_local std::wstring g_outbuf;

// 返回“按内容稳定”的 FString：同一译文始终返回同一块内存，
// 避免游戏保留引用时被下一次翻译覆盖（列表/重命名错乱）。
static const FStringLite* stable_out(const std::wstring& s) {
    static std::unordered_map<std::wstring, FStringLite*> pool;
    auto it = pool.find(s);
    if (it != pool.end()) return it->second;
    FStringLite* f = (FStringLite*)malloc(sizeof(FStringLite));
    if (!f) return nullptr;
    size_t n = s.size();
    wchar_t* buf = (wchar_t*)malloc((n + 1) * sizeof(wchar_t));
    if (!buf) { free(f); return nullptr; }
    if (n) memcpy(buf, s.c_str(), n * sizeof(wchar_t));
    buf[n] = 0;
    f->Data = buf;
    f->Num = (int)(n + 1);
    f->Max = (int)(n + 1);
    pool[s] = f;
    return f;
}
static std::string g_dir;

static unsigned char* g_font = nullptr;
static size_t g_fontLen = 0;
static bool g_fontLoaded = false;

typedef const void* (*ToStringFn)(const void* self);
static ToStringFn g_origToString = nullptr;

typedef int (*FT_New_Memory_FaceFn)(void* library, const unsigned char* file_base, long file_size, long face_index, void** aface);
static FT_New_Memory_FaceFn g_origFT = nullptr;
static long g_ftCalls = 0, g_ftSubs = 0;

static std::wstring wstr_from_utf8(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}

static void load_dict() {
    std::string path = g_dir + "\\obf_zh_dict.txt";
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) { logf("no dictionary"); return; }
    g_dict.clear();
    g_subPairs.clear();
    g_wordPairs.clear();
    g_subCache.clear();
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &fad)) {
        g_dictTime = fad.ftLastWriteTime;
        g_dictTimeValid = true;
    }
    std::string data; char buf[8192]; size_t r;
    while ((r = fread(buf, 1, sizeof(buf), f)) > 0) data.append(buf, r);
    fclose(f);
    size_t pos = 0; int count = 0;
    while (pos < data.size()) {
        size_t e = data.find('\n', pos);
        if (e == std::string::npos) e = data.size();
        std::string line = data.substr(pos, e - pos);
        pos = e + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        size_t t = line.find('\t');
        if (t == std::string::npos) continue;
        std::string ks = line.substr(0, t), vs = line.substr(t + 1);
        // 鏂囦腑鐨?\n 杞箟锛堝琛岀墿鍝佹弿杩帮級
        std::string ku, vu;
        for (size_t i = 0; i < ks.size(); ++i) {
            if (ks[i] == '\\' && i + 1 < ks.size() && ks[i + 1] == 'n') { ku += '\n'; ++i; }
            else ku += ks[i];
        }
        for (size_t i = 0; i < vs.size(); ++i) {
            if (vs[i] == '\\' && i + 1 < vs.size() && vs[i + 1] == 'n') { vu += '\n'; ++i; }
            else vu += vs[i];
        }
        std::wstring kw = wstr_from_utf8(ku), vw = wstr_from_utf8(vu);
kw.erase(std::remove(kw.begin(), kw.end(), L'\r'), kw.end());
{
    size_t a = kw.find_first_not_of(L" \t");
    size_t b = kw.find_last_not_of(L" \t");
    if (a == std::wstring::npos) { ++count; continue; }
    kw = kw.substr(a, b - a + 1);
}
kw.erase(std::remove(kw.begin(), kw.end(), L'\r'), kw.end());
vw.erase(std::remove(vw.begin(), vw.end(), L'\r'), vw.end());
g_dict.emplace(kw, vw);
        ++count;
    }
    for (auto& kv : g_dict) {
        const std::wstring& k = kv.first;
        if (k.size() < 8 || k.size() > 40) continue;
        bool ascii = true;
        for (wchar_t c : k) { if (c > 127) { ascii = false; break; } }
        if (!ascii) continue;
        if (k.find(L' ') == std::wstring::npos) continue;
        if (k.find(L':') != std::wstring::npos) continue;   // skip "Race: Sub" combos
        g_subPairs.emplace_back(k, kv.second);
    }
    std::sort(g_subPairs.begin(), g_subPairs.end(),
              [](const std::pair<std::wstring, std::wstring>& a,
                 const std::pair<std::wstring, std::wstring>& b) {
                  return a.first.size() > b.first.size();
              });
    // single-word entries for word-boundary replacement
    for (auto& kv : g_dict) {
        const std::wstring& k = kv.first;
        if (k.size() < 4 || k.size() > 24) continue;
        bool ok = true;
        for (wchar_t c : k) {
            if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z'))) { ok = false; break; }
        }
        if (!ok) continue;
        g_wordPairs.emplace_back(k, kv.second);
    }
    std::sort(g_wordPairs.begin(), g_wordPairs.end(),
              [](const std::pair<std::wstring, std::wstring>& a,
                 const std::pair<std::wstring, std::wstring>& b) {
                  return a.first.size() > b.first.size();
              });
    logf("dictionary entries: %d (sub patterns: %d, words: %d)", count, (int)g_subPairs.size(), (int)g_wordPairs.size());
}

static void maybe_reload() {
    static DWORD last = 0;
    DWORD now = GetTickCount();
    if (now - last < 1000) return;
    last = now;
    std::string path = g_dir + "\\obf_zh_dict.txt";
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &fad)) return;
    if (g_dictTimeValid && CompareFileTime(&fad.ftLastWriteTime, &g_dictTime) == 0) return;
    std::lock_guard<std::mutex> lock(g_mu);
    load_dict();
    logf("dictionary hot-reloaded");
}

static bool is_word_char(wchar_t c) {
    return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9');
}

static bool sub_replace(std::wstring& w) {
    auto c = g_subCache.find(w);
    if (c != g_subCache.end()) { w = c->second; return true; }
    std::wstring orig = w;
    bool any = false;
    for (size_t i = 0; i < g_subPairs.size(); ++i) {
        const std::wstring& k = g_subPairs[i].first;
        if (k.size() > w.size()) continue;   // 长模式跳过，不能 break（否则短模式永远不匹配）
        size_t pos = 0; bool hit = false;
        while ((pos = w.find(k, pos)) != std::wstring::npos) {
            w.replace(pos, k.size(), g_subPairs[i].second);
            pos += g_subPairs[i].second.size();
            hit = true;
        }
        if (hit) any = true;
    }
    // 中文与英文混排时，把硬编码的连接词 and 换成「和」
    if (any) {
        bool hasCJK = false;
        for (wchar_t ch : w) { if (ch >= 0x2E80) { hasCJK = true; break; } }
        if (hasCJK) {
            const std::wstring AND = L" and ";
            size_t p = 0;
            while ((p = w.find(AND, p)) != std::wstring::npos) {
                w.replace(p, AND.size(), L" 和 ");
                p += 3;
            }
        }
    }
    if (!any && !g_wordPairs.empty()) {
        bool tagLike = w.find(L"Item.") != std::wstring::npos ||
                       w.find(L'/') != std::wstring::npos ||
                       w.find(L'_') != std::wstring::npos ||
                       w.find(L"::") != std::wstring::npos;
        bool hasNonAscii = false;
        for (wchar_t c : w) { if (c > 127) { hasNonAscii = true; break; } }
        if (!tagLike && hasNonAscii) {
            for (size_t i = 0; i < g_wordPairs.size(); ++i) {
                const std::wstring& k = g_wordPairs[i].first;
                if (k.size() > w.size()) continue;
                size_t pos = 0;
                while ((pos = w.find(k, pos)) != std::wstring::npos) {
                    bool leftOk = (pos == 0) || !is_word_char(w[pos - 1]);
                    size_t after = pos + k.size();
                    bool rightOk = (after >= w.size()) || !is_word_char(w[after]);
                    if (leftOk && rightOk) {
                        w.replace(pos, k.size(), g_wordPairs[i].second);
                        pos += g_wordPairs[i].second.size();
                        any = true;
                    } else {
                        pos += 1;
                    }
                }
            }
        }
    }
    if (any && w != orig) {
        if (g_subCache.size() < 5000) g_subCache[orig] = w;
        return true;
    }
    return false;
}

static void load_font() {
    std::string path = g_dir + "\\obf_font.ttf";
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) { logf("no font at %s", path.c_str()); return; }
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    g_font = (unsigned char*)malloc((size_t)sz);
    if (g_font && fread(g_font, 1, (size_t)sz, f) == (size_t)sz) { g_fontLen = (size_t)sz; g_fontLoaded = true; }
    fclose(f);
    logf("font loaded: %u bytes", (unsigned)g_fontLen);
}

static const void* Detour_ToString(const void* self) {
    const void* r = g_origToString ? g_origToString(self) : nullptr;
    if (!r) return r;
    FStringLite* s = (FStringLite*)r;
    if (!s->Data || s->Num <= 1) return r;
    std::wstring text(s->Data, (size_t)(s->Num - 1));
    text.erase(std::remove(text.begin(), text.end(), L'\r'), text.end());
    maybe_reload();
    std::lock_guard<std::mutex> lock(g_mu);
    if (!g_dict.empty()) {
        auto it = g_dict.find(text);
        if (it == g_dict.end()) {
            // 閸樼粯甯€妫ｆ牕鐔粚铏规閸氬骸鍟€閺屻儰绔村▎鈽呯礄閸氬秶澧濈粵澶婄摟缁楋缚瑕嗛崣顖濆厴鐢箑鐔梾蹇曗敄閺嶇》绱?
            size_t b = text.find_first_not_of(L" \t\r\n\u00a0");
            size_t e = text.find_last_not_of(L" \t\r\n\u00a0");
            if (b != std::wstring::npos) {
                std::wstring trimmed = text.substr(b, e - b + 1);
                it = g_dict.find(trimmed);
            }
        }
        if (it == g_dict.end() && text.find(L"Nephelym") != std::wstring::npos) {
            // 杩愯鏃舵妸 @MONSTER_RACE@ 鎹㈡垚浜嗚嫳鏂?Nephelym锛屽弽鏇挎崲鍚庡啀鏌ヤ竴娆?
            std::wstring sub = text;
            size_t p = 0;
            while ((p = sub.find(L"Nephelym", p)) != std::wstring::npos) {
                sub.replace(p, 8, L"@MONSTER_RACE@");
                p += 14;
            }
            it = g_dict.find(sub);
        }
        if (it == g_dict.end() && text.size() <= 500 && !g_subPairs.empty()) {
            std::wstring sub = text;
            if (sub_replace(sub)) {
                g_outbuf = sub;
                const FStringLite* stable = stable_out(sub);
                if (g_hitsLogged < 300) {
                    ++g_hitsLogged;
                    char k2[512] = {0}, v2[512] = {0};
                    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), k2, sizeof(k2) - 1, nullptr, nullptr);
                    WideCharToMultiByte(CP_UTF8, 0, g_outbuf.c_str(), (int)g_outbuf.size(), v2, sizeof(v2) - 1, nullptr, nullptr);
                    logf("SUB [%s] -> [%s]", k2, v2);
                }
                return stable ? stable : &g_out;
            }
        }
        if (it != g_dict.end()) {
            g_outbuf = it->second;
            const FStringLite* stable = stable_out(it->second);
            if (g_hitsLogged < 300) {
                ++g_hitsLogged;
                char k[512] = {0}, v[512] = {0};
                WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), k, sizeof(k) - 1, nullptr, nullptr);
                WideCharToMultiByte(CP_UTF8, 0, g_outbuf.c_str(), (int)g_outbuf.size(), v, sizeof(v) - 1, nullptr, nullptr);
                logf("HIT [%s] -> [%s]", k, v);
            }
            return stable ? stable : &g_out;
        }
    }
    if (g_seen.size() < 20000 && g_seen.insert(text).second) {
        char utf8[4096] = {0};
        WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), utf8, sizeof(utf8) - 1, nullptr, nullptr);
        logf("STR %s", utf8);
    }
    return r;
}

static int Detour_FT_New_Memory_Face(void* library, const unsigned char* file_base, long file_size, long face_index, void** aface) {
    ++g_ftCalls;
    if (g_ftCalls <= 30) logf("FT call size=%ld idx=%ld", file_size, face_index);
    if (g_fontLoaded && (file_size == 84388 || file_size == 87540 || file_size == 168260 ||
                         file_size == 202744 || file_size == 158604 || file_size == 3939852)) {
        ++g_ftSubs;
        logf("FONT substitute size=%ld -> %u", file_size, (unsigned)g_fontLen);
        return g_origFT(library, g_font, (long)g_fontLen, face_index, aface);
    }
    return g_origFT(library, file_base, file_size, face_index, aface);
}

static void* g_ftAddr = nullptr;

static BOOL CALLBACK symCallback(PSYMBOL_INFO info, ULONG size, PVOID ctx) {
    (void)size; (void)ctx;
    const char* n = info->Name;
    if (strstr(n, "FText::ToString") && !g_origToString) {
        // recorded via explicit lookup later
    }
    if (strstr(n, "FT_New_Memory_Face") && !g_ftAddr) {
        g_ftAddr = (void*)info->Address;
        logf("SYM %s addr=%p", n, g_ftAddr);
    }
    return TRUE;
}

static void install_hooks() {
    HMODULE base = GetModuleHandleA(nullptr);
    MH_Initialize();

    void* toStringAddr = (void*)((unsigned char*)base + 0x10D8160);
    if (MH_CreateHook(toStringAddr, (void*)&Detour_ToString, (void**)&g_origToString) == MH_OK &&
        MH_EnableHook(toStringAddr) == MH_OK) {
        logf("ToString hook installed");
    } else {
        logf("ToString hook FAILED");
    }

    if (g_ftAddr && g_fontLoaded) {
        if (MH_CreateHook(g_ftAddr, (void*)&Detour_FT_New_Memory_Face, (void**)&g_origFT) == MH_OK &&
            MH_EnableHook(g_ftAddr) == MH_OK) {
            logf("FT_New_Memory_Face hook installed at %p", g_ftAddr);
        } else {
            logf("FT hook FAILED");
        }
    } else {
        logf("FT hook skipped (addr=%p fontLoaded=%d)", g_ftAddr, (int)g_fontLoaded);
    }
}

static DWORD WINAPI worker(LPVOID) {
    Sleep(250);
    char exe[MAX_PATH]; GetModuleFileNameA(nullptr, exe, MAX_PATH);
    std::string dir(exe); dir = dir.substr(0, dir.find_last_of('\\'));
    g_dir = dir;
    g_log = fopen((dir + "\\obf_proxy.log").c_str(), "w");
    if (!g_log) return 0;
    logf("worker start (early)");
    load_dict();
    load_font();

    HMODULE base = GetModuleHandleA(nullptr);
    g_ftAddr = (void*)((unsigned char*)base + 0x3131F50);
    install_hooks();
    logf("early hooks done");
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        CreateThread(nullptr, 0, worker, nullptr, 0, nullptr);
    }
    return TRUE;
}






