/* The language archives' rules (runtime/ppu/ppu_fs_lang.h), without the game: Festival of Blood's two archives per
 * language ("english.psarc" and "english(fob).psarc"), what a chosen language swaps, and what it leaves alone.
 * The choice is read once a process, so each run checks one case:
 *   test_lang.exe <empty work folder> <case 0..5; 6..9 the European version> [<a story movie of the game, read only>]
 * Windows, in engine\: clang-cl /EHsc /std:c++20 /O1 /FIruntime/platform/win32_posix_min.h -Iinclude -Iruntime/ppu
 *   runtime/ppu/tests/test_lang.cpp /Fe:test_lang.exe
 */
#include "../../platform/win32_dirent.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#if defined(__clang__)
#pragma clang diagnostic ignored "-Weverything"
#endif
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "../../../libs/codec/stb_image.h"
extern "C" const char* ppu_vfs_root = ".";
extern "C" int fob_english_audio_dropped(void) { return getenv("PS3_ENGLISH_AUDIO_OFF") != NULL; }
static bool s_eu;
extern "C" int ps3_sysutil_language_in_use(void) { return s_eu ? 4 : 7; }   /* told German / Portuguese */
extern "C" const char* cellGame_get_title_id(void) { return s_eu ? "NPEA00322" : "NPUA80657"; }
#include "../ppu_fs_lang.h"

static int s_bad;
static std::string s_dir;
static void ask(const char* name, const char* want)
{
    char p[1100];
    snprintf(p, sizeof p, "%s%s", s_dir.c_str(), name);
    lang_redirect_host(p, sizeof p);
    const bool ok = s_dir + want == p;
    printf("%s  %-28s -> %s%s%s\n", ok ? "ok  " : "FAIL", name, p + s_dir.size(), ok ? "" : ", wanted ", ok ? "" : want);
    if (!ok) s_bad++;
}
static void touch(const char* n) { if (FILE* f = fopen((s_dir + n).c_str(), "wb")) fclose(f); }
static void in_use(int kind, const char* asked, const char* given)
{
    char a[LANG_NAME_MAX], g[LANG_NAME_MAX];
    ps3_lang_in_use(kind, a, g, sizeof a);
    const bool ok = !strcmp(a, asked) && !strcmp(g, given);
    printf("%s  in use, %s: %s given %s\n", ok ? "ok  " : "FAIL", kind ? "text" : "voice", a, g);
    if (!ok) s_bad++;
}

/* A movie's voice tracks after the swap: the game's language's id must sit on the served dub's track. */
static void movie(const char* path)
{
    std::vector<LangPatch> p;
    FILE* f = fopen(path, "rb");
    if (!f) { printf("FAIL  no movie %s\n", path); s_bad++; return; }
    uint8_t a[0x2C + 12 * 64] = {0}, b[sizeof a];
    fread(a, 1, sizeof a, f); memcpy(b, a, sizeof a);
    lang_scan_bik(f, path, p);
    fclose(f);
    for (const LangPatch& x : p) if (x.off + x.len <= sizeof b) memcpy(b + x.off, x.bytes, x.len);
    char ga[LANG_NAME_MAX], gu[LANG_NAME_MAX];
    ps3_lang_in_use(0, ga, gu, sizeof ga);
    const int ia = 10 + lang_game_index(ga), ib = 10 + lang_game_index(gu), nt = a[0x28];
    bool ok = p.size() == (ia == ib ? 0u : 2u);
    for (int i = 0; i < nt; i++) {
        const int was = a[0x2C + 8 * nt + 4 * i], now = b[0x2C + 8 * nt + 4 * i];
        if (now != (was == ia ? ib : was == ib ? ia : was)) ok = false;
    }
    printf("%s  movie: %d tracks, the game asks for %s (id %d), hears %s's track (id %d)\n", ok ? "ok  " : "FAIL", nt, ga, ia, gu, ib);
    if (!ok) s_bad++;
}

