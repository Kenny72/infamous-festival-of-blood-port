/*
 * vk_overlay_lang -- the menu's own language (vk_overlay_lang.h).
 */
#include "vk_overlay_lang.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  define NOMINMAX
#  include <windows.h>
#endif

static const struct { const char* code; const char* native; } kMenuLang[] = {
    { "en",     "English" },
    { "fr",     "Fran\u00e7ais" },
    { "de",     "Deutsch" },
    { "it",     "Italiano" },
    { "es-es",  "Espa\u00f1ol (Espa\u00f1a)" },
    { "es-419", "Espa\u00f1ol (Latinoam\u00e9rica)" },
    { "pt-pt",  "Portugu\u00eas (Portugal)" },
    { "pt-br",  "Portugu\u00eas (Brasil)" },
    { "nl",     "Nederlands" },
    { "pl",     "Polski" },
    { "ru",     "\u0420\u0443\u0441\u0441\u043a\u0438\u0439" },
    { "ko",     "\ud55c\uad6d\uc5b4" },
    { "ja",     "\u65e5\u672c\u8a9e" },
    { "zh-s",   "\u7b80\u4f53\u4e2d\u6587" },
};
enum { N_LANG = (int)(sizeof kMenuLang / sizeof kMenuLang[0]) };

/* An English text with {0}, {1}... in it: any text may stand there ("Window {0} x {1}"). */
struct Tpl {
    std::vector<std::string> lit;   /* the text before, between and after the places: places + 1 pieces */
    std::vector<int> arg;           /* which number each place has */
    std::string out;                /* the translation, with the same {n} */
    size_t weight = 0;              /* letters in lit: the closest one wins */
};

static std::string s_dir;
static int s_cur;
static bool s_checked;
static std::unordered_map<std::string, std::string> s_exact, s_cache;
static std::vector<Tpl> s_tpl;

int ov_lang_count(void) { return N_LANG; }
const char* ov_lang_code(int i) { return i >= 0 && i < N_LANG ? kMenuLang[i].code : "en"; }
const char* ov_lang_native(int i) { return i >= 0 && i < N_LANG ? kMenuLang[i].native : "English"; }
int ov_lang_cur(void) { return s_cur; }
void ov_lang_dir(const char* dir) { s_dir = dir ? dir : ""; }

static bool ieq(const char* a, const char* b)
{
    for (;; a++, b++) {
        const char x = *a >= 'A' && *a <= 'Z' ? (char)(*a + 32) : *a, y = *b >= 'A' && *b <= 'Z' ? (char)(*b + 32) : *b;
        if (x != y) return false;
        if (!x) return true;
    }
}
int ov_lang_find(const char* code)
{
    if (!code) return -1;
    for (int i = 0; i < N_LANG; i++) if (ieq(code, kMenuLang[i].code)) return i;
    return -1;
}
int ov_lang_for_host(const char* code)
{
    if (!code || !*code) return 0;
    const int i = ov_lang_find(code);
    if (i >= 0) return i;
    if (!strncmp(code, "es", 2)) return ov_lang_find("es-419");
    if (!strncmp(code, "pt", 2)) return ov_lang_find("pt-pt");   /* Brazil's own code is pt-br */
    return 0;
}

