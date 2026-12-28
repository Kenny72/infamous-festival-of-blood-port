/* [aa] The Graphics page's anti-aliasing choice and thin-lines switch
 * (included by vk_overlay.cpp). Each is a get / set pair any menu layout can
 * call, plus a ready row (combo or checkbox, mark, one-line hint).
 *
 *   Anti-aliasing  Off | FXAA | SMAA | SMAA + MSAA 2x | SMAA + MSAA 4x | Temporal SMAA
 *                  (Temporal SMAA last, so a title with no renderer camera, vk_postfx_temporal_ok,
 *                  lists the first AA_TEMPORAL and every index keeps its meaning)
 *                  post AA (PS3RECOMP_AA, live) and MSAA (PS3RECOMP_MSAA, read at
 *                  start: vk_msaa.inc). PS3RECOMP_MSAA=8 stays an env-only value;
 *                  the choice shows it as 4x.
 *   Thin lines     PS3RECOMP_ALPHA_AA on | off (read at start): alpha-tested
 *                  ropes, wires, fences and leaves keep their shape at a distance
 *                  (mip-scaled test) and, with MSAA, get alpha to coverage.
 */
static const char* const kAaChoiceName[] = { "Off", "FXAA (fast)", "SMAA (sharper)", "SMAA + MSAA 2x", "SMAA + MSAA 4x", "Temporal SMAA (like MSAA)" };
enum { AA_CHOICES = 6, AA_TEMPORAL = 5 };
static int aa_choices_shown(void) { return vk_postfx_temporal_ok() ? AA_CHOICES : AA_TEMPORAL; }   /* (vk_overlay_menu.inc's kPreset names them by index) */
static const char kAaChoiceHint[] = "SMAA: sharper edges than FXAA for a little more GPU time. Temporal SMAA: close to MSAA 4x at a small cost, a little softer in motion. MSAA costs much more GPU time and needs a restart.";
static const char kThinLinesHint[] = "Keeps ropes, wires and fences whole at a distance (restart).";

/* The choice in effect: post AA as it runs now, MSAA as the next start reads it. */
static int aa_choice_get(void)
{
    const char* e = getenv(kVar[V_MSAA]);
    const int ms = (e && *e && strcmp(e, "off")) ? atoi(e) : 0;
    if (ms >= 4) return 4;
    if (ms >= 2) return 3;
    const int a = vk_postfx_aa();
    /* temporal SMAA where it cannot run is plain SMAA (vk_upscale_live.inc), and shown as that */
    return a == VK_POSTFX_AA_SMAAT ? (vk_postfx_temporal_ok() ? AA_TEMPORAL : 2) : a == VK_POSTFX_AA_SMAA ? 2 : a == VK_POSTFX_AA_FXAA ? 1 : 0;
}
static void aa_choice_set(int i)
{
    static const char* const post[AA_CHOICES] = { "off", "fxaa", "smaa", "smaa", "smaa", "smaat" };
    static const char* const ms[AA_CHOICES]   = { "off", "off", "off", "2", "4", "off" };
    if (i < 0 || i >= aa_choices_shown()) return;
    apply_setting(V_AA, post[i]);
    apply_setting(V_MSAA, ms[i]);
}
static bool thin_lines_get(void)
{
    const char* e = getenv(kVar[V_ALPHA_AA]);
    return e && (!strcmp(e, "on") || !strcmp(e, "1") || !strcmp(e, "mip") || !strcmp(e, "cov"));
}
static void thin_lines_set(bool on) { apply_setting(V_ALPHA_AA, on ? "on" : "off"); }

/* MSAA's part needs a restart once changed; the post AA part is live. */
static int aa_msaa_n(const char* v) { return v && *v && strcmp(v, "off") ? atoi(v) : 0; }   /* not set = off */
static bool aa_msaa_changed(void)
{
    return aa_msaa_n(getenv(kVar[V_MSAA])) != aa_msaa_n(s_start[V_MSAA]);
}

static void aa_choice_row(void)
{
    int c = aa_choice_get();
    ImGui::SetNextItemWidth(combo_w());
    if (ImGui::Combo("Anti-aliasing", &c, kAaChoiceName, aa_choices_shown())) aa_choice_set(c);
    if (aa_msaa_changed()) restart_mark(V_MSAA, true);
    else live_mark(V_AA);
    hint(kAaChoiceHint);
}
static void thin_lines_row(void)
{
    bool on = thin_lines_get();
    if (ImGui::Checkbox("Thin lines at a distance", &on)) thin_lines_set(on);
    live_mark(V_ALPHA_AA);
    hint(kThinLinesHint);
}
