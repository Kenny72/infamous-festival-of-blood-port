/* ---- [autopreset] the Quality preset picked by a short measurement ----
 *
 * Included by vk_overlay.cpp after vk_overlay_menu.inc (it uses the preset's own setter, quality_preset_set).
 * vk_overlay_autopreset_tick runs once per present on the RSX thread, between frames (rsx_vulkan_backend_present), where
 * the settings' appliers expect to run.
 *
 * When: the first session of a new install, and only with every setting at its default. tools/play_fob.ps1 decides that
 * before the game starts (Test-AutoPreset) and writes the answer into the settings file:
 *     PS3_AUTO_PRESET=run    measure in the next real play
 *     PS3_AUTO_PRESET=done   never (the test was done, a setting was changed, or it is not a new install)
 * No line, 0 or anything else: nothing here runs. F2 > Quality > "Match this PC" starts it by hand.
 *
 * What it measures, for AP_WINDOW_S of play (the player's camera, menu closed, shaders built): the median frame time, and
 * the median and 90th percentile of the graphics card's working time (vk_gpumeter.inc). It then tries at most
 * AP_MAX_TRIES levels, one step at a time, and keeps the last one that held the target. Nothing is computed from
 * assumed costs: each level is measured before it is kept. One message at the end names what was picked.
 *
 * The card's time is an upper limit: a card that has little to do lowers its clocks and looks slower than it is. So a
 * high reading at a held frame rate never makes the picture worse; it only stops the search for a better one.
 *
 * Ultra is never picked (1440p + MSAA, and MSAA needs a restart).
 *
 * A PC held back by its processor keeps the picture and gets the two settings that help it (Crowd density, Detail
 * distance): a lower resolution would cost sharpness and give nothing.
 *
 * It also decides who draws the city (PS3_PC_CITY, ap_city): the graphics card when it has room to spare or waits for the
 * processor, else the game's own path. That costs the card about 3% of its time (measured on the RX 580), so it is off
 * for a card that is the limit, that did not hold more than the standard settings, that has little memory, that cannot
 * do it the fast way, or whose time is not known. Turned on in a session that started without it, it counts from the
 * next start.
 *
 * The limits below were measured on an RX 580 (2026-12-27, share of a 60 fps frame): standard settings 50% on the rooftops,
 * 70-73% in the busiest streets; Medium there 73%, High 79%. So High costs little more than the standard settings, and a
 * tried level that measures under AP_KEEP still has room for a busier street. 1080p from 720p is
 * another matter: half as much work again (8.2 -> 12.1 ms). */

extern "C" void  vk_gm_want(int on);          /* vk_gpumeter.inc */
extern "C" float vk_gm_last_ms(void);
extern "C" int   rsx_vk_pipes_busy(void);     /* rsx_vulkan_backend.c: shaders are being built */
extern "C" unsigned long long ps3_ms_now(void);
extern "C" int   vk_city_card_ok(void);       /* vk_city_bl.inc: this card can draw the city the fast way */

enum { AP_IDLE = 0, AP_WAIT, AP_MEASURE, AP_SETTLE, AP_OFF };
enum { AP_START = -1 };                       /* what the game started with: the defaults, or a small card's settings */
enum { AP_N = 1024, AP_MIN_FRAMES = 150, AP_MAX_TRIES = 2 };
static const double AP_STEADY_S = 6.0;        /* of play without a break before measuring */
static const double AP_WINDOW_S = 8.0;
static const double AP_SETTLE_S = 4.0;        /* after a change: targets rebuilt, new shaders */
static const double AP_SAY_S = 12.0;          /* the message at the end */
static const float  AP_LATE = 1.08f;          /* median frame time over the target's: the target is missed */
static const float  AP_ROOM = 0.75f;          /* card time / target's frame time: room to try a better level */
static const float  AP_ROOM_720 = 0.50f;      /* ... for a card that started below 1080p */
static const float  AP_KEEP = 0.85f;          /* a tried level over this is not kept */
static const float  AP_FULL = 0.80f;          /* late, and the card works this much of the real frame time: it is the limit */

