/*
 * inFAMOUS: Festival of Blood cheats for the port's in-game menu (F2 -> Cheats).
 *
 * Adapted from the inFAMOUS 2 port's cheats/cheats.cpp (MIT; its notes and credits: cheats/NOTES.md there,
 * the community codes by bungholio for the instruction alternatives). Festival of Blood's code is inFAMOUS 2's,
 * compiled again and moved, so each address below was found again in this EBOOT (NPUA80657 1.00) by the shape
 * the inFAMOUS 2 notes give (inFAMOUS 2 v1.04 addresses in brackets; found 2026-12-20):
 *
 *   [0x00ABD644]          Cole's character object (null outside play) [0x00A6E9E4]: the HUD's health/energy
 *                         check 0x000C58BC reads it through its module table ([0x009F3248 - 0x7FE4])
 *   character +0x7EC/+0x7F0   max / current health (float), as in inFAMOUS 2
 *   character +0x1F78/+0x1F80 energy / max energy (float) [+0x1F68/+0x1F70: Festival of Blood's object is 0x10 longer there]
 *   0x0015FBE8            Cole's per-frame character update, r3 = character [0x001578F8]; reached through the thunk
 *                         0x006A54CC (this -= 0x314); its health regeneration branch min(hp + rate*dt, max) at 0x15FCC8
 *   0x0037D400            SetHealth(r3 character, f1 new health) [0x00363904]
 *   0x0037D9E0            ApplyHealthDelta(r3 character, f1 delta, r5 damage or 0) [0x00363E54]: calls SetHealth
 *   0x0037DBD0            TakeDamage(r3 character, r4 damage: +0x7C amount, +0x64 source) [0x00364044]:
 *                         ApplyHealthDelta(-[r4+0x7C])
 *   0x001A6474 / 0x001A6508  the pad's 30-sample ring: max within a window / push [0x00196508 / 0x001965A8]
 *                         (+0xFF6C, as the pad's camera stick 0x001A6008); its constants [r2 - 0x7D28] [r2 - 0x7D30]
 *   patches.txt           the three instruction alternatives (jump height, AI speed, enemies never attack)
 *
 * Not ported (inFAMOUS 2's systems Festival of Blood does not have, or addresses not found yet): karma and its
 * ranks and boosts, ionic charges, battery shards, Static Thrusters and lightning colours (the powers' words: only
 * the UGC unlock and the grenade / rocket choice, 2026-12-21),
 * saved spots, crowd density, detail distance, XP (Festival of Blood has no XP).
 *
 * Needs a lift with the hook slots (fob/hooks.txt) and instruction slots (fob/patches.txt): tools/rebuild_win.py
 * passes both. Without them every cheat shows "needs the cheats lift" and nothing changes. Off = nothing changes:
 * every hook slot that only a cheat uses is empty, every instruction slot 0.
 *
 * Test knobs (scripted runs only):
 *   PS3_CHEATS="id=value,..."        at the first Cole update
 *   PS3_CHEATS_AT="t:id=value,..."   t seconds after PS3_CHEATS_AT_WAIT=<file> exists (unset: after the first Cole
 *                                    update); also t:selftest=1 (Invincibility through the game's ApplyHealthDelta),
 *                                    t:hurt=<fraction of max health>, t:drain=<blood>, t:powerdump=1 (power
 *                                    words and slots), t:ugcpowers=1 (the unlock), t:earn=<power>
 *   PS3_CHEATS_SCAN=1                every second, the words of Cole's object and of G that changed
 *   PS3_CHEATS_PROBE=1               Cole's numbers every second, the first damage events
 */
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include "ppu_recomp.h"
#include "ps3emu/ppu_hooks.h"
#include "ps3emu/ps3_module.h"

#include "ps3emu/ps3_cheats.h"
#include "ps3emu/ps3_discord.h"
#include "ps3emu/ps3_settings.h"     /* [lod] [crowd] the menu's Detail distance and Crowd density (live) */
#include "ps3emu/ps3_title_view.h"   /* [lod] gameplay or cutscene (fob_mouse.c marks it) */    /* [discord] the Discord profile's status (discord_status below) */
#ifndef PS3_CHEATS_HAVE_NO_CASUAL
#define PS3_CHEAT_NO_CASUAL 0
#endif

#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>
#include <thread>
#include <vector>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <emmintrin.h>   /* _mm_cvttsd_si32: the PPU's fctiwz (the ring fix) */
#include <string.h>

/* The game's own functions this file calls: the game module's, found by guest address in its function table. */
static ppu_hook_body cheats_game_fn(uint32_t addr)
{
    ppu_hook_body f = (ppu_hook_body)ps3_module_ppu_fn(addr);
    if (!f) {
        fprintf(stderr, "[cheats] FATAL: the game module has no function at 0x%08X\n", addr);
        fflush(stderr);
        abort();
    }
    return f;
}
#define CHEATS_GAME_FN(addr) ([]() -> ppu_hook_body { static const ppu_hook_body f = cheats_game_fn(addr); return f; }())
#define func_ApplyHealthDelta CHEATS_GAME_FN(0x0037D9E0u)

extern "C" void ps3_hud_world_ticked(void);   /* engine/libs/video/rsx_draw_engine.c: "the game world runs" */