/* ---- the file ---------------------------------------------------------------- */
static std::string trimmed(const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) a++;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) b--;
    return s.substr(a, b - a);
}
static std::string unescaped(const std::string& s)   /* "\n" = a new line */
{
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == 'n') { o += '\n'; i++; }
        else o += s[i];
    }
    return o;
}
/* "{12}" at i: its number, *len its length; else -1 */
static int place_at(const std::string& s, size_t i, size_t* len)
{
    if (s[i] != '{') return -1;
    size_t k = i + 1;
    int n = 0;
    while (k < s.size() && s[k] >= '0' && s[k] <= '9' && k < i + 3) n = n * 10 + (s[k++] - '0');
    if (k == i + 1 || k >= s.size() || s[k] != '}') return -1;
    *len = k + 1 - i;
    return n;
}
static void add_line(const std::string& en, const std::string& tr)
{
    if (en.empty() || tr.empty()) return;
    Tpl t;
    std::string piece;
    size_t len = 0;
    for (size_t i = 0; i < en.size();) {
        const int n = place_at(en, i, &len);
        if (n < 0) { piece += en[i++]; continue; }
        t.lit.push_back(piece); t.weight += piece.size(); piece.clear();
        t.arg.push_back(n);
        i += len;
    }
    if (t.arg.empty()) { s_exact[en] = tr; return; }
    t.lit.push_back(piece); t.weight += piece.size();
    t.out = tr;
    s_tpl.push_back(std::move(t));
}
static FILE* open_utf8(const std::string& p)
{
#ifdef _WIN32
    wchar_t w[1200];
    if (!MultiByteToWideChar(CP_UTF8, 0, p.c_str(), -1, w, (int)(sizeof w / sizeof w[0]))) return NULL;
    return _wfopen(w, L"rb");
#else
    return fopen(p.c_str(), "rb");
#endif
}
/* "= English" lines, each followed by its translation; "# ..." comments; "checked: yes" (a person went over it) */
static bool read_file(const char* code)
{
    s_exact.clear(); s_tpl.clear(); s_cache.clear(); s_checked = false;
    if (s_dir.empty()) return false;
    const std::string path = s_dir + "/" + code + ".txt";
    FILE* f = open_utf8(path);
    if (!f) { fprintf(stderr, "[overlay] menu language %s: no %s, staying in English\n", code, path.c_str()); return false; }
    std::string all;
    char buf[8192];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0 && all.size() < (4u << 20);) all.append(buf, n);
    fclose(f);
    if (all.size() >= 3 && !memcmp(all.data(), "\xEF\xBB\xBF", 3)) all.erase(0, 3);
    std::string en;
    for (size_t i = 0; i < all.size();) {
        size_t e = all.find('\n', i);
        if (e == std::string::npos) e = all.size();
        const std::string l = trimmed(all.substr(i, e - i));
        i = e + 1;
        if (l.empty()) { en.clear(); continue; }
        if (l[0] == '#') continue;
        if (l[0] == '=') { en = unescaped(trimmed(l.substr(1))); continue; }
        if (!en.empty()) { add_line(en, unescaped(l)); en.clear(); continue; }
        if (!strncmp(l.c_str(), "checked:", 8)) s_checked = trimmed(l.substr(8)) == "yes";
    }
    fprintf(stderr, "[overlay] menu language %s: %zu texts%s\n", code, s_exact.size() + s_tpl.size(), s_checked ? "" : " (machine translated)");
    return !s_exact.empty();
}

void ov_lang_select(int i)
{
    if (i < 0 || i >= N_LANG) i = 0;
    s_cur = 0;
    s_exact.clear(); s_tpl.clear(); s_cache.clear(); s_checked = false;
    if (i > 0 && read_file(kMenuLang[i].code)) s_cur = i;
}

/* ---- the lookup -------------------------------------------------------------- */
static bool look(const std::string& s, std::string& out, int depth);

