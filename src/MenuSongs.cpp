// MenuSongs.cpp -- Menu Songs: radio songs in the main menu of Saints Row: The Third.
// ASI plugin for the Ultimate ASI Loader; SaintsRowTheThird_DX11.exe of the Steam and GOG versions only (checked).
// The sounds are in a small Wwise bank inside the plugin (bank.h, tools\build_bank.py): one event per radio song, a copy of
// the menu music event with the song in place of the menu theme, played once.
//
// FUN_007ACDA0 starts the menu music. The main menu calls it every frame (from FUN_007AD210), the
// loading screen after it too, and it does nothing while the last post (playing id 0x05649AD4) is
// still playing. So when a song has ended the game itself asks for the next one. The only change
// is the CALL to the post function at 0x007ACDF6: the hook posts a song's event instead of
// main_menu_music. Stopping, fading and the volume setting stay the game's.
//
// The bank is loaded from memory by the exe's own Wwise at the first request (its objects refer to ones in the game's
// interface.bnk_pc, which is loaded by then). Until it is ready nothing is posted, and the game asks again next frame.
// If a song's event can't play, the game asks again at once;
// after a few such failures the game's own menu music is used.

#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <vector>
#include <algorithm>
#include "songs.h"
#include "bank.h"

#define VERSION "1.0.0"

static const DWORD DX11_TIMESTAMP = 0x4FBFD589, DX11_IMAGE_SIZE = 0x065CD000;
static const DWORD CALL_MENU_POST = 0x007ACDF6;
// push eax; mov eax,[0x05649B58]; push eax; CALL
static const BYTE CALL_SITE[] = { 0x50, 0xA1, 0x58, 0x9B, 0x64, 0x05, 0x50 };
static const int NUM_SONGS = sizeof SONGS / sizeof *SONGS;
static const DWORD MIN_PLAY_MS = 3000;     // ended sooner than this = did not play
static const int MAX_FAILS = 3;

typedef int (__cdecl* Post_t)(DWORD obj, DWORD event, DWORD* id, DWORD a, DWORD b);
static Post_t g_NextPost;
static char g_Ini[MAX_PATH];
static FILE* g_Log;

static bool g_Shuffle = true;
static int g_First = -1;                   // song that starts the first time, -1 = none
static std::vector<int> g_On;              // enabled songs
static std::vector<int> g_Queue;           // rest of the current round, played from the back
static int g_Last = -1, g_Fails = 0;
static DWORD g_LastPost = 0;
static unsigned g_Rand;