/* The variables the presets set (kPreset's rows) and the city's, and what each module uses without one. */
static const struct { const char* var; const char* unset; } kApVar[] = {
    { "PS3RECOMP_RENDER_SCALE", "1" },  { "PS3RECOMP_UPSCALER", "off" }, { "PS3RECOMP_AA", "smaa" },
    { "PS3RECOMP_MSAA", "off" },        { "PS3RECOMP_ANISO", "16" },     { "PS3RECOMP_DETAIL_DISTANCE", "1.00" },
    { "PS3RECOMP_SHADOW_LOD", "1" },    { "PS3_CROWD_DENSITY", "100" },  { "PS3RECOMP_SHADOW_RES", "2" },
    { "PS3RECOMP_SSAO", "0" },          { "PS3RECOMP_FX_RES", "1" },     { "PS3_PC_CITY", "0" },
};
enum { AP_VARS = (int)(sizeof kApVar / sizeof kApVar[0]) };

static struct {
    int    st, tries, level, good, by_hand;   /* level: running now; good: the last that held (AP_START, QP_*) */
    double t0, last;
    int    n, ng;
    float  ft[AP_N], gt[AP_N];
    char   start[AP_VARS][24], now[AP_VARS][24];   /* the values at the start, and as the test left them */
    char   preset[16];                        /* PS3_QUALITY_PRESET at the start */
} s_ap;

static const char* ap_get(int i) { const char* e = getenv(kApVar[i].var); return e && *e ? e : kApVar[i].unset; }
static void ap_note(char (*to)[24]) { for (int i = 0; i < AP_VARS; i++) snprintf(to[i], 24, "%s", ap_get(i)); }
/* the player changed one of them in F2 while the test was waiting or measuring: theirs wins */
static bool ap_touched(void)
{
    for (int i = 0; i < AP_VARS; i++) if (strcmp(s_ap.now[i], ap_get(i))) return true;
    return false;
}

static void ap_finish(const char* why)
{
    vk_gm_want(0);
    s_ap.st = AP_OFF;
    ps3_setting_apply("PS3_AUTO_PRESET", "done");
    extra_set("PS3_AUTO_PRESET", "done");
    fprintf(stderr, "[autopreset] done: %s\n", why);
}

static void ap_begin(int by_hand)
{
    memset(&s_ap, 0, sizeof s_ap);
    s_ap.level = s_ap.good = AP_START;
    s_ap.by_hand = by_hand;
    { const char* q = getenv(kVar[V_QUALITY]); snprintf(s_ap.preset, sizeof s_ap.preset, "%s", q && *q ? q : "custom"); }
    ap_note(s_ap.start);
    ap_note(s_ap.now);
    s_ap.st = AP_WAIT;
}

/* At attach (after the small cards' automatic settings, vk_overlay_lowend_auto): asked to measure? */
static void autopreset_attach(void)
{
    const char* e = getenv("PS3_AUTO_PRESET");
    if (!e || strcmp(e, "run")) { s_ap.st = AP_OFF; return; }
    ap_begin(0);
    fprintf(stderr, "[autopreset] every setting is at its default: waiting for play\n");
}

/* F2 > Quality > Match this PC */
static void autopreset_again(void)
{
    /* pressed again while it runs (the player saw no answer yet): it goes on, unless a setting was changed meanwhile */
    const bool runs = s_ap.st == AP_WAIT || s_ap.st == AP_MEASURE || s_ap.st == AP_SETTLE;
    if (runs && !ap_touched()) s_ap.by_hand = 1;
    else ap_begin(1);
    notice_for("Close this menu and play for a few seconds.", 8.0);
}

static float ap_pct(float* a, int n, int pct)
{
    if (n <= 0) return -1.0f;
    std::sort(a, a + n);
    return a[(n - 1) * pct / 100];
}

/* the frame time to hold: the player's cap, else 60 fps or the display's rate if that is lower */
static float ap_target_ms(void)
{
    const char* c = getenv(kVar[V_FPS_CAP]);
    double f = c ? atof(c) : 0.0;
    if (f <= 0.0) f = s_refresh_hz > 0 && s_refresh_hz < 60 ? s_refresh_hz : 60.0;
    return (float)(1000.0 / f);
}

static const char* ap_name(int l) { return l == AP_START ? "as started" : kQualityVal[l]; }

static void ap_put(const char* var, const char* v)
{
    const int k = var_index(var);
    if (k >= 0) apply_setting(k, v);
    else { ps3_setting_apply(var, v); extra_set(var, v); }
}

