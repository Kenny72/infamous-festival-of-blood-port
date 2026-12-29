/*
 * vk_overlay_menupad.inc -- F2 > Controls > "Menu Controller Shortcut": picking the buttons that open the menu
 * (included by vk_overlay.cpp). What a shortcut is, its setting (PS3_MENU_COMBO) and how it stays out of the game:
 * libs/input/pad_menu_combo.h; the one-second hold: vk_overlay_poll.
 *
 * The dialog waits until every button is up (the Cross that opened it), then gathers what is held; letting go takes it.
 * One to three buttons; one alone only when the game has nothing on it (a paddle, or the touchpad once it is unbound):
 * holding a button the game uses would do its action every time. Esc, Cancel or 15 s without a press leave it as it was.
 * While it is up, and until the buttons are up again, the controller is not the menu's (feed_pad, menupad_busy).
 */
enum { MPAD_IDLE, MPAD_WAIT_UP, MPAD_LISTEN };
static struct {
    volatile int  state;
    volatile bool release;       /* closed with buttons still down: they are nobody's until they are up */
    bool          open;          /* OpenPopup at the next frame */
    double        t0;            /* the last press, or the start */
    uint32_t      got;           /* held together so far */
    const char*   why;           /* that was not a shortcut: why */
} s_mpad;

/* "L3 + R3"; none: "Off" */
static std::string menupad_names(uint32_t bits)
{
    std::string s;
    for (uint32_t b = 0; b < 23; b++)
        if (bits >> b & 1u) { if (!s.empty()) s += " + "; s += prm_pad_name(b); }
    return s.empty() ? "Off" : s;
}

static bool menupad_busy(void)
{
    if (s_mpad.state != MPAD_IDLE) return true;
    if (s_mpad.release) { if (g_pad_overlay_raw & PMC_MASK) return true; s_mpad.release = false; }
    return false;
}
static void menupad_cancel(void)
{
    if (s_mpad.state == MPAD_IDLE) return;
    s_mpad.release = true;
    s_mpad.state = MPAD_IDLE;
}
static void menupad_begin(void)
{
    s_mpad.got = 0; s_mpad.why = NULL; s_mpad.t0 = now_s(); s_mpad.open = true;
    s_mpad.state = MPAD_WAIT_UP;
}
static void menupad_set(uint32_t bits)
{
    char v[48];
    cellPad_host_set_menu_combo(bits);
    pmc_format(bits, v, sizeof v);
    extra_set("PS3_MENU_COMBO", v);
    fprintf(stderr, "[overlay] menu shortcut on a controller: %s\n", v);
    vk_overlay_notice(bits ? ("Hold " + menupad_names(bits) + " to open this menu").c_str() : "Only F2 opens this menu now");
    menupad_cancel();
}
/* Is there a control of the game on this button? */
static bool menupad_game_uses(uint32_t bits)
{
    PadInputMap m;
    cellPad_host_input_map(&m);
    for (int c = 0; c < PIM_N_CONTROLS; c++) if (m.pad[c] & bits) return true;
    return false;
}

static void menupad_popup(double now)
{
    if (s_mpad.state == MPAD_IDLE) { s_mpad.open = false; }
    if (s_mpad.open) { ImGui::OpenPopup("###mpad"); s_mpad.open = false; }
    const ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(ov_tr("Menu Controller Shortcut###mpad"), NULL,
                                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings)) {
        menupad_cancel();                       /* (closed from outside: not left waiting) */
        return;
    }
    if (s_mpad.state == MPAD_IDLE) { ImGui::CloseCurrentPopup(); ImGui::EndPopup(); return; }

    const uint32_t raw = g_pad_overlay_raw, down = raw & PMC_MASK;
    bool taken = false;
    if (s_mpad.state == MPAD_WAIT_UP) {
        if (!down) s_mpad.state = MPAD_LISTEN;
    } else if (down) {
        if (!s_mpad.got) s_mpad.why = NULL;
        s_mpad.got |= down;
        s_mpad.t0 = now;
    } else if (s_mpad.got) {                    /* all let go: this is it */
        const int n = pmc_count(s_mpad.got);
        if (n > PMC_MAX) s_mpad.why = "Three buttons at most.";
        else if (n == 1 && menupad_game_uses(s_mpad.got)) s_mpad.why = "The game uses this button: hold another one with it.";
        else taken = true;
        if (!taken) s_mpad.got = 0;
    } else if (raw & (1u << 5)) s_mpad.why = "The PS / Xbox / Home button belongs to the system.";

    ImGui::TextUnformatted(ov_tr("Hold two or three buttons together, then let go."));
    ImGui::Spacing();
    ImGui::TextUnformatted(s_mpad.got ? menupad_names(s_mpad.got).c_str() : "...");
    ImGui::Spacing();
    pads_refresh(now);
    if (!s_n_pads) ImGui::TextColored(kOrange, "%s", ov_tr("No controller is connected."));
    if (s_mpad.why) ImGui::TextColored(kOrange, "%s", ov_tr(s_mpad.why));
    hint(ov_tr("Esc cancels."));
    { const int left = (int)(15.99 - (now - s_mpad.t0));
      ImGui::PushStyleColor(ImGuiCol_Text, kGrey);
      ImGui::TextUnformatted(ov_trf("Closes by itself in %d s.", left > 0 ? left : 0));
      ImGui::PopStyleColor(); }
    ImGui::Spacing();
    const bool def = ImGui::Button(menupad_names(PMC_DEFAULT).c_str());
    ImGui::SameLine();
    const bool off = ImGui::Button(ov_tr("Off"));
    ImGui::SameLine();
    const bool cancel = ImGui::Button(ov_tr("Cancel"));
    ImGui::SetItemDefaultFocus();
    if (taken) menupad_set(s_mpad.got);
    else if (def) menupad_set(PMC_DEFAULT);
    else if (off) menupad_set(0);
    else if (cancel || now - s_mpad.t0 > 15.99) menupad_cancel();
    if (s_mpad.state == MPAD_IDLE) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}