static void Log(const char* fmt, ...)
{
    if (!g_Log) return;
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(g_Log, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list a; va_start(a, fmt); vfprintf(g_Log, fmt, a); va_end(a);
    fputc('\n', g_Log); fflush(g_Log);
}

enum { BANK_NONE, BANK_LOADING, BANK_READY, BANK_FAILED };
static volatile LONG g_Bank = BANK_NONE;
static volatile LONG g_BankResult;
static DWORD g_BankStart = 0;
static int g_BankTries = 0;
static const DWORD BANK_RETRY_MS = 500, BANK_TIMEOUT_MS = 5000;
static const int BANK_TRIES = 3;

typedef void (__cdecl* BankDone_t)(DWORD bank, int result, long pool, void* cookie);
typedef int (__cdecl* LoadBank_t)(const void* data, DWORD size, BankDone_t done, void* cookie, DWORD* bank);
static LoadBank_t g_LoadBank;      // AK::SoundEngine::LoadBank, exported by the exe
static const char LOAD_BANK[] = "?LoadBank@SoundEngine@AK@@YA?AW4AKRESULT@@PBXKP6AXKW43@JPAX@Z2AAK@Z";

// on Wwise's bank thread
static void __cdecl BankDone(DWORD, int result, long, void*)
{
    g_BankResult = result;
    InterlockedExchange(&g_Bank, result == 1 ? BANK_READY : BANK_FAILED);
}

// true = the songs can be posted; *wait = not yet, ask again next frame
static bool BankReady(bool* wait)
{
    static bool ready = false, given = false;
    *wait = false;
    if (ready || given) return ready;
    DWORD now = GetTickCount();
    LONG state = g_Bank;
    if (state == BANK_READY) {
        Log("songs loaded after %lu ms", now - g_BankStart);
        return ready = true;
    }
    if (state == BANK_LOADING && now - g_BankStart >= BANK_TIMEOUT_MS) {
        Log("loading the songs takes too long: the game's menu music is used");
        given = true;
        return false;
    }
    if (state == BANK_FAILED && g_BankTries >= BANK_TRIES) {
        Log("the songs can't be loaded (result %ld): the game's menu music is used", g_BankResult);
        given = true;
        return false;
    }
    if (state == BANK_NONE || state == BANK_FAILED && now - g_BankStart >= BANK_RETRY_MS) {
        g_BankTries++;
        g_BankStart = now;
        g_Bank = BANK_LOADING;
        DWORD id = 0;
        int r = g_LoadBank ? g_LoadBank(BANK, sizeof BANK, BankDone, nullptr, &id) : 2;
        Log("loading the songs (bank 0x%08lX, %u bytes)%s", id, (unsigned)sizeof BANK, r == 1 ? "" : ": refused");
        if (r != 1) { g_BankResult = r; g_Bank = BANK_FAILED; }
    }
    *wait = true;
    return false;
}

static unsigned Rand(unsigned n)
{
    g_Rand ^= g_Rand << 13; g_Rand ^= g_Rand >> 17; g_Rand ^= g_Rand << 5;
    return g_Rand % n;
}

// Every enabled song once per round; a new round never starts with the song just played.
static int NextSong()
{
    if (g_Queue.empty()) {
        g_Queue.assign(g_On.rbegin(), g_On.rend());
        if (g_Shuffle) {
            for (size_t i = g_Queue.size(); i > 1; i--) std::swap(g_Queue[i - 1], g_Queue[Rand((unsigned)i)]);
            if (g_Queue.size() > 1 && g_Queue.back() == g_Last) std::swap(g_Queue.back(), g_Queue.front());
        }
    }
    int s = g_Queue.back();
    if (g_First >= 0) {
        s = g_First;
        g_First = -1;
        g_Queue.erase(std::remove(g_Queue.begin(), g_Queue.end(), s), g_Queue.end());
    } else {
        g_Queue.pop_back();
    }
    return s;
}

static int __cdecl MenuMusicPost(DWORD obj, DWORD event, DWORD* id, DWORD a, DWORD b)
{
    if (g_On.empty() || g_Fails >= MAX_FAILS) return g_NextPost(obj, event, id, a, b);
    bool wait;
    if (!BankReady(&wait)) return wait ? 0 : g_NextPost(obj, event, id, a, b);
    DWORD now = GetTickCount();
    // id 0 = the game stopped the music itself (left the menu); otherwise the last post ended
    if (g_LastPost && *id && now - g_LastPost < MIN_PLAY_MS) {
        Log("%s ended after %lu ms", SONGS[g_Last].cue, now - g_LastPost);
        if (++g_Fails >= MAX_FAILS) {
            Log("songs don't play: back to the game's menu music");
            return g_NextPost(obj, event, id, a, b);
        }
    } else if (g_LastPost && *id) {
        g_Fails = 0;
    }
    g_Last = NextSong();
    g_LastPost = now;
    int r = g_NextPost(obj, SONGS[g_Last].event, id, a, b);
    Log("playing %s (%s), id %lu%s", SONGS[g_Last].cue, SONGS[g_Last].station, *id, r ? ", post failed" : "");
    return r;
}

static void WriteDefaultIni()
{
    FILE* f = fopen(g_Ini, "w");
    if (!f) return;
    fputs("; Menu Songs: radio songs in the main menu. Read at game start.\n\n"
          "[MenuSongs]\n"
          "; 1 = radio songs, 0 = the game's own menu music\n"
          "Enabled=1\n"
          "; First song after starting the game: a name from the lists below, e.g. KRHYME_KANYE_WEST___POWER. Empty = random.\n"
          "FirstSong=\n"
          "; 1 = random order, 0 = in the order of the lists below. No song repeats until all have played.\n"
          "Shuffle=1\n\n"
          "; 1 = plays in the menu, 0 = doesn't\n"
          "[Songs]\n", f);
    const char* station = "";
    for (const Song& s : SONGS) {
        if (strcmp(station, s.station)) fprintf(f, "; %s\n", station = s.station);
        fprintf(f, "%s=%d\n", s.cue, s.on);
    }
    fclose(f);
}

static bool LoadIni()
{
    if (GetFileAttributesA(g_Ini) == INVALID_FILE_ATTRIBUTES) WriteDefaultIni();
    bool enabled = GetPrivateProfileIntA("MenuSongs", "Enabled", 1, g_Ini) != 0;
    g_Shuffle = GetPrivateProfileIntA("MenuSongs", "Shuffle", 1, g_Ini) != 0;
    char first[512];
    GetPrivateProfileStringA("MenuSongs", "FirstSong", "", first, sizeof first, g_Ini);
    // the ini API keeps a comment after the value as part of it
    first[strcspn(first, ";")] = 0;
    for (size_t n = strlen(first); n && (first[n - 1] == ' ' || first[n - 1] == '\t'); ) first[--n] = 0;
    for (int i = 0; i < NUM_SONGS; i++) {
        if (GetPrivateProfileIntA("Songs", SONGS[i].cue, SONGS[i].on, g_Ini)) g_On.push_back(i);
        if (!_stricmp(first, SONGS[i].cue)) g_First = i;
    }
    if (first[0] && g_First < 0) Log("FirstSong=%s: no such song", first);
    if (g_On.empty() && g_First >= 0) g_On.push_back(g_First);
    Log("Menu Songs " VERSION ": %s, %d of %d songs, %s, first: %s", enabled ? "on" : "off", (int)g_On.size(),
        NUM_SONGS, g_Shuffle ? "random order" : "in order", g_First >= 0 ? SONGS[g_First].cue : "-");
    return enabled;
}

static void Install()
{
    BYTE* exe = (BYTE*)GetModuleHandleA(nullptr);
    auto nt = (IMAGE_NT_HEADERS*)(exe + ((IMAGE_DOS_HEADER*)exe)->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != DX11_TIMESTAMP || nt->OptionalHeader.SizeOfImage != DX11_IMAGE_SIZE) {
        Log("not the supported SaintsRowTheThird_DX11.exe: nothing changed");
        return;
    }
    g_LoadBank = (LoadBank_t)GetProcAddress((HMODULE)exe, LOAD_BANK);
    if (!g_LoadBank) { Log("LoadBank not found in the exe: nothing changed"); return; }
    BYTE* p = (BYTE*)CALL_MENU_POST;
    if (memcmp(p - sizeof CALL_SITE, CALL_SITE, sizeof CALL_SITE) || p[0] != 0xE8) {
        Log("menu music call 0x%08lX not as expected: nothing changed", CALL_MENU_POST);
        return;
    }
    DWORD target = CALL_MENU_POST + 5 + *(DWORD*)(p + 1), old;
    g_NextPost = (Post_t)target;           // the game's function, or another plugin's hook
    if (!VirtualProtect(p + 1, 4, PAGE_EXECUTE_READWRITE, &old)) { Log("VirtualProtect failed"); return; }
    *(DWORD*)(p + 1) = (DWORD)&MenuMusicPost - (CALL_MENU_POST + 5);
    VirtualProtect(p + 1, 4, old, &old);
    Log("menu music call patched (was -> 0x%08lX)", target);
}

// Offline test: the hook over stand-ins for the post function and LoadBank.
extern "C" __declspec(dllexport) Post_t menusongs_test(Post_t post, LoadBank_t load)
{
    g_LoadBank = load;
    g_NextPost = post;
    return MenuMusicPost;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID)
{
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(inst);
    char path[MAX_PATH];
    GetModuleFileNameA(inst, path, MAX_PATH);
    if (char* dot = strrchr(path, '.')) *dot = 0;
    snprintf(g_Ini, sizeof g_Ini, "%s.ini", path);
    char log[MAX_PATH + 8];
    snprintf(log, sizeof log, "%s.log", path);
    g_Log = fopen(log, "w");
    LARGE_INTEGER q; QueryPerformanceCounter(&q);
    g_Rand = (unsigned)q.LowPart ^ GetTickCount() | 1;
    if (LoadIni()) Install();
    return TRUE;
}