int main(int argc, char** argv)
{
    if (argc < 3) return 2;
    s_dir = std::string(argv[1]) + "/";
    const int c = atoi(argv[2]);
    s_eu = c >= 6;
    static const std::vector<const char*> us = { "english", "french", "latino", "brazilian" },
        eu = { "english", "french", "german", "italian", "spanish", "dutch", "polish", "portuguese", "russian" };
    if (s_eu) touch("british(fob)_text.psarc");   /* UK English: text only, the voices are english.psarc */
    for (const char* l : s_eu ? eu : us) {
        const std::string s = l;
        touch((s + ".psarc").c_str()); touch((s + "(fob).psarc").c_str()); touch((s + "(fob)_text.psarc").c_str());
    }
    touch("core.psarc"); touch("music.psarc");
    static const char* const env[][3] = {   /* PS3_LANG, PS3_VOICE_LANG, PS3_TEXT_LANG */
        { "pt-br", "same", "same" }, { "en", "brazilian", "brazilian" }, { "pt-br", "english", "same" },
        { "fr", "", "" }, { "en", "german", "german" }, { "en", "same", "latino" },
        { "de", "same", "same" }, { "de", "italian", "russian" }, { "en-gb", "same", "same" }, { "de", "same", "same" } };
    if (c == 9) _putenv_s("PS3_ENGLISH_AUDIO_OFF", "1");
    _putenv_s("PS3_LANG", env[c][0]); _putenv_s("PS3_VOICE_LANG", env[c][1]); _putenv_s("PS3_TEXT_LANG", env[c][2]);
    printf("-- case %d: PS3_LANG=%s voice=%s text=%s\n", c, env[c][0], env[c][1], env[c][2]);
    ask("core.psarc", "core.psarc");
    ask("music.psarc", "music.psarc");
    ask("infamous1(x.psarc", "infamous1(x.psarc");
    switch (c) {
    case 0:   /* the game picks; its own "always play English audio" (it asks for english) stays */
        ask("brazilian.psarc", "brazilian.psarc"); ask("brazilian(fob).psarc", "brazilian(fob).psarc");
        ask("english.psarc", "english.psarc");     ask("english(fob).psarc", "english(fob).psarc");
        ask("brazilian(fob)_text.psarc", "brazilian(fob)_text.psarc");
        break;
    case 1:
        ask("english.psarc", "brazilian.psarc"); ask("english(fob).psarc", "brazilian(fob).psarc");
        ask("english(fob)_text.psarc", "brazilian(fob)_text.psarc");
        in_use(0, "english", "brazilian"); in_use(1, "english", "brazilian");
        break;
    case 2:
        ask("brazilian.psarc", "english.psarc"); ask("brazilian(fob).psarc", "english(fob).psarc");
        ask("brazilian(fob)_text.psarc", "brazilian(fob)_text.psarc");
        in_use(0, "brazilian", "english"); in_use(1, "brazilian", "brazilian");
        break;
    case 3:
        ask("french(fob).psarc", "french(fob).psarc"); ask("english(fob).psarc", "english(fob).psarc");
        ask("french(fob)_text.psarc", "french(fob)_text.psarc");
        break;
    case 4:   /* not in this copy: the game's own */
        ask("english.psarc", "english.psarc"); ask("english(fob).psarc", "english(fob).psarc");
        ask("english(fob)_text.psarc", "english(fob)_text.psarc");
        ask("german(fob).psarc", "english(fob).psarc");   /* a dub the copy lacks is never silent */
        break;
    case 5:
        ask("english(fob).psarc", "english(fob).psarc"); ask("english(fob)_text.psarc", "latino(fob)_text.psarc");
        break;
    case 6:   /* Europe: the game picks; its own "always play English audio" stays */
        ask("german.psarc", "german.psarc"); ask("german(fob).psarc", "german(fob).psarc");
        ask("english(fob).psarc", "english(fob).psarc"); ask("german(fob)_text.psarc", "german(fob)_text.psarc");
        break;
    case 7:
        ask("german(fob).psarc", "italian(fob).psarc"); ask("german(fob)_text.psarc", "russian(fob)_text.psarc");
        in_use(0, "german", "italian"); in_use(1, "german", "russian");
        break;
    case 8:   /* no UK dub in the copy */
        ask("british(fob).psarc", "english(fob).psarc"); ask("british(fob)_text.psarc", "british(fob)_text.psarc");
        break;
    case 9:   /* the English audio option of the save, and a language chosen since */
        ask("english.psarc", "german.psarc"); ask("english(fob).psarc", "german(fob).psarc");
        break;
    }
    if (argc > 3 && (c <= 3 || c == 7)) movie(argv[3]);
    printf(s_bad ? "%d FAILED\n" : "all ok\n", s_bad);
    return s_bad ? 1 : 0;
}