namespace {

/* ---- Festival of Blood (NPUA80657 1.00) ------------------------------------------------- */
constexpr uint32_t kPlayerChar = 0x00ABD644;
constexpr uint32_t kHpMax = 0x7EC, kHp = 0x7F0, kEnergy = 0x1F78, kEnergyMax = 0x1F80;
constexpr uint32_t kFnColeUpdate = 0x0015FBE8;
constexpr uint32_t kFnSetHealth = 0x0037D400;
constexpr uint32_t kFnTakeDamage = 0x0037DBD0;
constexpr uint32_t kDmgAmount = 0x7C, kDmgSource = 0x64;
constexpr uint32_t kFnRingMax = 0x001A6474, kFnRingPush = 0x001A6514;
constexpr uint32_t kRingConstsToc = 0x7D28;   /* the ring functions' r30 = [r2 - this] */
enum { SLOT_JUMP = 1, SLOT_NPC_SPEED = 2, SLOT_NO_ATTACK = 3 };   /* fob/patches.txt */
/* The progress struct G (inFAMOUS 2 0x00A64E20; the same layout here, 2026-12-21): one word per power at G+0x40 + 4p
 * (1 unlocked, 2 requirement met, 4 bought: owned = 7; 8 / 0x10 forced on / off; 0x20 "new"), G+0x1C0 the 16 power
 * slots, G+0x38 the charges (max Cole+0x2888, 0 in Festival of Blood), G+0x97C / G+0x980 Cole's BLOOD, the HUD's
 * meter (58 at most in the test save; it drains about 0.2 a second, and the power use 0x0015D148 spends it through
 * 0x0015C800 along with the energy and the charges). The energy (Cole +0x1F78) stays full in Festival of Blood:
 * the first Infinite blood refilled that and changed nothing (the player's report, 2026-12-21). */
constexpr uint32_t kProgress = 0x00AB3A70;
constexpr uint32_t kGPowers = 0x40, kGCharges = 0x38, kGMeter = 0x97C, kGMeterMax = 0x980, kChargesMax = 0x2888;
constexpr uint32_t kFnSetMeter = 0x001324A8;   /* (G, f1): G+0x97C = clamp(f1, 0, G+0x980), and the save is marked changed */
constexpr uint32_t kFnSetSlot = 0x0013759C;   /* (G, slot, power): the game's equip (event 79, the slot's candidate list) */
constexpr uint32_t kFnPowerBit1 = 0x00137F18, kFnPowerBit2 = 0x00137EB0, kFnPowerBit4 = 0x00137E48;   /* (G, p, on) */

/* Cole's skins (2026-12-21): the data's skin table (i2.xpps) lists cole_default "New Marais Cole", cole_bitten
 * "Infected Cole", cole_corrupted "Full Vampire", cole_jbintro, cole_kessler, cole_gold_amp, each with a key and an
 * unlock-flag index (-1 = none; the others are inFAMOUS 2's DLC entitlement flags). The script property
 * AVAILABLE_SKINS (getter 0x0016FB24, which the Options menu's "Skin:" row reads) offers a skin when 0x0016EFB0 finds
 * its key absent from the locked-keys list at 0x00B52218 { data, count } (and its flag, if any, set). In a save
 * that finished the story the list holds 7A87 (New Marais Cole) and 8047E (Full Vampire, the UGC missions' reward
 * "u_reward_skin_corrupted"): taking 8047E out makes the menu offer Full Vampire (run 20261221-172808). */
constexpr uint32_t kSkinLocked = 0x00B52218;   /* { data, count } */
constexpr uint32_t kSkinFullVampire = 0x0008047E;

/* ---- guest helpers (guest thread: inside a hook) ------------------------------------ */
bool gptr(uint32_t a) { return a >= 0x10000u && a < 0xC0000000u && !(a & 3u); }
float rdf(uint32_t a) { uint32_t u = vm_read32(a); float f; memcpy(&f, &u, 4); return f; }
void wrf(uint32_t a, float f) { uint32_t u; memcpy(&u, &f, 4); vm_write32(a, u); }
uint32_t player() { const uint32_t c = vm_read32(kPlayerChar); return gptr(c) ? c : 0; }
double now_s()
{
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

/* ---- state ------------------------------------------------------------------------- */
std::atomic<int> g_god{0}, g_energy{0}, g_onehit{0}, g_refill{0}, g_unlock_ugc{0}, g_skin{0}, g_jump{0};

/* Super jump (2026-12-21; inFAMOUS 2's instruction alternative found nothing here): Cole's vertical speed is
 * Cole+0x1588 (run 20261221-182313: a jump 0 -> ~630, then down by ~1500/s). Scaling it at take-off does nothing
 * (the next frame starts from the game's own speed again: runs -182457 / -182751, also with the physics body's
 * copy [Cole+0x138]+0x18), so the cheat lowers Cole's gravity (Cole+0x168, z of the character's gravity vector
 * +0x160, -1500; inFAMOUS 2's notes: the air controller copies it every air frame) to 1/n while he rises after a
 * jump: n times as high, and the fall at the game's own gravity. */
constexpr uint32_t kVz = 0x1588, kGravZ = 0x168;
const float kJumpMul[] = { 1.0f, 2.0f, 3.0f, 5.0f, 10.0f };
/* (2026-12-21, the player: the low gravity of the whole rise made the jump floaty, landing tedious) Two phases now:
 * Cole keeps his take-off speed (gravity almost 0) for t1 = (n - 1) v0 / (2 |g|), which gains (n - 1) times the
 * game's jump height, then the game's own gravity for the rest: n times as high, a rise of (n + 1) / 2 times the
 * game's (5x: 3 instead of 5; 10x: 5.5 instead of 10) and the game's own arc from there down. */
void super_jump(uint32_t c)
{
    static float g0, was, v0;
    static bool rising;
    static double t_end;
    const float vz = rdf(c + kVz), gz = rdf(c + kGravZ);
    const int i = g_jump.load(std::memory_order_relaxed);
    const double t = now_s();
    if (!rising && gz < -100.0f) g0 = gz;                        /* the game's gravity, while we have not changed it */
    if (i > 0 && i < 5 && !rising && was < 100.0f && vz > 400.0f && vz < 2000.0f && g0 < 0.0f) {
        rising = true;
        v0 = vz;
        t_end = t + (double)(kJumpMul[i] - 1.0f) * (double)vz / (2.0 * (double)-g0);
        static int n;
        if (n++ < 20) fprintf(stderr, "[cheats] super jump: take-off %g, held for %.2f s (x%g)\n", vz, t_end - t, (double)kJumpMul[i]);
    }
    if (rising) {
        const float hold = g0 * 0.001f;
        /* the end: the time is up, he hit something (slower than 80% of the take-off), or the setting went off */
        if (t >= t_end || vz < 0.8f * v0 || i <= 0 || i >= 5) { rising = false; if (g0 < 0.0f) wrf(c + kGravZ, g0); }
        else if (gz != hold) wrf(c + kGravZ, hold);
    }
    was = vz;
}
bool s_probe, s_timeline, s_env_done;
std::atomic<int> s_blocked{0}, s_boosted{0}, s_dmg_logged{0};
std::atomic<long long> s_ticks{0};

void hooks_update();
void lod_crowd_first();   /* [lod] [crowd] below */
void unlock_ugc_powers(struct ppu_context* ctx);
void equip_pending(struct ppu_context* ctx);
void timeline_poll(struct ppu_context* ctx, uint32_t c);
void probe_tick(uint32_t c);
void jump_probe(uint32_t c);
void skin_unlock_key(uint32_t key);

/* Run one of the game's functions from inside a hook (the guest thread, at a call boundary), with the registers
 * `setup` sets; ctx is put back after. */
template <class F>
void call_game(struct ppu_context* ctx, ppu_hook_body fn, F setup)
{
    static ppu_context saved;
    memcpy(&saved, ctx, sizeof saved);
    setup(ctx);
    ppu_hook_call(ctx, fn);
    memcpy(ctx, &saved, sizeof saved);
}

/* Cole's per-frame update: after the game's own, refill / add what the cheats ask for. */
void hook_cole_update(struct ppu_context* ctx, ppu_hook_body body)
{
    const uint32_t self = (uint32_t)ctx->gpr[3];
    ppu_hook_call(ctx, body);
    lod_crowd_first();
    const uint32_t c = player();
    if (!c || self != c) {
        static int mis;
        if (s_probe && mis < 5) { mis++; fprintf(stderr, "[cheats] probe: update of %08X, player %08X\n", self, c); }
        return;
    }
    if (!s_ticks.fetch_add(1, std::memory_order_relaxed))
        fprintf(stderr, "[cheats] Cole's update runs (character %08X, health %g/%g, energy %g/%g)\n",
                c, rdf(c + kHp), rdf(c + kHpMax), rdf(c + kEnergy), rdf(c + kEnergyMax));
    ps3_hud_world_ticked();
    if (!s_env_done) { s_env_done = true; ps3_cheats_env(); hooks_update(); }
    if (g_energy.load(std::memory_order_relaxed)) {
        const float mx = rdf(c + kEnergyMax);
        if (mx > 0.0f && rdf(c + kEnergy) < mx) wrf(c + kEnergy, mx);
        const float bmax = rdf(kProgress + kGMeterMax);   /* the blood, through the game's own setter */
        if (bmax > 0.0f && rdf(kProgress + kGMeter) < bmax)
            call_game(ctx, cheats_game_fn(kFnSetMeter), [&](struct ppu_context* x) { x->gpr[3] = kProgress; x->fpr[1] = (double)bmax; });
    }
    if (g_refill.exchange(0)) {
        const float mx = rdf(c + kHpMax);
        if (mx > 0.0f) wrf(c + kHp, mx);
    }
    if (g_unlock_ugc.exchange(0)) unlock_ugc_powers(ctx);
    if (g_skin.load(std::memory_order_relaxed)) skin_unlock_key(kSkinFullVampire);   /* again after every load */
    super_jump(c);
    equip_pending(ctx);
    if (s_timeline) timeline_poll(ctx, c);
    if (s_probe) probe_tick(c);
    static const bool jp = getenv("PS3_CHEATS_JUMPPROBE") && getenv("PS3_CHEATS_JUMPPROBE")[0] == '1';
    if (jp) jump_probe(c);
}

/* SetHealth: with Invincibility Cole's health never goes down (healing still works). */
void hook_set_health(struct ppu_context* ctx, ppu_hook_body body)
{
    if (g_god.load(std::memory_order_relaxed)) {
        const uint32_t ch = (uint32_t)ctx->gpr[3];
        if (ch && ch == player()) {
            const float cur = rdf(ch + kHp);
            if (ctx->fpr[1] < (double)cur) { ctx->fpr[1] = (double)cur; s_blocked.fetch_add(1, std::memory_order_relaxed); }
        }
    }
    ppu_hook_call(ctx, body);
}

/* The damage's source is Cole: the character itself, or an object whose +0x1C is it. */
bool s_onehit_any;   /* PS3_CHEATS_ONEHIT_ANY=1 (tests): every source counts as Cole */
bool from_player(uint32_t src, uint32_t c)
{
    if (!gptr(src)) return false;
    if (src == c || s_onehit_any) return true;
    /* Festival of Blood (run 20261221-181929): Cole's bolts, blasts and grenades name as their source the object
     * at Cole+0x3C0 (also at +0x400 / +0x544 / +0x558 / +0x1E20), whose [+8]+0xD0 is Cole; inFAMOUS 2's
     * [src+0x1C] is 0 here */
    if (src == vm_read32(c + 0x3C0)) return true;
    const uint32_t o = vm_read32(src + 8);
    return gptr(o) && vm_read32(o + 0xD0) == c;
}

/* TakeDamage: with one-hit kills a hit of Cole's on another character is at least that character's health; the damage
 * object is put back afterwards. */
/* (probing) people seen by the damage hook, for their walking speed (the character's velocity +0x1580, as Cole's) */
std::atomic<uint32_t> s_npc[32];
void npc_note(uint32_t a)
{
    if (!gptr(a)) return;
    for (auto& n : s_npc) if (n.load() == a) return;
    for (auto& n : s_npc) { uint32_t z = 0; if (n.compare_exchange_strong(z, a)) return; }
}
void npc_speed_tick()
{
    static double last; const double t = now_s();
    if (t - last < 1.0) return;
    last = t;
    float sum = 0.0f; int n = 0, moving = 0;
    for (auto& e : s_npc) {
        const uint32_t a = e.load();
        if (!a || rdf(a + kHp) <= 0.0f) continue;
        const float vx = rdf(a + 0x1580), vy = rdf(a + 0x1584), v = sqrtf(vx * vx + vy * vy);
        if (!(v == v) || v > 5000.0f) continue;
        sum += v; n++; if (v > 20.0f) moving++;
    }
    if (n) fprintf(stderr, "[cheats] people: %d known, %d moving, mean speed %g\n", n, moving, sum / n);
}

void hook_take_damage(struct ppu_context* ctx, ppu_hook_body body)
{
    const uint32_t victim = (uint32_t)ctx->gpr[3], dmg = (uint32_t)ctx->gpr[4];
    if (s_probe && gptr(dmg)) { npc_note(victim); const uint32_t sv = vm_read32(dmg + kDmgSource); if (gptr(sv) && rdf(sv + kHp) > 0.0f && rdf(sv + kHpMax) > 0.0f) npc_note(sv); }
    const uint32_t c = player();
    uint32_t old_bits = 0;
    bool boosted = false;
    if (c && gptr(dmg) && gptr(victim) && victim != c) {
        const uint32_t src = vm_read32(dmg + kDmgSource);
        const bool mine = from_player(src, c);
        if (s_probe && s_dmg_logged.fetch_add(1) < 40)
            fprintf(stderr, "[cheats] damage: victim %08X hp %g amount %g src %08X [src+1C] %08X mine %d\n",
                    victim, rdf(victim + kHp), rdf(dmg + kDmgAmount), src, gptr(src) ? vm_read32(src + 0x1C) : 0, mine ? 1 : 0);
        static std::atomic<int> s_src_logged{0};
        if (s_probe && rdf(dmg + kDmgAmount) != 0.0f && s_src_logged.fetch_add(1) < 6) {   /* how a source links to Cole */
            char line[400]; int n = 0;
            for (uint32_t o = 0; o < 0x100; o += 4) n += snprintf(line + n, sizeof line - n, "%s%X", o ? " " : "", vm_read32(dmg + o));
            fprintf(stderr, "[cheats] damage object %08X: %s\n", dmg, line);
            for (uint32_t o = 0; o < 0x400; o += 4) if (gptr(src) && vm_read32(src + o) == c) fprintf(stderr, "[cheats]   src+%X = Cole\n", o);
            for (uint32_t o = 0; o < 0x100; o += 4) if (vm_read32(dmg + o) == c) fprintf(stderr, "[cheats]   dmg+%X = Cole\n", o);
            for (uint32_t o = 0; o < 0x3000; o += 4) if (vm_read32(c + o) == src) fprintf(stderr, "[cheats]   Cole+%X = src\n", o);
            for (uint32_t o = 0; o < 0x400 && gptr(src); o += 4) {   /* one level deeper */
                const uint32_t q = vm_read32(src + o);
                if (gptr(q) && q != c && q >= 0x30000000u)
                    for (uint32_t k = 0; k < 0x100; k += 4) if (vm_read32(q + k) == c) fprintf(stderr, "[cheats]   [src+%X]+%X = Cole\n", o, k);
            }
        }
        if (g_onehit.load(std::memory_order_relaxed) && mine) {
            old_bits = vm_read32(dmg + kDmgAmount);
            float amt; memcpy(&amt, &old_bits, 4);
            const float need = rdf(victim + kHp) + 1.0f;
            if (amt > 0.0f && amt < need) { wrf(dmg + kDmgAmount, need); boosted = true; s_boosted.fetch_add(1); }
        }
    } else if (s_probe && c && victim == c && gptr(dmg) && s_dmg_logged.fetch_add(1) < 40) {
        fprintf(stderr, "[cheats] damage to Cole: hp %g amount %g src %08X\n", rdf(c + kHp), rdf(dmg + kDmgAmount),
                vm_read32(dmg + kDmgSource));
    }
    ppu_hook_call(ctx, body);
    if (boosted) vm_write32(dmg + kDmgAmount, old_bits);
    if (boosted && s_probe) fprintf(stderr, "[cheats] one-hit: victim %08X health after the hit %g\n", victim, rdf(victim + kHp));
}

/* ---- fix (always on): the pad's 30-sample ring ------------------------------------------
 * 0x001A6474 [inFAMOUS 2 0x00196508]: the largest value in a 30-entry ring of (int time, float value) samples
 * (obj+0x240 the newest's index, obj+0x244 + 8*i the samples) among those newer than the newest sample's time minus
 * a window. It walks back from the newest and stops at the first OLDER sample, with no bound on the walk: when all
 * 30 are newer than the cut it goes round the ring forever (it froze one of inFAMOUS 2's missions for good). The
 * hook runs the game's own body whenever some sample is older than the cut; only when none is, it gives the max of
 * the whole ring, in the body's arithmetic. The push 0x001A6514 also keeps every sample in a host ring of 1024, so
 * "the largest within the last <window>" sees the whole window at PC frame rates (the game's 30 samples are 1 s at
 * 30 fps, 150 ms at 200 fps). PS3_FIX_RING_LAP=0: the game's body always; PS3_PAD_RING_HOST=0: the game's 30. */
bool s_fix_ring = true, s_fix_ring_force = false, s_ring_host = true;
std::atomic<int> s_ring_saves{0}, s_ring_wide{0};
uint32_t fctiwz(double v)
{
    const int32_t i = _mm_cvttsd_si32(_mm_set_sd(v));
    return (i == INT32_MIN && v > 0.0) ? 0x7FFFFFFFu : (uint32_t)i;
}
struct HostRing { uint32_t obj, n, head; struct { int32_t t; uint32_t v; } s[1024]; };
HostRing s_hring[4];
HostRing* host_ring(uint32_t obj, bool make)
{
    for (HostRing& r : s_hring) if (r.obj == obj) return &r;
    if (!make) return nullptr;
    for (HostRing& r : s_hring) if (!r.obj) { r.obj = obj; r.n = 0; r.head = 0; return &r; }
    return nullptr;
}
void hook_ring_push(struct ppu_context* ctx, ppu_hook_body body)
{
    const uint32_t obj = (uint32_t)ctx->gpr[3];
    ppu_hook_call(ctx, body);
    const uint32_t head = vm_read32(obj + 0x240);
    if (head > 0x1D) return;
    const int32_t t = (int32_t)vm_read32(obj + 0x244 + head * 8u);
    const uint32_t v = vm_read32(obj + 0x248 + head * 8u);
    HostRing* r = host_ring(obj, true);
    if (!r) return;
    if (r->n && r->s[r->head].t == t && r->s[r->head].v == v) return;
    r->head = (r->head + 1u) & 1023u;
    r->s[r->head].t = t; r->s[r->head].v = v;
    if (r->n < 1024u) r->n++;
}
void hook_ring_max(struct ppu_context* ctx, ppu_hook_body body)
{
    const uint32_t obj = (uint32_t)ctx->gpr[3];
    const uint32_t head = vm_read32(obj + 0x240);
    if (head > 0x1D) { ppu_hook_call(ctx, body); return; }   /* not the ring we know: the game's code */
    const uint32_t kc = vm_read32((uint32_t)ctx->gpr[2] - kRingConstsToc);   /* the body's r30: its constants */
    const double w = (double)(float)fma(ctx->fpr[1], (double)rdf(kc - 0x7FE8), (double)rdf(kc - 0x7FE0));
    const uint32_t win = fctiwz(w);
    const uint32_t newest = vm_read32(obj + 0x244 + head * 8u);
    int32_t cut = (int32_t)(newest - win);
    if (cut < 0) cut = 0;
    if (s_ring_host && !s_fix_ring_force) {
        const HostRing* r = host_ring(obj, false);
        if (r && r->n && r->s[r->head].t == (int32_t)newest && r->s[r->head].v == vm_read32(obj + 0x248 + head * 8u)) {
            float m = rdf(kc - 0x7FF8);
            uint32_t k = 0;
            for (uint32_t i = r->head; k < r->n; k++, i = (i - 1u) & 1023u) {
                if (r->s[i].t < cut) break;
                float v; memcpy(&v, &r->s[i].v, 4);
                const float d = (float)((double)m - (double)v);
                m = (d >= 0.0f) ? m : v;
            }
            ctx->fpr[1] = (double)m;
            if (k > 30u && s_ring_wide.fetch_add(1) < 3)
                fprintf(stderr, "[fix] pad ring %08X: a %d-tick window held %u samples (the game's ring keeps 30)\n", obj,
                        (int32_t)win, k);
            return;
        }
    }
    for (uint32_t i = 0; i <= 0x1D && !s_fix_ring_force; i++)
        if ((int32_t)vm_read32(obj + 0x244 + i * 8u) < cut) { ppu_hook_call(ctx, body); return; }
    float m = rdf(kc - 0x7FF8);
    for (uint32_t n = 0, i = head; n <= 0x1D; n++, i = i ? i - 1u : 0x1Du) {
        const float v = rdf(obj + 0x244 + i * 8u + 4u);
        const float d = (float)((double)m - (double)v);
        m = (d >= 0.0f) ? m : v;
    }
    ctx->fpr[1] = (double)m;
    if (s_ring_saves.fetch_add(1) < 5)
        fprintf(stderr, "[fix] ring max %08X: all 30 samples are newer than %d (newest %u, window %d): the game's loop "
                "would never end; max of the whole ring %g\n", obj, cut, newest, (int32_t)win, (double)m);
}

/* ---- Unlock the UGC mission powers ------------------------------------------------------------
 * Sticky Rockets (power 34, "StickyRocket") and Cluster Grenades (power 21, "CloudGrenade") came with playing 5 and
 * 10 user-made (UGC) missions, whose servers are gone. The game's own unlock (the stunt counter 0x0005A960, run by
 * a script once a count reaches its number) sets the "requirement met" bit (0x00137EB0) of a power whose
 * "unlocked" bit is on, then the "bought" bit (0x00137E48); both go through SetPowerState 0x00137B20, which saves
 * them and tells the game. This does the same, on the game's thread (Cole's update), the unlocked bit first if a
 * save lacks it. In the player's save (2026-12-21) both powers stood at 1 (unlocked, not met); the 60-stake
 * Sticky Grenades is power 22 ("DoubleGrenade", owned there), the 80-stake Tripwire Rockets power 36 ("BoloRocket"). */
/* The power slots (G+0x1C0 + 4 x slot; the test save: 4 rocket 31, 5 blast 15, 6 grenade 22, 10 bolt 8, 0 / 11 / 12
 * the vampire powers 49 / 48 / 51). Festival of Blood has no powers menu: the game equips an upgrade when it is
 * earned and the player cannot go back, so the Cheats page's Powers rows pick among the ones this save owns (the
 * game's equip 0x0013759C; the player asked for the bolts too, 2026-12-21). */
/* The swappable buttons (slot, the standard power, then its upgrades; the names are the game's own, e_powerk_* and
 * its Festival of Blood tips u_brief_tip_*: Double Grenade is the 60-stake upgrade some guides call Sticky
 * Grenades; Scythe Bolt = WideBolt 6, a Festival of Blood tip exists for it). The standard power reads 01 once an
 * upgrade is earned (the game takes its "bought" bit away), so for it "unlocked" is enough. */
enum { SLOT_ROCKET = 4, SLOT_BLAST = 5, SLOT_GRENADE = 6, SLOT_BOLT = 10 };
enum { SW_BOLT, SW_BLAST, SW_GRENADE, SW_ROCKET, SW_N };
const char* const kBoltNames[] = { "Alpha Bolt", "Magnum Bolt", "Scythe Bolt" };
const char* const kBlastNames[] = { "Alpha Blast", "Punch Blast" };
const char* const kGrenNames[] = { "Alpha Grenade", "Double Grenade", "Cluster Grenade" };
const char* const kRockNames[] = { "Alpha Rocket", "Tripwire Rocket", "Sticky Rocket" };
struct Swap { int slot; int n; uint32_t powers[3]; const char* const* names; };
const Swap kSwap[SW_N] = {
    { SLOT_BOLT,    3, { 8, 3, 6 },    kBoltNames },    /* BasicBolt, FatBolt (10 Firstborn), WideBolt */
    { SLOT_BLAST,   2, { 11, 15, 0 },  kBlastNames },   /* BasicBlast, PunchBlast (20 stakes) */
    { SLOT_GRENADE, 3, { 25, 22, 21 }, kGrenNames },    /* BasicGrenade, DoubleGrenade (60 stakes), CloudGrenade (UGC) */
    { SLOT_ROCKET,  3, { 31, 36, 34 }, kRockNames },    /* BasicRocket, BoloRocket (80 stakes), StickyRocket (UGC) */
};
std::atomic<int> g_equip[SW_N] = { {-1}, {-1}, {-1}, {-1} };   /* a choice to put in its slot, -1 none */
uint32_t power_word(uint32_t p) { return vm_read32(kProgress + kGPowers + 4 * p); }
bool power_owned(uint32_t p)
{
    const uint32_t w = power_word(p);
    return (w & 8) || (!(w & 0x10) && (w & 7) == 7);
}
uint32_t slot_power(int slot) { return vm_read32(kProgress + 0x1C0 + 4 * (uint32_t)slot); }
void equip(struct ppu_context* ctx, int slot, uint32_t p, const char* name, bool standard)
{
    char msg[96];
    const uint32_t w = power_word(p);
    if (!(standard ? (w & 1) != 0 && !(w & 0x10) : power_owned(p))) {
        snprintf(msg, sizeof msg, "%s: not earned in this save", name);
        ps3_cheats_notice(msg, 4.0);
        fprintf(stderr, "[cheats] equip: power %u not owned (%02X), slot %d keeps %d\n", p, w, slot, (int)slot_power(slot));
        return;
    }
    if (standard && !power_owned(p)) {
        /* the game's slot check (0x0013786C) puts back any power that is not owned, so the standard one gets its
         * "requirement met" and "bought" bits back (it had them before the upgrade; saved with the game) */
        const uint32_t fns[] = { kFnPowerBit2, kFnPowerBit4 }, bits[] = { 2, 4 };
        for (int i = 0; i < 2; i++)
            if (!(power_word(p) & bits[i]))
                call_game(ctx, cheats_game_fn(fns[i]), [&](struct ppu_context* x) { x->gpr[3] = kProgress; x->gpr[4] = p; x->gpr[5] = 1; });
        fprintf(stderr, "[cheats] standard power %u: %02X -> %02X\n", p, w, power_word(p));
    }
    const uint32_t was = slot_power(slot);
    if (was != p) call_game(ctx, cheats_game_fn(kFnSetSlot), [&](struct ppu_context* x) { x->gpr[3] = kProgress; x->gpr[4] = (uint32_t)slot; x->gpr[5] = p; });
    fprintf(stderr, "[cheats] equip: slot %d %d -> %d (%s, %02X)\n", slot, (int)was, (int)slot_power(slot), name, w);
    snprintf(msg, sizeof msg, slot_power(slot) == p ? "Now using %s" : "%s: the game refused it", name);
    ps3_cheats_notice(msg, 3.0);
}
void equip_pending(struct ppu_context* ctx)
{
    for (int k = 0; k < SW_N; k++) {
        const int i = g_equip[k].exchange(-1);
        if (i >= 0 && i < kSwap[k].n) equip(ctx, kSwap[k].slot, kSwap[k].powers[i], kSwap[k].names[i], i == 0);
    }
}

const uint32_t kUgcPowers[] = { 34, 21 };
void unlock_ugc_powers(struct ppu_context* ctx)
{
    int done = 0;
    for (uint32_t p : kUgcPowers) {
        const uint32_t was = vm_read32(kProgress + kGPowers + 4 * p);
        const uint32_t fns[] = { kFnPowerBit1, kFnPowerBit2, kFnPowerBit4 };
        const uint32_t bits[] = { 1, 2, 4 };
        for (int i = 0; i < 3; i++) {
            if (vm_read32(kProgress + kGPowers + 4 * p) & bits[i]) continue;
            call_game(ctx, cheats_game_fn(fns[i]), [&](struct ppu_context* x) { x->gpr[3] = kProgress; x->gpr[4] = p; x->gpr[5] = 1; });
        }
        const uint32_t now = vm_read32(kProgress + kGPowers + 4 * p);
        if ((now & 7) == 7) done++;
        fprintf(stderr, "[cheats] UGC power %u: %02X -> %02X\n", p, was, now);
    }
    if (done != 2) { ps3_cheats_notice("Could not unlock the UGC powers (see the log)", 4.0); return; }
    /* as the game does with an earned upgrade: put them in their slots (Grenade / Rocket switch back) */
    equip(ctx, SLOT_ROCKET, 34, kRockNames[2], false);
    equip(ctx, SLOT_GRENADE, 21, kGrenNames[2], false);
    ps3_cheats_notice("Sticky Rocket and Cluster Grenade unlocked and in use (the Grenade / Rocket rows switch back)", 5.0);
}

/* Which hooks are needed now. Cole's update: always (it tells the engine the game world runs, and applies
 * PS3_CHEATS at the first frame); the others only while a cheat (or a test knob) uses them. */
void hooks_update()
{
    ppu_hook_set(kFnColeUpdate, hook_cole_update);
    ppu_hook_set(kFnSetHealth, g_god ? hook_set_health : nullptr);
    ppu_hook_set(kFnTakeDamage, (g_onehit || s_probe) ? hook_take_damage : nullptr);
    ppu_hook_set(kFnRingMax, s_fix_ring ? hook_ring_max : nullptr);
    ppu_hook_set(kFnRingPush, (s_fix_ring && s_ring_host) ? hook_ring_push : nullptr);
}

/* ---- the menu's cheats --------------------------------------------------------------- */
int apply_god(ps3_cheat* c)    { g_god = c->value != 0.0; if (g_god) g_refill = 1; hooks_update(); return 1; }
int apply_energy(ps3_cheat* c) { g_energy = c->value != 0.0; hooks_update(); return 1; }
int apply_ugc(ps3_cheat*)      { g_unlock_ugc = 1; return 1; }
int apply_skin(ps3_cheat* c)   { g_skin = c->value != 0.0; return 1; }
int apply_bolt(ps3_cheat* c)   { g_equip[SW_BOLT] = (int)c->value; return 1; }
int apply_blast(ps3_cheat* c)  { g_equip[SW_BLAST] = (int)c->value; return 1; }
int apply_gren(ps3_cheat* c)   { g_equip[SW_GRENADE] = (int)c->value; return 1; }
int apply_rock(ps3_cheat* c)   { g_equip[SW_ROCKET] = (int)c->value; return 1; }
int apply_onehit(ps3_cheat* c) { g_onehit = c->value != 0.0; hooks_update(); return 1; }
int apply_jump(ps3_cheat* c)   { g_jump = (int)c->value; return 1; }
int apply_speed(ps3_cheat* c)  { ppu_patch_set(SLOT_NPC_SPEED, (int)c->value); return ppu_patch_lifted(SLOT_NPC_SPEED); }
int apply_noattack(ps3_cheat* c) { ppu_patch_set(SLOT_NO_ATTACK, c->value != 0.0 ? 1 : 0); return ppu_patch_lifted(SLOT_NO_ATTACK); }

const char* const kJump[] = { "Normal", "2x higher", "3x higher", "5x higher", "10x higher" };
const char* const kSpeed[] = { "Normal", "Frozen", "Quarter speed", "Half speed", "Double speed" };

ps3_cheat s_god = { "god", "Invincibility",
    "Cole's health never drops. Switch it off if you get stuck in deep water.", "Cole", PS3_CHEAT_TOGGLE, apply_god };
ps3_cheat s_energy = { "energy", "Infinite blood",
    "Cole's blood never runs low (the meter that drains over time and that his powers spend).", "Cole", PS3_CHEAT_TOGGLE, apply_energy };
ps3_cheat s_ugc = { "ugcpowers", "Unlock the UGC mission powers",
    "Sticky Rockets and Cluster Grenades, which the game gave for playing 5 and 10 user-made missions (their servers "
    "are gone). Saved with your game.", "Cole", PS3_CHEAT_ACTION, apply_ugc, 0, 0, 0, NULL, NULL, 0, "Unlock UGC Powers",
    PS3_CHEAT_SAVES };
ps3_cheat s_skin = { "vampskin", "Unlock the Full Vampire skin",
    "The skin the game gave for playing user-made missions (their servers are gone). Pick it in the game's Options > "
    "Skin (switching reloads your last save). Keep this on while you wear it.", "Cole", PS3_CHEAT_TOGGLE, apply_skin };
/* (the menu shows a cheat's first 200 characters: vk_overlay_menu.inc cheat_brief) */
#define SWAP_HELP(what) "Festival of Blood has no powers menu: an earned upgrade replaces the " what " for good. Pick any " \
    what " this save has earned."
ps3_cheat s_bolt = { "bolt", "Bolt", SWAP_HELP("bolt") " Magnum Bolt: 10 Firstborn.", "Powers", PS3_CHEAT_CHOICE,
    apply_bolt, 0, 0, 0, NULL, kBoltNames, 3, NULL, PS3_CHEAT_NO_REMEMBER | PS3_CHEAT_NO_CASUAL };
ps3_cheat s_blast = { "blast", "Blast", SWAP_HELP("blast") " Punch Blast: 20 stakes.", "Powers", PS3_CHEAT_CHOICE,
    apply_blast, 0, 0, 0, NULL, kBlastNames, 2, NULL, PS3_CHEAT_NO_REMEMBER | PS3_CHEAT_NO_CASUAL };
ps3_cheat s_gren = { "grenade", "Grenade", SWAP_HELP("grenade") " Double Grenade: 60 stakes; Cluster Grenade: the "
    "UGC unlock above.", "Powers", PS3_CHEAT_CHOICE,
    apply_gren, 0, 0, 0, NULL, kGrenNames, 3, NULL, PS3_CHEAT_NO_REMEMBER | PS3_CHEAT_NO_CASUAL };
ps3_cheat s_rock = { "rocket", "Rocket", SWAP_HELP("rocket") " Tripwire Rocket: 80 stakes; Sticky Rocket: the UGC "
    "unlock above.", "Powers", PS3_CHEAT_CHOICE,
    apply_rock, 0, 0, 0, NULL, kRockNames, 3, NULL, PS3_CHEAT_NO_REMEMBER | PS3_CHEAT_NO_CASUAL };
ps3_cheat s_jump = { "jump", "Super jump", "How high Cole jumps.", "Cole", PS3_CHEAT_CHOICE, apply_jump,
    0, 0, 0, NULL, kJump, 5 };
ps3_cheat s_onehit = { "onehit", "One-hit kills",
    "Anyone Cole hurts dies from that hit.", "Enemies", PS3_CHEAT_TOGGLE, apply_onehit };
ps3_cheat s_speed = { "speed", "Enemy speed", "How fast enemies and other people move. Reaches those who start "
    "moving after you change it (people already running keep their pace for a moment).", "Enemies",
    PS3_CHEAT_CHOICE, apply_speed, 0, 0, 0, NULL, kSpeed, 5 };
ps3_cheat s_noattack = { "noattack", "Enemies hold fire",
    "Most enemies never attack (some mission ones still do). Reaches enemies that start an attack after you switch "
    "it on.", "Enemies", PS3_CHEAT_TOGGLE, apply_noattack };

void refresh()
{
    const char* lift = "needs the cheats lift";
    s_god.unavailable    = ppu_hook_exists(kFnSetHealth) && ppu_hook_exists(kFnColeUpdate) ? NULL : lift;
    s_energy.unavailable = ppu_hook_exists(kFnColeUpdate) ? NULL : lift;
    s_ugc.unavailable    = ppu_hook_exists(kFnColeUpdate) ? NULL : lift;
    s_skin.unavailable   = ppu_hook_exists(kFnColeUpdate) ? NULL : lift;
    ps3_cheat* swaps[SW_N] = { &s_bolt, &s_blast, &s_gren, &s_rock };
    for (ps3_cheat* sw : swaps) sw->unavailable = ppu_hook_exists(kFnColeUpdate) ? NULL : lift;
    /* the rows show what the slots hold now (the game, a load or another save may have changed them) */
    if (vm_read32(kPlayerChar)) {
        for (int k = 0; k < SW_N; k++)
            for (int i = 0; i < kSwap[k].n; i++)
                if (slot_power(kSwap[k].slot) == kSwap[k].powers[i]) swaps[k]->value = i;
    }
    /* (2026-12-20 player test) these four changed nothing: One-hit kills' "the source is Cole" test (fixed
     * 2026-12-21: Cole+0x3C0), Super jump's instruction site (replaced: the gravity while rising); the other two
     * below. PS3_CHEATS_UNTESTED is no longer needed. */
    s_onehit.unavailable = ppu_hook_exists(kFnTakeDamage) ? NULL : lift;   /* found again 2026-12-21 */
    s_jump.unavailable   = ppu_hook_exists(kFnColeUpdate) ? NULL : lift;   /* 2026-12-21: the gravity while rising */
    /* 2026-12-21: each is the only instruction of its inFAMOUS 2 code within 128 KB of where the code moved; the
     * speed one is in an initializer (0x001EA0C4: a movement block's speed scales +0x30 / +0x34 = 1.0), so a change
     * reaches what starts moving after it. Offered again for the player to try (Frozen: the people at the test spot
     * stood and crouched where they were, run 20261221-183112 vs -183241; not measured on enemies). */
    s_speed.unavailable  = ppu_patch_lifted(SLOT_NPC_SPEED) ? NULL : lift;
    s_noattack.unavailable = ppu_patch_lifted(SLOT_NO_ATTACK) ? NULL : lift;
}

/* ---- test knobs -------------------------------------------------------------------- */
struct TimedSet { double t; char id[24]; double v; bool done; };
TimedSet s_at[32];
int s_n_at;
double s_t0 = -1.0, s_poll_t;
const char* s_at_wait;

void selftest(struct ppu_context* ctx, uint32_t c)
{
    static ppu_context saved;
    memcpy(&saved, ctx, sizeof saved);
    const float hp0 = rdf(c + kHp), mx = rdf(c + kHpMax);
    const int god_was = g_god;
    auto hit = [&](float d) {
        ctx->gpr[3] = c; ctx->gpr[4] = 0; ctx->gpr[5] = 0; ctx->fpr[1] = d;
        ppu_hook_call(ctx, func_ApplyHealthDelta);
        memcpy(ctx, &saved, sizeof saved);
    };
    ps3_cheat_set(&s_god, 1);
    hit(-0.25f * mx);
    const float hp1 = rdf(c + kHp);
    ps3_cheat_set(&s_god, 0);
    hit(-0.25f * mx);
    const float hp2 = rdf(c + kHp);
    wrf(c + kHp, hp0);
    ps3_cheat_set(&s_god, god_was);
    g_refill = 0;
    fprintf(stderr, "[cheats] selftest: health %g of %g; a hit of %g with Invincibility: %g (%s); without: %g (%s)\n",
            hp0, mx, 0.25f * mx, hp1, hp1 == hp0 ? "PASS" : "FAIL", hp2, hp2 < hp0 ? "PASS" : "FAIL");
}

/* PS3_CHEATS_SCAN=1 (tests): every second, the words of Cole's object [0, 0x3000) and of G [0, 0xA00) that changed
 * since the last second (a word that keeps changing is left out after 4 changes: clocks, positions). */
bool s_scan;
void scan_tick(uint32_t c)
{
    if (!s_scan) return;
    struct Region { const char* name; uint32_t base, len; std::vector<uint32_t> was; std::vector<uint8_t> n; };
    static Region r[2] = { { "cole", 0, 0x3000, {}, {} }, { "G", kProgress, 0xA00, {}, {} } };
    r[0].base = c;
    int lines = 0;
    for (Region& g : r) {
        const uint32_t words = g.len / 4;
        if (g.was.size() != words) { g.was.assign(words, 0); g.n.assign(words, 0); for (uint32_t i = 0; i < words; i++) g.was[i] = vm_read32(g.base + 4 * i); continue; }
        for (uint32_t i = 0; i < words; i++) {
            const uint32_t v = vm_read32(g.base + 4 * i);
            if (v == g.was[i]) continue;
            if (g.n[i] < 255) g.n[i]++;
            if (g.n[i] <= 4 && lines < 40) {
                float fo, fn; memcpy(&fo, &g.was[i], 4); memcpy(&fn, &v, 4);
                fprintf(stderr, "[cheats] scan: %s+0x%04X %08X -> %08X (%g -> %g)\n", g.name, 4 * i, g.was[i], v, fo, fn);
                lines++;
            }
            g.was[i] = v;
        }
    }
}

void skin_dump()
{
    const uint32_t data = vm_read32(kSkinLocked), n = vm_read32(kSkinLocked + 4);
    char line[200]; int k = 0;
    for (uint32_t i = 0; i < n && i < 16 && gptr(data); i++) k += snprintf(line + k, sizeof line - k, " %X", vm_read32(data + 4 * i));
    fprintf(stderr, "[cheats] skins locked: %u:%s\n", n, k ? line : "");
}
void skin_unlock_key(uint32_t key)
{
    const uint32_t data = vm_read32(kSkinLocked), n = vm_read32(kSkinLocked + 4);
    if (!gptr(data) || n > 64) return;
    for (uint32_t i = 0; i < n; i++)
        if (vm_read32(data + 4 * i) == key) {
            for (uint32_t j = i + 1; j < n; j++) vm_write32(data + 4 * (j - 1), vm_read32(data + 4 * j));
            vm_write32(kSkinLocked + 4, n - 1);
            fprintf(stderr, "[cheats] skin key %X removed from the locked list\n", key);
            return;
        }
}

void power_dump()
{
    char line[160]; int n = 0;
    for (uint32_t k = 0; k < 16; k++) n += snprintf(line + n, sizeof line - n, " %d", (int)vm_read32(kProgress + 0x1C0 + 4 * k));
    fprintf(stderr, "[cheats] power slots:%s\n", line);
    for (uint32_t p = 0; p < 96; p++) {
        const uint32_t w = vm_read32(kProgress + kGPowers + 4 * p);
        if (w) fprintf(stderr, "[cheats] power %u: %02X\n", p, w);
    }
}

/* (probing, 2026-12-21) Cole's jump controller A ([A+0x1C] = the character, inFAMOUS 2 notes) and the values that
 * jump in one frame: PS3_CHEATS_JUMPPROBE=1 */
void jump_probe(uint32_t c)
{
    static uint32_t A, offA;
    static float was_c[0xC00], was_a[0x80];
    static int frames, lines;
    if (!A || vm_read32(A + 0x1C) != c) {
        A = 0;
        for (uint32_t o = 0; o < 0x3000 && !A; o += 4) {
            const uint32_t q = vm_read32(c + o);
            if (gptr(q) && q != c && vm_read32(q + 0x1C) == c) { A = q; offA = o; }
        }
        if (A) fprintf(stderr, "[cheats] jumpprobe: A %08X = Cole+%X (+0x118 %d +0x120 %d, char+0x160 %g %g %g)\n", A, offA,
                       (int)vm_read32(A + 0x118), (int)vm_read32(A + 0x120), rdf(c + 0x160), rdf(c + 0x164), rdf(c + 0x168));
        return;
    }
    if (frames++ == 0) { for (int i = 0; i < 0xC00; i++) was_c[i] = rdf(c + 4 * i); for (int i = 0; i < 0x80; i++) was_a[i] = rdf(A + 4 * i); return; }
    { static double tv; const double t = now_s(); const float vz = rdf(c + 0x1588);
      if ((vz > 1.0f || vz < -1.0f) && t - tv > 0.1 && lines < 200) { fprintf(stderr, "[cheats] jumpprobe: vz %g\n", vz); tv = t; lines++; } }
    { static float pv; static int found; const float vz = rdf(c + 0x1588);
      if (pv < 100.0f && vz > 400.0f && found < 2) {   /* take-off: where else is this speed? */
          found++;
          for (uint32_t o = 0; o < 0x3000; o += 4) {
              const uint32_t q = vm_read32(c + o);
              if (!gptr(q) || q < 0x30000000u || q > 0x60000000u) continue;
              for (uint32_t k = 0; k < 0x800; k += 4) {
                  const float f = rdf(q + k);
                  if (fabsf(f - vz) < 0.05f && lines < 200) { fprintf(stderr, "[cheats] jumpprobe: [Cole+%X]+%X = %g (q %08X)\n", o, k, f, q); lines++; }
              }
          }
      }
      pv = vz; }
    static uint32_t js_was = 99;
    const uint32_t js = vm_read32(A + 0x118);
    if (js != js_was && lines < 200) { fprintf(stderr, "[cheats] jumpprobe: jump state %u fall %u\n", js, vm_read32(A + 0x120)); js_was = js; lines++; }
    for (int i = 0; i < 0x80; i++) {
        const float v = rdf(A + 4 * i);
        if (v == v && was_a[i] == was_a[i] && fabsf(v - was_a[i]) > 50.0f && fabsf(v) < 1e5f && lines < 200) {
            fprintf(stderr, "[cheats] jumpprobe: A+%X %g -> %g\n", 4 * i, was_a[i], v); lines++; }
        was_a[i] = v;
    }
    for (int i = 0; i < 0xC00; i++) {
        const float v = rdf(c + 4 * i);
        if (v == v && was_c[i] == was_c[i] && fabsf(v - was_c[i]) > 200.0f && fabsf(v) < 1e5f && fabsf(was_c[i]) < 50.0f && lines < 200) {
            fprintf(stderr, "[cheats] jumpprobe: Cole+%X %g -> %g\n", 4 * i, was_c[i], v); lines++; }
        was_c[i] = v;
    }
}

void probe_tick(uint32_t c)
{
    static double last, last_e;
    static float e_was = -1.0f;
    const double t = now_s();
    const float e = rdf(c + kEnergy);
    if (e != e_was && t - last_e >= 0.25) {
        fprintf(stderr, "[cheats] probe: energy %g/%g\n", e, rdf(c + kEnergyMax));
        e_was = e; last_e = t;
    }
    npc_speed_tick();
    if (t - last < 1.0) return;
    last = t;
    fprintf(stderr, "[cheats] probe: Cole %08X health %g/%g energy %g/%g charges %d/%d meter %g/%g ticks %lld blocked %d boosted %d\n",
            c, rdf(c + kHp), rdf(c + kHpMax), rdf(c + kEnergy), rdf(c + kEnergyMax),
            (int)vm_read32(kProgress + kGCharges), (int)vm_read32(c + kChargesMax), rdf(kProgress + kGMeter),
            rdf(kProgress + kGMeterMax), s_ticks.load(), s_blocked.load(), s_boosted.load());
    scan_tick(c);
}

void timeline_poll(struct ppu_context* ctx, uint32_t c)
{
    const double t = now_s();
    if (s_t0 < 0.0) {
        if (t - s_poll_t < 0.2) return;
        s_poll_t = t;
#ifdef _WIN32
        if (s_at_wait && GetFileAttributesA(s_at_wait) == INVALID_FILE_ATTRIBUTES) return;
#endif
        s_t0 = t;
        fprintf(stderr, "[cheats] timeline starts\n");
    }
    bool left = false;
    for (int i = 0; i < s_n_at; i++) {
        TimedSet& e = s_at[i];
        if (e.done) continue;
        if (t - s_t0 < e.t) { left = true; continue; }
        e.done = true;
        fprintf(stderr, "[cheats] t=%.1f: %s=%g\n", t - s_t0, e.id, e.v);
        if (!strcmp(e.id, "selftest")) selftest(ctx, c);
        else if (!strcmp(e.id, "hurt")) {      /* a hit of v x max health through the game's ApplyHealthDelta */
            const float mx = rdf(c + kHpMax), hp0 = rdf(c + kHp);
            call_game(ctx, func_ApplyHealthDelta, [&](struct ppu_context* x) {
                x->gpr[3] = c; x->gpr[4] = 0; x->gpr[5] = 0; x->fpr[1] = -(double)(float)(e.v * mx); });
            fprintf(stderr, "[cheats] hurt: health %g -> %g of %g\n", hp0, rdf(c + kHp), mx);
        }
        else if (!strcmp(e.id, "powerdump")) { power_dump(); skin_dump(); }
        else if (!strcmp(e.id, "earn")) {      /* power v as the game's stake counter earns it (36: Tripwire Rockets, 80 stakes) */
            const uint32_t p = (uint32_t)e.v & 127u, was = power_word(p);
            for (uint32_t fn : { kFnPowerBit2, kFnPowerBit4 })
                call_game(ctx, cheats_game_fn(fn), [&](struct ppu_context* x) { x->gpr[3] = kProgress; x->gpr[4] = p; x->gpr[5] = 1; });
            fprintf(stderr, "[cheats] earn: power %u %02X -> %02X\n", p, was, power_word(p));
            if (p == 36) equip(ctx, SLOT_ROCKET, 36, "Tripwire Rocket", false);
        }
        else if (!strcmp(e.id, "skinkey")) { skin_unlock_key((uint32_t)e.v); skin_dump(); }
        else if (!strcmp(e.id, "drain")) {     /* blood as if spent (tests the refill), through the game's setter */
            call_game(ctx, cheats_game_fn(kFnSetMeter), [&](struct ppu_context* x) { x->gpr[3] = kProgress; x->fpr[1] = e.v; });
            fprintf(stderr, "[cheats] drain: blood set to %g of %g\n", rdf(kProgress + kGMeter), rdf(kProgress + kGMeterMax));
        }
        else if (ps3_cheat* ch = ps3_cheat_find(e.id)) { refresh(); ps3_cheat_set(ch, e.v); }
    }
    if (!left) { s_timeline = false; hooks_update(); }
}

/* ---- [discord] what the player's Discord profile says (engine include/ps3emu/ps3_discord.h) ------------
 * The profile's "Playing ..." line is the Discord application's own name, so this needs an application named for
 * Festival of Blood: PS3_DISCORD_APP_ID=<its ID> (discord.com/developers). No ID = no presence. Its picture:
 * PS3_DISCORD_IMAGE (an art asset key of that application, or an https URL), none by default. The lines: where
 * Cole is (the open world while the free camera runs, else a cutscene or a menu). */
extern "C" double fob_mouse_free_read_age(void);   /* libs/game/fob_mouse.c: seconds since the free camera ran, -1 never */
char s_discord_image[256];
const ps3_discord_config kDiscord = { "", "", "inFAMOUS: Festival of Blood", "", "", "" };

int discord_status(ps3_discord_status* st)
{
    const double age = fob_mouse_free_read_age();
    snprintf(st->details, sizeof st->details, "%s", age >= 0.0 && age < 3.0 ? "Exploring New Marais" : "In a cutscene or menu");
    snprintf(st->state, sizeof st->state, "Pyre Night");
    return 1;
}

void discord_configure_fob()
{
    ps3_discord_config c = kDiscord;
    if (const char* e = getenv("PS3_DISCORD_IMAGE")) { snprintf(s_discord_image, sizeof s_discord_image, "%s", e); c.large_image = s_discord_image; }
    ps3_discord_configure(&c);
}

/* ==== Detail distance (PS3RECOMP_DETAIL_DISTANCE) and Crowd density (PS3_CROWD_DENSITY): the menu's Graphics rows ====
 * (2026-12-21) Ported from inFAMOUS 2's cheats.cpp ("Detail distance", "Crowd density"; its notes say how the game
 * works and why each part is there). Festival of Blood's addresses, found by the same code (EBOOT PPU-4f5ef92b):
 *   LOD factor   0x004ADBB0 [inFAMOUS 2 0x0047D8EC] (r3 = camera C): C+0x2B0 = 1.0, the field-of-view rule (fov > 1.1:
 *                0.9 / fov; < 0.5: 0.9 / fov - 0.72, when byte [0x00A26690] != 0 and 0x002BFEA0([0x00ACE030]) == 0),
 *                x every LOD_ADJUST node's +0x14 (list [0x00B821E0]), x 0x000F617C(...), x the quality table
 *                0x00A22F74 [20 x [0x00ABCE50 + 0x6D0]]. Its only caller is the camera's update 0x004B0584 (0x004B07B8),
 *                once a frame. inFAMOUS 2 hooked the camera's update (its [fov] hook); here the LOD function is hooked.
 *   RSX ring     quality block 0x00ABCE50 [0x00A6E1F0] (+0x4EC60): ring halves [0x00ABCE70] / [0x00ABCE74], cursor
 *                0x00ABCE84 (the governor; checked at run time, no governor of the ring if the layout is not that).
 *   Peds         spawn update 0x002FAA84 [0x002E3D98] (r3 = the pedestrian manager; list +0x180 / +0x184, 48-byte
 *                entries, +0x20 the walker, +0x10 skip; +0x1A44 / +0x1A48 as in inFAMOUS 2); the parked cars'
 *                update 0x002FD4A8 [0x002E6484] (the only reader of the 19000 radius, 0x009F4070) fixed the shift.
 * Detail distance: after the game's computation C+0x2B0 *= k (Low 0.7, Normal 1.0, High 1.5, Ultra 2.5, or the
 * slider's number 0.25..2.5), with inFAMOUS 2's governor (the RSX command ring and the walkers' room: the part above
 * 1.0 shrinks while they run short) and its sun-shadow cap (PS3_LOD_SHADOW_CAP: the shadow views keep 1.0).
 * The field of view fix: with the menu's field of view above 100% and a gameplay camera (ps3_title_view), the
 * LOD function reads the game's own fov (C+0x29C unwidened for that call), so a wider view does not shorten
 * the LOD distances (inFAMOUS 2: from ~122% on; PS3_LOD_FOV_FIX=0 off).
 * Crowd density: a share of the street's measured walker count is served (inFAMOUS 2's hook_ped_spawn as it is).
 * NOT yet run in Festival of Blood: the player tests them (2026-12-21). PS3_LOD_LOG=1 / PS3_CROWD_LOG=1: log lines. */
} // namespace
extern "C" double fob_fov_k(void);              /* libs/game/fob_fov.c: the field of view's tan factor (1 = 100%) */
extern "C" unsigned long long ps3_ms_now(void); /* libs/video/cellGcmSys.c */
extern "C" { extern volatile uint32_t g_wws_cull_room[2]; extern volatile uint32_t g_wws_lod_shadow_div; }   /* libs/spurs/wws_njob.c */
namespace {
constexpr uint32_t kFnLodFactor = 0x004ADBB0, kCamFov = 0x29C, kCamLod = 0x2B0;
constexpr uint32_t kRsxRingCursor = 0x00ABCE84, kRsxRingBaseA = 0x00ABCE70, kRsxRingBaseB = 0x00ABCE74;
constexpr float kLodMin = 0.25f, kLodMax = 2.5f;
/* (2026-12-21, the player: High / Ultra "work for a moment, then go back to low detail") Festival of Blood fills more
 * of the ring than inFAMOUS 2: 64% of a 5 MB half a frame at Normal at the test spot (inFAMOUS 2 ~40%), so
 * inFAMOUS 2's mark (75%, back below 55%) held the setting at ~x1.2 and kept shrinking it (governor 0.13 at Ultra,
 * runs 20261221-195913 / -200023). Draws are lost only past 100% (job 204's clamp): the mark is 92% here and the
 * setting grows back below 82%. */
constexpr double kGovRingHi = 0.92, kGovRingLo = 0.89;
constexpr uint32_t kGovListLo = 64u * 1024u, kGovListOk = 120u * 1024u, kGovHdrLo = 10u * 512u, kGovHdrOk = 20u * 512u;
struct LodName { const char* key; const char* shown; float k; };
const LodName kLodNames[] = { { "low", "Low", 0.7f }, { "normal", "Normal", 1.0f }, { "high", "High", 1.5f }, { "ultra", "Ultra", 2.5f } };
std::atomic<float> s_lod_k{1.0f};
std::atomic<bool> s_lod_read{false};
std::atomic<bool> s_lod_crowd_read{false};   /* lod_crowd_first ran: the EBOOT's code checked */
bool s_lod_ok;                         /* the hook slot is there and the EBOOT is the one this was made for */
bool s_lod_fovfix = true, s_lod_log, s_lod_gov = true;
std::atomic<bool> s_lod_shcap{true};
std::atomic<bool> s_ring_want{false};
std::atomic<uint32_t> s_ring_use[2];
float s_gov = 1.0f;
double s_gov_t, s_gov_said, s_gov_down, s_lod_log_t;
uint32_t s_gov_room[2][2] = { { 0xFFFFFFFFu, 0xFFFFFFFFu }, { 0xFFFFFFFFu, 0xFFFFFFFFu } };

void lod_shadow_div(float d)
{
    const float v = s_lod_shcap.load(std::memory_order_relaxed) && d > 1.0f ? d : 0.0f;
    uint32_t u; memcpy(&u, &v, 4);
    if (__atomic_load_n(&g_wws_lod_shadow_div, __ATOMIC_RELAXED) != u) __atomic_store_n(&g_wws_lod_shadow_div, u, __ATOMIC_RELEASE);
}
int lod_shcap_apply(const char* v)
{
    const bool on = !(v && v[0] == '0');
    if (s_lod_shcap.exchange(on) != on)
        fprintf(stderr, "[lod] sun-shadow cap %s (PS3_LOD_SHADOW_CAP)\n", on ? "on: shadows keep Normal's LOD distances" : "off: shadows widen with Detail distance");
    if (!on) lod_shadow_div(0.0f);
    return 1;
}
bool lod_ring_layout(uint32_t* a, uint32_t* b, uint32_t* size)
{
    *a = vm_read32(kRsxRingBaseA); *b = vm_read32(kRsxRingBaseB);
    if (!(*a >= 0x40000000u && *b > *a && *b < 0x50000000u)) return false;
    *size = *b - *a;
    return *size >= 0x100000u && *size <= 0x4000000u;
}
void lod_ring_sampler()
{
    int n = 0;
    for (;;) {
        if (!s_ring_want.load(std::memory_order_relaxed)) { std::this_thread::sleep_for(std::chrono::milliseconds(100)); continue; }
        uint32_t a, b, size;
        if (lod_ring_layout(&a, &b, &size)) {
            const uint32_t c = vm_read32(kRsxRingCursor);
            const uint32_t use = c >= b ? c - b : c >= a ? c - a : 0u;
            if (use <= size + 0x100000u && use > s_ring_use[0].load(std::memory_order_relaxed)) s_ring_use[0].store(use, std::memory_order_relaxed);
        }
        if (++n >= 100) { n = 0; s_ring_use[1].store(s_ring_use[0].exchange(0u, std::memory_order_relaxed), std::memory_order_relaxed); }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}
float lod_governor(float m, double t)
{
    static bool started;
    const bool on = m > 1.0f && s_lod_gov;
    const bool want = on || s_lod_log;
    s_ring_want.store(want, std::memory_order_relaxed);
    if (want && !started) { started = true; std::thread(lod_ring_sampler).detach(); }
    if (!want) { s_gov = 1.0f; return m; }
    if (t - s_gov_t >= 0.010) {
        s_gov_t = t;
        uint32_t a, b, size;
        const uint32_t u0 = s_ring_use[0].load(std::memory_order_relaxed), u1 = s_ring_use[1].load(std::memory_order_relaxed);
        const double ring = lod_ring_layout(&a, &b, &size) ? (double)(u0 > u1 ? u0 : u1) / (double)size : 0.0;
        for (int i = 0; i < 2; i++) {
            s_gov_room[1][i] = s_gov_room[0][i];
            s_gov_room[0][i] = __atomic_exchange_n(&g_wws_cull_room[i], 0xFFFFFFFFu, __ATOMIC_RELAXED);
        }
        const uint32_t hdr = s_gov_room[0][0] < s_gov_room[1][0] ? s_gov_room[0][0] : s_gov_room[1][0];
        const uint32_t lst = s_gov_room[0][1] < s_gov_room[1][1] ? s_gov_room[0][1] : s_gov_room[1][1];
        if (!on) s_gov = 1.0f;
        else if (ring > kGovRingHi || lst < kGovListLo || hdr < kGovHdrLo) {
            if (t - s_gov_down >= 0.25) {
                s_gov_down = t;
                double f = ring > kGovRingHi ? 0.87 * kGovRingHi / ring : 0.7;
                if (lst < kGovListLo || hdr < kGovHdrLo) f = f < 0.7 ? f : 0.7;
                s_gov *= (float)(f < 0.5 ? 0.5 : f > 0.9 ? 0.9 : f);
                if (t - s_gov_said >= 5.0) {
                    s_gov_said = t;
                    fprintf(stderr, "[lod] Detail distance held back to x%.2f of x%.2f: RSX command ring %.0f%% full, walker lists %u B and "
                            "headers %u B of room left\n", (double)(1.0f + (m - 1.0f) * s_gov), (double)m, ring * 100.0,
                            lst == 0xFFFFFFFFu ? 0u : lst, hdr == 0xFFFFFFFFu ? 0u : hdr);
                }
            }
        } else if (s_gov < 1.0f && ring < kGovRingHi * kGovRingLo && lst > kGovListOk && hdr > kGovHdrOk) {
            s_gov += 0.002f;
            if (s_gov >= 1.0f) { s_gov = 1.0f; fprintf(stderr, "[lod] Detail distance back at x%.2f\n", (double)m); }
        }
    }
    return on ? 1.0f + (m - 1.0f) * s_gov : m;
}
/* The LOD function (r3 = the camera): the game's factor, then x the setting. */
void hook_lod_factor(struct ppu_context* ctx, ppu_hook_body body)
{
    const uint32_t cam = (uint32_t)ctx->gpr[3];
    if (!gptr(cam)) { ppu_hook_call(ctx, body); return; }
    /* the field of view fix: the game's rule reads the game's own fov (gameplay cameras only are widened) */
    const double fk = fob_fov_k();
    uint32_t saved = 0, temp = 0;
    if (s_lod_fovfix && fk > 1.0 && ps3_title_view_gameplay(ps3_ms_now()) == 1) {
        saved = vm_read32(cam + kCamFov);
        float f; memcpy(&f, &saved, 4);
        if (f > 0.01f && f < 3.0f) {
            const float g = (float)(2.0 * atan(tan(f * 0.5) / fk));
            memcpy(&temp, &g, 4);
            vm_write32(cam + kCamFov, temp);
        } else saved = 0;
    }
    ppu_hook_call(ctx, body);
    if (saved && vm_read32(cam + kCamFov) == temp) vm_write32(cam + kCamFov, saved);
    const float k = s_lod_k.load(std::memory_order_relaxed);
    if (k == 1.0f && !s_lod_log && !s_ring_want.load(std::memory_order_relaxed)) { lod_shadow_div(0.0f); return; }
    const double t = now_s();
    const float m = lod_governor(k, t);
    lod_shadow_div(m);
    const float game = rdf(cam + kCamLod);
    if (m != 1.0f && game > 0.0f && game < 1.0e6f) wrf(cam + kCamLod, game * m);
    if (s_lod_log && t - s_lod_log_t >= 1.0) {
        s_lod_log_t = t;
        uint32_t a = 0, b = 0, size = 0;
        const bool lay = lod_ring_layout(&a, &b, &size);
        const uint32_t u0 = s_ring_use[0].load(std::memory_order_relaxed), u1 = s_ring_use[1].load(std::memory_order_relaxed);
        fprintf(stderr, "[lod] setting x%.2f, governor %.2f, camera %08X factor %.4f -> %.4f (fov fix %s, k_fov %.3f); RSX ring %u of %u B "
                "a frame (layout %s); walker room: headers %u B, lists %u B\n", (double)k, (double)s_gov, cam, (double)game,
                (double)rdf(cam + kCamLod), saved ? "on" : "-", fk, u0 > u1 ? u0 : u1, size, lay ? "ok" : "UNKNOWN",
                s_gov_room[0][0], s_gov_room[0][1]);
    }
}
/* The LOD hook: only when something is to be done (at 1.0 and a field of view at 100% or less, the game's own). The
 * field of view is the menu's own setting (fob_fov.c), so a change there is picked up once a second (cole update). */
void lod_hook_update()
{
    if (!s_lod_ok || !s_lod_crowd_read.load()) return;
    const bool want = s_lod_k.load() != 1.0f || s_lod_log || (s_lod_fovfix && fob_fov_k() > 1.0);
    static int was = -1;
    if (was != (int)want) { was = want; ppu_hook_set(kFnLodFactor, want ? hook_lod_factor : nullptr); }
}
void lod_set(const char* v, const char* how)
{
    float k = 1.0f;
    const char* shown = nullptr;
    if (v && *v) {
        for (const LodName& n : kLodNames) if (!strcmp(v, n.key)) { k = n.k; shown = n.shown; }
        if (!shown) { k = (float)atof(v); if (!(k > 0.0f)) k = 1.0f; }
    }
    if (k < kLodMin) k = kLodMin;
    if (k > kLodMax) k = kLodMax;
    if (!shown) for (const LodName& n : kLodNames) if (k == n.k) shown = n.shown;
    const float was = s_lod_k.exchange(k);
    if (k <= 1.0f) lod_shadow_div(0.0f);
    const bool first = !s_lod_read.exchange(true);
    if (first || was != k)
        fprintf(stderr, "[lod] Detail distance %s: %s (x%.2f of the game's LOD distances)%s\n", how, shown ? shown : "custom",
                (double)k, (s_lod_ok || !s_lod_crowd_read.load()) ? "" : "; NOT applied: no LOD hook in this build");
    lod_hook_update();
}
int lod_apply(const char* v) { lod_set(v, "set"); return (s_lod_ok || !s_lod_crowd_read.load()) ? 1 : 0; }

/* ---- Crowd density ---- */
constexpr uint32_t kFnPedSpawn = 0x002FAA84, kPedList = 0x180, kPedListN = 0x184, kPedEntry = 48;
std::atomic<int> s_crowd_pct{100};
bool s_crowd_ok, s_crowd_log;
double s_crowd_said;
int32_t s_ped_ref;
double s_ped_ref_t;
int32_t crowd_scale(int32_t cap, int pct)
{
    if (cap <= 0 || pct <= 0) return cap <= 0 ? cap : 0;
    const int32_t s = (int32_t)(((int64_t)cap * pct + 50) / 100);
    return s < 1 ? 1 : s;
}
void hook_ped_spawn(struct ppu_context* ctx, ppu_hook_body body)
{
    const uint32_t a = (uint32_t)ctx->gpr[3];
    const int pct = s_crowd_pct.load(std::memory_order_relaxed);
    const uint32_t arr = gptr(a) ? vm_read32(a + kPedList) : 0u;
    const int32_t n = gptr(arr) ? (int32_t)vm_read32(a + kPedListN) : 0;
    if (n <= 0 || n > 128) { ppu_hook_call(ctx, body); return; }
    int32_t live = 0, req = 0;
    for (int32_t i = 0; i < n; i++) {
        const uint32_t e = arr + (uint32_t)i * kPedEntry;
        if (vm_read32(e + 0x20)) live++;
        else if (!vm_read32(e + 0x10)) req++;
    }
    const double t = now_s();
    if (live + req >= s_ped_ref || t - s_ped_ref_t > 20.0) { s_ped_ref = live + req; s_ped_ref_t = t; }
    const int32_t target = pct >= 100 ? s_ped_ref : crowd_scale(s_ped_ref, pct);
    int32_t serve = target - live, held = 0;
    if (pct < 100) {
        for (int32_t i = n - 1; i >= 0; i--) {
            const uint32_t e = arr + (uint32_t)i * kPedEntry;
            if (vm_read32(e + 0x20) || vm_read32(e + 0x10)) continue;
            if (serve > 0) { serve--; continue; }
            vm_write32(e + 0x10, 1u);
            held++;
        }
    }
    ppu_hook_call(ctx, body);
    if (s_crowd_log && t - s_crowd_said >= 2.0) {
        s_crowd_said = t;
        fprintf(stderr, "[crowd] walkers %08X (%d%%): live %d, requests %d, street %d -> %d, held back %d\n", a, pct, live, req,
                s_ped_ref, target, held);
    }
}
void crowd_hook_update()
{
    if (s_crowd_ok && s_lod_crowd_read.load())
        ppu_hook_set(kFnPedSpawn, (s_crowd_pct.load() < 100 || s_crowd_log) ? hook_ped_spawn : nullptr);
}
int crowd_pct_of(const char* v)
{
    int p = v && *v ? atoi(v) : 100;
    return p < 0 ? 0 : p > 100 ? 100 : p;
}
void crowd_set(const char* v, const char* how)
{
    const int p = crowd_pct_of(v);
    const int was = s_crowd_pct.exchange(p);
    if (was != p || p < 100)
        fprintf(stderr, "[crowd] Crowd density %s: %d%%%s\n", how, p, (s_crowd_ok || !s_lod_crowd_read.load()) ? "" : "; NOT applied: no pedestrian hook in this build");
    crowd_hook_update();
}
std::atomic<bool> s_crowd_read{false};
int crowd_apply(const char* v) { s_crowd_read.store(true); crowd_set(v, "set"); return (s_crowd_ok || !s_lod_crowd_read.load()) ? 1 : 0; }

/* At start-up (the constructor below): the hook slots and the switches; the appliers are registered then (the menu
 * asks for them when it is built). */
void lod_crowd_install()
{
    s_lod_log = getenv("PS3_LOD_LOG") && getenv("PS3_LOD_LOG")[0] == '1';
    s_crowd_log = getenv("PS3_CROWD_LOG") && getenv("PS3_CROWD_LOG")[0] == '1';
    if (const char* e = getenv("PS3_LOD_FOV_FIX")) s_lod_fovfix = e[0] != '0';
    if (const char* e = getenv("PS3_LOD_GOVERNOR")) s_lod_gov = e[0] != '0';
    /* (2026-12-21) registered always: at static initialisation the lifted chunks have not registered their hook slots
     * yet (ppu_loader.cpp: they do when the engine binds the game module), so ppu_hook_exists is 0 here for every slot
     * (the player's report: both rows "Not in this build"). The slots and the code are checked at the first frame. */
    ps3_setting_register("PS3RECOMP_DETAIL_DISTANCE", lod_apply);
    ps3_setting_register("PS3_LOD_SHADOW_CAP", lod_shcap_apply);
    ps3_setting_register("PS3_CROWD_DENSITY", crowd_apply);
}
/* Once the game runs (Cole's first update: the EBOOT is in memory and settings.ini's values are exported): the
 * EBOOT this was made for (the functions' first words), then the settings' values, unless the menu set them. */
void lod_crowd_first()
{
    if (s_lod_crowd_read.load(std::memory_order_relaxed)) {
        static double t_fov;
        const double t = now_s();
        if (t - t_fov >= 1.0) { t_fov = t; lod_hook_update(); }
        return;
    }
    s_lod_crowd_read.store(true);
    /* LOD function: stdu r1,-0x90(r1) ... stfs f31,0x2B0(r3) at +0x28; spawn update: li r0,384; stdu r1,-0x2A0(r1) */
    const bool lod_code = vm_read32(kFnLodFactor) == 0xF821FF71u && vm_read32(kFnLodFactor + 0x28) == 0xD3E302B0u;
    const bool crowd_code = vm_read32(kFnPedSpawn) == 0x38000180u && vm_read32(kFnPedSpawn + 4) == 0xF821FD61u;
    s_lod_ok = ppu_hook_exists(kFnLodFactor) != 0;
    s_crowd_ok = ppu_hook_exists(kFnPedSpawn) != 0;
    if (!lod_code || !crowd_code || !s_lod_ok || !s_crowd_ok)
        fprintf(stderr, "[lod] Detail distance: hook slot %d, code %d; Crowd density: hook slot %d, code %d (fob/hooks.txt 0x%08X / 0x%08X)\n",
                s_lod_ok ? 1 : 0, lod_code ? 1 : 0, s_crowd_ok ? 1 : 0, crowd_code ? 1 : 0, kFnLodFactor, kFnPedSpawn);
    if (!lod_code && s_lod_ok) { s_lod_ok = false; ppu_hook_set(kFnLodFactor, nullptr); }
    if (!crowd_code && s_crowd_ok) { s_crowd_ok = false; ppu_hook_set(kFnPedSpawn, nullptr); }
    if (!s_lod_read.load()) lod_set(getenv("PS3RECOMP_DETAIL_DISTANCE"), "at start");   /* (also sets the hook) */
    else lod_hook_update();                                                              /* the menu was first */
    if (const char* e = getenv("PS3_LOD_SHADOW_CAP")) lod_shcap_apply(e);
    if (!s_crowd_read.load()) crowd_set(getenv("PS3_CROWD_DENSITY"), "at start");
    else crowd_hook_update();
}

struct Init {
    Init()
    {
        /* (2026-12-21) One-hit kills, Enemy speed and Enemies hold fire are not offered: the player found none of them
         * working in Festival of Blood (their code stays, for later). */
        ps3_cheat* all[] = { &s_god, &s_energy, &s_ugc, &s_skin, &s_bolt, &s_blast, &s_gren, &s_rock, &s_jump };
        (void)s_onehit; (void)s_speed; (void)s_noattack;
        for (ps3_cheat* c : all) ps3_cheat_register(c);
        ps3_cheats_set_refresh(refresh);
        lod_crowd_install();   /* [lod] [crowd] the menu's Detail distance and Crowd density */
        discord_configure_fob();
        ps3_discord_set_status_fn(discord_status);
        s_onehit_any = getenv("PS3_CHEATS_ONEHIT_ANY") && atoi(getenv("PS3_CHEATS_ONEHIT_ANY")) != 0;
        s_probe = getenv("PS3_CHEATS_PROBE") && atoi(getenv("PS3_CHEATS_PROBE")) != 0;
        s_scan = getenv("PS3_CHEATS_SCAN") && atoi(getenv("PS3_CHEATS_SCAN")) != 0;
        if (s_scan) s_probe = true;
        if (const char* at = getenv("PS3_CHEATS_AT")) {
            static char buf[512];
            snprintf(buf, sizeof buf, "%s", at);
            for (char* tok = strtok(buf, ","); tok && s_n_at < 32; tok = strtok(nullptr, ",")) {
                char* colon = strchr(tok, ':');
                char* eq = colon ? strchr(colon, '=') : nullptr;
                if (!eq) continue;
                *colon = 0; *eq = 0;
                TimedSet& a = s_at[s_n_at++];
                a.t = atof(tok);
                snprintf(a.id, sizeof a.id, "%s", colon + 1);
                a.v = atof(eq + 1);
            }
            s_at_wait = getenv("PS3_CHEATS_AT_WAIT");
            s_timeline = s_n_at > 0;
        }
        if (const char* e = getenv("PS3_FIX_RING_LAP")) { s_fix_ring = e[0] != '0'; s_fix_ring_force = !strcmp(e, "force"); }
        if (const char* e = getenv("PS3_PAD_RING_HOST")) s_ring_host = e[0] != '0';
        if (!getenv("PS3_CHEATS")) s_env_done = true;
        hooks_update();
        if (s_probe || s_timeline || !s_env_done)
            fprintf(stderr, "[cheats] test knobs: probe %d, timeline %d entries, PS3_CHEATS %s\n",
                    s_probe ? 1 : 0, s_n_at, s_env_done ? "-" : getenv("PS3_CHEATS"));
    }
};
Init s_init;

} // namespace
