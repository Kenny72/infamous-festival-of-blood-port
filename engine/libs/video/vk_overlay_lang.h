/*
 * vk_overlay_lang -- the menu's own language (PS3_MENU_LANG).
 *
 * The program builds every text in English (logs, scripts and saved values never change with the language); ov_tr()
 * gives its translation where it is drawn or measured. The translations are plain text files, assets/lang/<code>.txt
 * (their format: assets/lang/README.md), shared with Setup.exe and the launcher (tools/setup_exe/Lang.cs, the same
 * rules). A text no file has stays English.
 *
 * Render thread only (ov_lang_* setters and ov_tr alike).
 */
#ifndef VK_OVERLAY_LANG_H
#define VK_OVERLAY_LANG_H

const char* ov_tr(const char* english);          /* its translation, else the text itself. Valid until the next frame */
const char* ov_trf(const char* fmt, ...)         /* the English text made as printf does, then ov_tr */
#if defined(__clang__) || defined(__GNUC__)
    __attribute__((format(printf, 1, 2)))
#endif
    ;

int         ov_lang_count(void);                 /* 0 = English */
const char* ov_lang_code(int i);                 /* what PS3_MENU_LANG takes: "en", "pt-br", ... */
const char* ov_lang_native(int i);               /* its own name for itself */
int         ov_lang_find(const char* code);      /* -1 = none of them */
int         ov_lang_for_host(const char* code);  /* the PC's language (a PS3_LANG code) -> the nearest of them, else 0 */
int         ov_lang_cur(void);
void        ov_lang_dir(const char* dir);        /* the folder of the .txt files */
void        ov_lang_select(int i);               /* reads its file; none or not readable: English */
const char* ov_lang_notice(void);                /* "machine translated ..." in that language, "" = English or checked by a person */
void        ov_lang_frame(void);                 /* at the start of a frame: what ov_tr returned before may go */

#endif
