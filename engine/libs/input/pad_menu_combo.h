/*
 * pad_menu_combo.h -- the controller shortcut that opens the F2 menu: one to three buttons held together for a second.
 *
 * PS3_MENU_COMBO="l3+r3" (settings.ini, F2 > Controls > "Menu Controller Shortcut"): names as in input.toml's
 * [controller]; "off" = no shortcut. Not set: L3+R3, or none with PS3_OVERLAY_PAD=0. The buttons are the controller's own
 * (SDL gamepad button numbers, 21 / 22 = the triggers: the bits of g_pad_overlay_raw), so rebinding the game's controls
 * does not move the shortcut. cellPad.c keeps them from the game while they are held together (pmc_hide), vk_overlay.cpp
 * times the hold, vk_overlay_menupad.inc lets the player pick another one. No SDL, no Windows headers.
 */
#ifndef PAD_MENU_COMBO_H
#define PAD_MENU_COMBO_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "pad_input_map.h"

#define PMC_DEFAULT  (((uint32_t)1 << 7) | ((uint32_t)1 << 8))                    /* L3 + R3 */
#define PMC_MASK     ((((uint32_t)1 << 23) - 1u) & ~((uint32_t)1 << 5))           /* buttons and triggers; not the sticks' directions, not PS / Home */
#define PMC_MAX      3

static inline int pmc_count(uint32_t m) { int n = 0; for (; m; m &= m - 1u) n++; return n; }

/* "l3+r3" -> its bits; "off" (or "none") -> 0. 0 = not understood, *out untouched. */
static inline int pmc_parse(const char* s, uint32_t* out)
{
    uint32_t m = 0;
    char w[24];
    if (!s) return 0;
    while (*s == ' ') s++;
    if (!*s) return 0;
    for (;;) {
        size_t n = 0;
        while (*s && *s != '+') {
            if (*s != ' ') { if (n + 1 >= sizeof w) return 0; w[n++] = *s; }
            s++;
        }
        w[n] = 0;
        pim_lower(w);
        if (!m && !*s && (!strcmp(w, "off") || !strcmp(w, "none"))) { *out = 0; return 1; }
        const int b = pim_lookup(pim_pad_inputs, PIM_COUNT(pim_pad_inputs), w);
        if (b < 0 || !((uint32_t)1 << b & PMC_MASK)) return 0;
        m |= (uint32_t)1 << b;
        if (!*s) break;
        s++;
    }
    if (pmc_count(m) > PMC_MAX) return 0;
    *out = m;
    return 1;
}

/* Its bits -> what the settings file holds ("l3+r3", "off"). */
static inline void pmc_format(uint32_t m, char* out, size_t n)
{
    static const char* const names[23] = {
        "cross", "circle", "square", "triangle", "share", "ps", "options", "l3", "r3", "l1", "r1", "up", "down", "left", "right",
        "misc1", "paddle1", "paddle2", "paddle3", "paddle4", "touchpad", "l2", "r2",
    };
    size_t at = 0;
    m &= PMC_MASK;
    if (!m) { snprintf(out, n, "off"); return; }
    out[0] = 0;
    for (int b = 0; b < 23; b++)
        if (m >> b & 1u) {
            const int k = snprintf(out + at, n - at, "%s%s", at ? "+" : "", names[b]);
            if (k < 0 || (size_t)k >= n - at) return;
            at += (size_t)k;
        }
}

/* What counts at start: PS3_MENU_COMBO; not set or not understood: L3+R3, or none with PS3_OVERLAY_PAD=0. */
static inline uint32_t pmc_at_start(const char* combo, const char* overlay_pad)
{
    uint32_t m = 0;
    if (pmc_parse(combo, &m)) return m;
    return overlay_pad && overlay_pad[0] == '0' ? 0u : PMC_DEFAULT;
}

/* One controller's inputs without the shortcut's: hidden from the moment all of them are down until every one is up
 * again (so the last one let go is not a press of its own). *held: 0 at first, kept per controller. */
static inline uint32_t pmc_hide(uint32_t in, uint32_t combo, uint32_t* held)
{
    if (combo && (in & combo) == combo) *held = combo;
    else if (!(in & *held)) *held = 0;
    return in & ~*held;
}

#endif