static void ap_set(int level)
{
    if (level == s_ap.level) return;
    if (level == AP_START) {                  /* the better level did not hold: back to what did */
        for (int i = 0; i < AP_VARS; i++) if (strcmp(s_ap.start[i], ap_get(i))) ap_put(kApVar[i].var, s_ap.start[i]);
        apply_setting(V_QUALITY, s_ap.preset);
        s_ui_stale = true;
    } else {
        s_qp_quiet = true;                    /* no message for a level that is only being tried */
        quality_preset_set(level);
        s_qp_quiet = false;
    }
    s_ap.level = level;
    ap_note(s_ap.now);
}

/* The one message: which preset runs now. Whole sentences, so that each can be translated (assets/lang). */
static void ap_say(void)
{
    const char* t = s_ap.level == QP_LOW    ? "Quality preset for this PC: Low. Change it in F2 > Quality."
                  : s_ap.level == QP_MEDIUM ? "Quality preset for this PC: Medium. Change it in F2 > Quality."
                  : s_ap.level == QP_HIGH   ? "Quality preset for this PC: High. Change it in F2 > Quality."
                  : s_ap.by_hand            ? "Quality for this PC: your settings stay as they are."
                                            : "Quality for this PC: the standard settings. Change them in F2 > Quality.";
    notice_for(t, AP_SAY_S);
}

/* who draws the city from now on. weak: why the card has no room for it (NULL: it has) */
static void ap_city(const char* weak)
{
    if (!weak && s_le_auto == 1) weak = "a card with little memory";
    if (!weak && !vk_city_card_ok()) weak = "this card cannot do it the fast way";
    const char* e = getenv(kVar[V_CITY]);
    const bool was = e && *e && *e != '0', on = !weak;
    const bool live = ps3_setting_applier(kVar[V_CITY]) != NULL;
    fprintf(stderr, "[autopreset] the city is drawn by %s: %s%s\n", on ? "the graphics card" : "the game's own path",
            on ? "the card has room for it" : weak, on == was ? " (as it was)" : live ? "" : " (from the next start)");
    if (on == was) return;
    apply_setting(V_CITY, on ? "1" : "0");
    s_ui_stale = true;
    if (on && !live && s_ap.by_hand) notice_for("After a restart, the graphics card also draws the city (F2 > World).", AP_SAY_S);
}

static void ap_try(int level, double now)
{
    char was[AP_VARS][24];
    memcpy(was, s_ap.now, sizeof was);
    s_ap.tries++;
    ap_set(level);
    if (s_ap.good == AP_START && !memcmp(was, s_ap.now, sizeof was)) {   /* the settings are this level's already, and they held */
        s_ap.good = level;
        ap_city(NULL);                        /* (a level is only tried with the card's time known and room left) */
        ap_finish("the settings are this level's already");
        ap_say();
        return;
    }
    /* started by hand: say that it goes on, or the player opens the menu to look, and that stops the measuring */
    if (s_ap.by_hand)
        notice_for(level == QP_HIGH ? "Trying the High preset. Keep playing for a few seconds."
                                    : "Trying the Medium preset. Keep playing for a few seconds.", AP_SAY_S);
    s_ap.st = AP_SETTLE; s_ap.t0 = now;
}