/* s as `t` has it: the texts in its places */
static bool fits(const Tpl& t, const std::string& s, std::vector<std::string>& got)
{
    const size_t n = t.arg.size();
    if (s.size() < t.weight + n || s.compare(0, t.lit[0].size(), t.lit[0])) return false;
    const std::string& last = t.lit[n];
    if (s.compare(s.size() - last.size(), last.size(), last)) return false;
    size_t at = t.lit[0].size();
    got.clear();
    for (size_t k = 0; k < n; k++) {
        size_t e;
        if (k + 1 == n) e = s.size() - last.size();
        else e = s.find(t.lit[k + 1], at + 1);
        if (e == std::string::npos || e <= at) return false;
        got.push_back(s.substr(at, e - at));
        if (got.back().find(" \xC2\xB7 ") != std::string::npos) return false;   /* two parts of a line, not one text */
        at = e + t.lit[k + 1].size();
    }
    return true;
}
static bool by_place(const std::string& s, std::string& out, int depth)
{
    const Tpl* best = NULL;
    std::vector<std::string> got, g;
    for (const Tpl& t : s_tpl)
        if ((!best || t.weight > best->weight) && fits(t, s, g)) { best = &t; got = g; }
    if (!best) return false;
    out.clear();
    size_t len = 0;
    for (size_t i = 0; i < best->out.size();) {
        const int n = place_at(best->out, i, &len);
        if (n < 0) { out += best->out[i++]; continue; }
        for (size_t k = 0; k < best->arg.size(); k++)
            if (best->arg[k] == n) { std::string a; out += look(got[k], a, depth + 1) ? a : got[k]; break; }
        i += len;
    }
    return true;
}
static bool wide_end(const std::string& s)   /* ends in a full-width mark: no space after it */
{
    static const char* const kEnd[] = { "\u3002", "\uff01", "\uff1f", "\uff1a", "\uff09" };
    for (const char* e : kEnd) { const size_t n = strlen(e); if (s.size() >= n && !s.compare(s.size() - n, n, e)) return true; }
    return false;
}
/* The whole text; one with places; else its sentences (or its parts between "·"), each by itself. */
static bool look(const std::string& s, std::string& out, int depth)
{
    if (s.empty() || depth > 6) return false;
    const auto it = s_exact.find(s);
    if (it != s_exact.end()) { out = it->second; return true; }
    if (s[0] == ' ' || s[s.size() - 1] == ' ') {
        size_t a = 0, b = s.size();
        while (a < b && s[a] == ' ') a++;
        while (b > a && s[b - 1] == ' ') b--;
        std::string mid;
        if (a == b || !look(s.substr(a, b - a), mid, depth + 1)) return false;
        out = s.substr(0, a) + mid + s.substr(b);
        return true;
    }
    /* the longest beginning that is known, then the rest */
    std::string head, rest;
    const bool whole = by_place(s, out, depth);
    if (whole) {
        /* one with places can swallow a sentence that follows: the parts win when each is known */
        if (s.find(". ") == std::string::npos) return true;
        head = out;
    }
    for (size_t i = s.size(); i-- > 1;) {
        size_t skip = 0;
        if (s[i] == ' ' && strchr(".!?:", s[i - 1])) skip = 1;
        else if (s[i] == '\n') skip = 1;
        if (!skip || i + skip >= s.size()) continue;
        std::string a, b;
        const std::string first = s.substr(0, i);
        const auto e = s_exact.find(first);
        if (e != s_exact.end()) a = e->second;
        else if (whole || !by_place(first, a, depth)) continue;
        const bool known = look(s.substr(i + skip), b, depth + 1);
        if (whole && !known) continue;
        if (!known) b = s.substr(i + skip);
        out = a + (s[i] == '\n' ? "\n" : wide_end(a) && known ? "" : " ") + b;
        return true;
    }
    if (whole) { out = head; return true; }
    static const char kDot[] = " \xC2\xB7 ";
    const size_t d = s.find(kDot);
    if (d != std::string::npos) {
        std::string a, b;
        const std::string l = s.substr(0, d), r = s.substr(d + 4);
        const bool ka = look(l, a, depth + 1), kb = look(r, b, depth + 1);
        if (!ka && !kb) return false;
        out = (ka ? a : l) + kDot + (kb ? b : r);
        return true;
    }
    /* "Jump: Space", "Invincibility, Super jump: 2x higher": a list or a pair whose every part is known */
    for (const char* sep : { ", ", ": " }) {
        std::string o, a;
        size_t i = 0;
        bool all = s.find(sep) != std::string::npos;
        while (all) {
            const size_t e = s.find(sep, i);
            const std::string piece = s.substr(i, e == std::string::npos ? e : e - i);
            if (!look(piece, a, depth + 1)) { all = false; break; }
            o += a;
            if (e == std::string::npos) break;
            o += sep;
            i = e + 2;
        }
        if (all) { out = o; return true; }
    }
    /* the first sentence is not known, a later one may be */
    for (size_t i = 1; i + 1 < s.size(); i++)
        if (s[i] == ' ' && strchr(".!?", s[i - 1])) {
            std::string b;
            if (!look(s.substr(i + 1), b, depth + 1)) return false;
            out = s.substr(0, i + 1) + b;
            return true;
        }
    return false;
}

/* PS3_MENU_LANG_MISSED=<file>: the English texts shown without a translation, once each (tests) */
static void missed(const std::string& s)
{
    static const char* path = getenv("PS3_MENU_LANG_MISSED");
    if (!path || !*path) return;
    static std::set<std::string> seen;
    bool letters = false;
    for (char c : s) { if ((unsigned char)c >= 0x80 && (unsigned char)c != 0xC2 && (unsigned char)c != 0xB7) return; letters = letters || (c >= 'a' && c <= 'z'); }
    if (!letters || !seen.insert(ov_lang_code(s_cur) + s).second) return;
    if (FILE* f = fopen(path, "ab")) {
        fprintf(f, "%s\t", ov_lang_code(s_cur));
        for (char c : s) if (c == '\n') fputs("\\n", f); else fputc(c, f);
        fputc('\n', f);
        fclose(f);
    }
}

const char* ov_tr(const char* s)
{
    if (!s_cur || !s || !*s) return s;
    const auto it = s_cache.find(s);
    if (it != s_cache.end()) return it->second.c_str();
    const std::string key = s;
    std::string out;
    /* "Quit the game?###quitask", "Label##id": the id stays */
    const size_t id = key.find("##");
    const std::string text = id == std::string::npos ? key : key.substr(0, id);
    if (text.empty() || !look(text, out, 0)) { out = text; missed(text); }
    if (id != std::string::npos) out += key.substr(id);
    return s_cache.emplace(key, std::move(out)).first->second.c_str();
}

const char* ov_trf(const char* fmt, ...)
{
    static char ring[4][1024];
    static int at;
    char* b = ring[at = (at + 1) & 3];
    va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof ring[0], fmt, ap); va_end(ap);
    return ov_tr(b);
}

const char* ov_lang_notice(void)
{
    return !s_cur || s_checked ? "" : ov_tr("Machine translation. Found a mistake? Tell us on GitHub.");
}

void ov_lang_frame(void) { if (s_cache.size() > 3000) s_cache.clear(); }
