/*
 * (fob) Festival of Blood's own "only English audio" option, and a language chosen in the port's settings.
 *
 * The game keeps the option in the save (the byte at G + 0x958; its options menu sets it, func_000527A0). While it is
 * on, func_000A0354 answers English to every question about the voices' language, so the game opens english.psarc
 * whatever language it was told. A player who then picks another language in the F2 menu or the launcher would still
 * hear English. So choosing one turns the option off:
 *
 *   PS3_ENGLISH_AUDIO_OFF=1 (settings.ini)   the option read from the save counts as off. It is put to 0 in memory, so
 *       the game's own menu shows it off and its next save holds it so, and a request for the English voices made
 *       before that is answered with the game's language (runtime/ppu/ppu_fs_lang.h).
 *
 * The player turning it on again in the game wins: the setting goes back to 0. That is told apart from a loaded save by
 * the game's count of option changes (G + 0x92B8, func_001322D0), which its menu raises (by two) with the byte, and by
 * the rest of the block, which a loaded save replaces and the menu leaves alone.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern uint8_t* vm_base;

enum { EA_G_WORD = 0x009EE9A8u, EA_G = 0x00AB3A70u, EA_BYTE = 0x958u, EA_CHANGES = 0x92B8u, EA_REST = 0xA00u, EA_FEW = 24 };

static volatile int s_drop = -1;        /* the setting; -1 = not read yet */
static volatile int s_known;            /* s_byte / s_changes hold the last look */
static volatile uint32_t s_byte, s_changes;
static uint32_t s_rest[EA_REST / 4];    /* the block at the last look, and how many of its words changed since the one before */

static uint32_t ea_rd32(uint32_t a) { uint32_t v; memcpy(&v, vm_base + a, 4); return __builtin_bswap32(v); }
/* this EBOOT's option block, once the game has made it */
static int ea_ready(void) { return vm_base && ea_rd32(EA_G_WORD) == EA_G; }

static int ea_changed(void)
{
    int n = 0;
    for (uint32_t i = 0; i < EA_REST / 4; i++) {
        const uint32_t v = ea_rd32(EA_G + 4 * i);
        if (v != s_rest[i]) { n++; s_rest[i] = v; }
    }
    return n;
}

/* The game's option now: 1 on, 0 off, -1 not to be seen. */
int fob_english_audio(void) { return ea_ready() ? vm_base[EA_G + EA_BYTE] != 0 : -1; }

/* 1 while the option counts as off (PS3_ENGLISH_AUDIO_OFF). Called every frame and at each voice archive the game opens:
 * an option that came back with a save is put to 0; one the player just turned on in the game ends the setting. */
static int ea_look(void)
{
    if (s_drop < 0) { const char* e = getenv("PS3_ENGLISH_AUDIO_OFF"); s_drop = e && e[0] == '1'; }
    if (!ea_ready()) return s_drop;
    const uint32_t b = vm_base[EA_G + EA_BYTE] != 0, n = ea_rd32(EA_G + EA_CHANGES);
    const int others = ea_changed();
    if (s_drop && b) {
        if (s_known && !s_byte && n - s_changes - 1u < 8u && others <= EA_FEW) {
            s_drop = 0;
            fprintf(stderr, "[lang] the game's English audio option was turned on in the game: kept (count %u, %d words)\n", n, others);
        } else {
            vm_base[EA_G + EA_BYTE] = 0;
            fprintf(stderr, "[lang] the game's English audio option came on with the save: off, as a language was chosen in "
                            "the settings (count %u, before %u, %d words)\n", n, s_changes, others);
        }
    }
    s_byte = vm_base[EA_G + EA_BYTE] != 0;
    s_changes = n;
    s_known = 1;
    return s_drop;
}

/* the render thread and the game's file thread both look */
static volatile int s_lock;
static void ea_lock(void) { while (__atomic_exchange_n(&s_lock, 1, __ATOMIC_ACQUIRE)) { } }
static void ea_unlock(void) { __atomic_store_n(&s_lock, 0, __ATOMIC_RELEASE); }

int fob_english_audio_dropped(void)
{
    ea_lock();
    const int r = ea_look();
    ea_unlock();
    return r;
}

/* A language was chosen in the port's settings. */
static void ea_drop(void)
{
    ea_look();
    if (s_drop) return;
    s_drop = 1;
    fprintf(stderr, "[lang] a language was chosen: the game's English audio option counts as off\n");
    if (ea_ready()) { vm_base[EA_G + EA_BYTE] = 0; s_byte = 0; }
}
void fob_english_audio_drop(void) { ea_lock(); ea_drop(); ea_unlock(); }