static void ap_decide(double now)
{
    const float target = ap_target_ms();
    const float f50 = ap_pct(s_ap.ft, s_ap.n, 50), g50 = ap_pct(s_ap.gt, s_ap.ng, 50), g90 = ap_pct(s_ap.gt, s_ap.ng, 90);
    const bool  gpu_known = s_ap.ng >= s_ap.n / 2;
    const bool  late = f50 > target * AP_LATE;
    const float load = gpu_known ? g90 / target : late ? 1.0f : 0.8f;   /* not known: hold what works, never go up */
    /* (against the real frame, not the target: with a slow processor the card's time grows too, by its waits) */
    const bool  gpu_limit = late && (gpu_known ? g50 >= f50 * AP_FULL : true);
    const bool  cpu_limit = late && !gpu_limit;
    fprintf(stderr, "[autopreset] %s: %d frames, median %.1f ms (target %.1f), graphics card %.1f / %.1f ms (median / p90)%s\n",
            ap_name(s_ap.level), s_ap.n, f50, target, g50, g90,
            gpu_limit ? " -> the graphics card is the limit" : cpu_limit ? " -> the processor is the limit" : " -> held");

    if (s_ap.level != s_ap.good && (gpu_limit || (!late && load > AP_KEEP))) {
        /* a tried level that is too much, or too close to it: High -> Medium, else back to the one that held */
        if (s_ap.level == QP_HIGH && s_ap.tries < AP_MAX_TRIES) { ap_try(QP_MEDIUM, now); return; }
        ap_set(s_ap.good);
        ap_city("it did not hold more than the settings it started with");
        ap_finish("back to the level that held");
        ap_say();
        return;
    }
    if (gpu_limit) {                          /* not even the settings it started with */
        ap_set(QP_LOW);
        ap_city("the card is the limit");
        ap_finish("the graphics card is the limit: Low");
        ap_say();
        return;
    }
    if (cpu_limit) {
        /* (a level tried after the first measurement held: the scene got busier, not the picture. It stays.) */
        apply_setting(V_CROWD, "50");
        apply_setting(V_DETAIL, "0.70");
        qp_custom();
        s_ui_stale = true;
        ap_city(NULL);                        /* what the city on the card is for */
        ap_finish("the processor is the limit: crowd 50%, detail distance 70%");
        notice_for("Quality for this PC: smaller crowds and less distant detail, for its processor. Change them in F2 > World.", AP_SAY_S);
        return;
    }
    s_ap.good = s_ap.level;
    const int   most = s_le_auto == 1 ? QP_MEDIUM : QP_HIGH;   /* a small card's memory: not High */
    const float room = atof(ap_get(0)) < 1.45 ? AP_ROOM_720 : AP_ROOM;
    if (s_ap.tries < AP_MAX_TRIES && s_ap.level < most && load <= room) { ap_try(most, now); return; }
    ap_city(!gpu_known ? "its time is not known" : load > AP_KEEP ? "the card is busy enough" : NULL);
    ap_finish("held");
    ap_say();
}

/* Every present. While there is nothing to do: one compare. */
extern "C" void vk_overlay_autopreset_tick(void)
{
    if (__builtin_expect(s_ap.st == AP_IDLE || s_ap.st == AP_OFF, 1)) return;
    if (!s_enabled || !s_imgui_ready) return;      /* page_graphics reads ImGui's display size */
    const double now = now_s();
    const float  dt = s_ap.last > 0.0 ? (float)((now - s_ap.last) * 1000.0) : 0.0f;
    s_ap.last = now;

    /* the player's camera, nothing of ours open, no shader being built */
    const bool play = !s_open && ps3_title_view_gameplay(ps3_ms_now()) == 1 && !rsx_vk_pipes_busy();
    if (!play) {
        if (s_ap.st == AP_MEASURE) { s_ap.st = AP_WAIT; vk_gm_want(0); }
        s_ap.t0 = now;                             /* AP_WAIT, AP_SETTLE: the count starts again */
        return;
    }
    switch (s_ap.st) {
    case AP_SETTLE:
        if (now - s_ap.t0 < AP_SETTLE_S) return;
        s_ap.st = AP_WAIT; s_ap.t0 = now;
        return;
    case AP_WAIT:
        if (!s_ap.t0) s_ap.t0 = now;
        if (now - s_ap.t0 < (s_ap.tries || s_ap.by_hand ? 2.0 : AP_STEADY_S)) return;
        if (ap_touched()) { ap_finish("the player chose a setting in F2 meanwhile"); return; }
        s_ap.st = AP_MEASURE; s_ap.t0 = now; s_ap.n = s_ap.ng = 0;
        vk_gm_want(1);
        return;
    case AP_MEASURE: {
        if (dt > 0.0f && dt < 1000.0f && s_ap.n < AP_N) {   /* (medians: a loading hitch does not count) */
            s_ap.ft[s_ap.n++] = dt;
            const float g = vk_gm_last_ms();
            if (g > 0.0f && g < 1000.0f) s_ap.gt[s_ap.ng++] = g;
        }
        if (now - s_ap.t0 < AP_WINDOW_S || (s_ap.n < AP_MIN_FRAMES && now - s_ap.t0 < 2 * AP_WINDOW_S)) return;   /* (a very slow PC: twice as long, then what there is) */
        vk_gm_want(0);
        /* the async present draws the overlay on another thread; the menu's rows are built under its lock */
        std::lock_guard<std::recursive_mutex> il(s_imgui_lock);
        ui_load();
        ap_decide(now);
        return; }
    }
}
