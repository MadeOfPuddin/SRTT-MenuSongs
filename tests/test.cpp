// test.exe <MenuSongs.dll> <default|comment|order|unknown|retry|nobank>: the plugin's hook over a stand-in post function, each mode with
// its own copy of the plugin and its own ini (build\test_<mode>.dll / .ini).
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "../src/songs.h"

typedef int (__cdecl* Post_t)(DWORD, DWORD, DWORD*, DWORD, DWORD);
static const DWORD MENU_MUSIC = 0xCAA34968;
static DWORD g_Event, g_Id = 100;
static int __cdecl Post(DWORD, DWORD ev, DWORD* id, DWORD, DWORD) { g_Event = ev; *id = ++g_Id; return 0; }

typedef void (__cdecl* Done_t)(DWORD, int, long, void*);
static int g_Loads, g_LoadFails;
static bool g_LoadOk = true;
static int __cdecl Load(const void* p, DWORD n, Done_t done, void* c, DWORD* id)
{
    if ((DWORD)p & 15 || n < 24 || memcmp(p, "BKHD", 4)) return 0x1F;
    g_Loads++;
    *id = ((const DWORD*)p)[3];
    done(*id, g_LoadOk && g_Loads > g_LoadFails ? 1 : 2, -1, c);
    return 1;
}

static int Fail(const char* what) { printf("FAILED: %s\n", what); return 1; }

static std::string Cue(DWORD ev)
{
    for (const Song& s : SONGS) if (s.event == ev) return s.cue;
    return "?";
}

int main(int argc, char** v)
{
    if (argc != 3) return Fail("usage");
    std::string mode = v[2], base = std::string(v[1]).substr(0, std::string(v[1]).find_last_of("\\/") + 1) + "test_" + mode;
    char full[MAX_PATH];
    GetFullPathNameA(base.c_str(), MAX_PATH, full, nullptr);
    std::string dll = std::string(full) + ".dll", ini = std::string(full) + ".ini";
    if (!CopyFileA(v[1], dll.c_str(), FALSE)) return Fail("copying the plugin");
    DeleteFileA(ini.c_str());

    std::vector<std::string> want;                      // songs that play before a repeat, in any order
    std::string first, text;                            // empty = any song may come first
    if (mode == "default" || mode == "retry" || mode == "nobank") {
        for (const Song& s : SONGS) if (s.on) want.push_back(s.cue);
    } else {
        for (const Song& s : SONGS) text += std::string(s.cue) + "=0\n";
        text = "[Songs]\nGENX_KANYE=1\n" + text;        // a name that doesn't exist changes nothing
        const char* on[] = { SONGS[2].cue, SONGS[5].cue, SONGS[9].cue };
        for (const char* c : on) {
            want.push_back(c);
            text.replace(text.find(std::string(c) + "=0") + strlen(c) + 1, 1, "1");
        }
        if (mode != "unknown") first = SONGS[5].cue;
        std::string line = mode == "comment" ? first + " \t;" + SONGS[2].cue : mode == "unknown" ? "NO_SUCH_SONG" : first;
        text = "[MenuSongs]\nFirstSong=" + line + "\nShuffle=" + (mode == "order" ? "0" : "1") + "\n" + text;
        FILE* f = fopen(ini.c_str(), "w");
        if (!f) return Fail("writing the ini");
        fputs(text.c_str(), f);
        fclose(f);
    }

    HMODULE m = LoadLibraryA(dll.c_str());
    auto t = m ? (Post_t(*)(Post_t, void*))GetProcAddress(m, "menusongs_test") : nullptr;
    if (!t) return Fail("loading the plugin");
    g_LoadFails = mode == "retry" ? 1 : 0;
    g_LoadOk = mode != "nobank";
    Post_t hook = t(Post, (void*)Load);
    // as the game does: ask every frame until something is posted
    for (int i = 0; i < 300 && !g_Event; i++) { DWORD id = 0; hook(1, MENU_MUSIC, &id, 0, 0); if (!g_Event) Sleep(16); }
    if (mode == "nobank") {
        if (g_Event != MENU_MUSIC || g_Loads != 3) return Fail("no way back to the game's menu music");
        printf("nobank: OK (%d tries)\n", g_Loads);
        return 0;
    }
    if (mode == "retry" && g_Loads != 2) return Fail("retry");

    // id 0 before a post = stopped by the game, which is not a failure
    std::vector<std::string> played;
    for (size_t i = 0; i < want.size(); i++) {
        DWORD id = 0;
        if (i) hook(1, MENU_MUSIC, &id, 0, 0);
        std::string c = Cue(g_Event);
        for (auto& p : played) if (p == c) return Fail("a song repeats before all have played");
        bool ok = false;
        for (auto& w : want) ok |= w == c;
        if (!ok) return Fail("a song that is off");
        played.push_back(c);
    }
    if (!first.empty() && played[0] != first) return Fail("first song");
    if (mode == "order" && (played[1] != want[0] || played[2] != want[2])) return Fail("order without shuffle");
    DWORD id = 0;
    hook(1, MENU_MUSIC, &id, 0, 0);
    if (Cue(g_Event) == played.back()) return Fail("the same song twice in a row");

    // posts that end at once: back to the game's music
    for (int i = 0; i < 3; i++) hook(1, MENU_MUSIC, &id, 0, 0);
    if (g_Event != MENU_MUSIC) return Fail("no way back to the game's menu music");
    printf("%s: OK (%d songs, first %s)\n", mode.c_str(), (int)played.size(), played[0].c_str());
    return 0;
}
