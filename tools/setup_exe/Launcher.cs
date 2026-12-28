// Launcher.cs -- the game launcher of the Festival of Blood Windows port: Setup.exe --launcher [--folder <port>].
//
// The desktop shortcut starts it (tools\shortcut.ps1). It lets the player change the main settings of the in-game F2
// menu before playing, and starts the game the way the shortcut did before: powershell -File tools\play_fob.ps1,
// minimized. The launcher closes once the game's process is there.
//   - The settings are lines of <port>\settings.ini (class SettingsIni), the same KEY=value lines the F2 menu writes
//     (engine\libs\video\vk_overlay.cpp kVar, vk_overlay_menu.inc for the names and values); the player's other lines
//     are kept. The game reads the file at its start.
//   - "Repair / update" opens the Setup wizard (SetupWizard.cs) for the same folder. A folder whose game is not built
//     yet opens the wizard at once (Program.Main).
// The settings' pages come from the F2 menu's own table (LauncherSettings.cs, settings_table.json).
// One double-buffered control (LauncherView) paints everything with GDI+ in an 880 x 640 design space, scaled for the
// screen's DPI: the sidebar (the game's name, Repair / update, the notes, PLAY) and the page (tabs, settings, Reset),
// each cached as a bitmap and drawn again only when it changes. The look (palette, fonts, buttons, the bar) is
// Look.cs's, shared with the Setup wizard. No pictures: nothing is taken from the game.
// C# 5 (build.cmd), as SetupWizard.cs.

using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Drawing.Text;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows.Forms;

namespace Inf2Setup
{
    static class Launcher
    {
        // root: a port folder with a built game (Program.Main checks it)
        public static int Run(string root, string exeDir)
        {
            bool first;
            using (Mutex m = new Mutex(true, "FestivalOfBlood-port-launcher-" + Util.Hash(root.ToLowerInvariant()), out first))
            {
                if (!first) return 3;   // already open for this folder
                Lang.Start(null, root);
                using (LauncherForm f = new LauncherForm(root, exeDir)) Application.Run(f);
                return 0;
            }
        }
    }

    // ------------------------------------------------------------------ settings.ini

    // <port>\settings.ini: KEY=value lines (the F2 menu's file). A change rewrites only its own line; every other line
    // (comments, the player's own, the cheats') stays as it was.
    sealed class SettingsIni
    {
        readonly string path;
        public SettingsIni(string root)
        {
            // (fob) as tools\play_fob.ps1: settings-fob.ini where there is one (the project, the portable folder), else settings.ini
            string fob = Path.Combine(root, "settings-fob.ini");
            path = File.Exists(fob) ? fob : Path.Combine(root, "settings.ini");
        }

        public string Get(string key)
        {
            try
            {
                if (!File.Exists(path)) return null;
                foreach (string l in File.ReadAllLines(path))
                {
                    string t = l.Trim();
                    if (t.StartsWith(key + "=", StringComparison.Ordinal)) return t.Substring(key.Length + 1).Trim().Trim('"');
                }
            }
            catch (Exception) { }
            return null;
        }

        public bool On(string key, bool def)
        {
            string v = Get(key);
            return string.IsNullOrEmpty(v) ? def : v != "0";
        }

        public bool Set(string key, string value)
        {
            try
            {
                List<string> lines = File.Exists(path) ? new List<string>(File.ReadAllLines(path)) : new List<string>();
                bool done = false;
                for (int i = 0; i < lines.Count; i++)
                    if (lines[i].TrimStart().StartsWith(key + "=", StringComparison.Ordinal)) { lines[i] = key + "=" + value; done = true; }
                if (!done) lines.Add(key + "=" + value);
                File.WriteAllLines(path, lines.ToArray());
                return true;
            }
            catch (Exception) { return false; }
        }

        // "Reset to defaults": the keys' lines go, so the game's (and tools\play_fob.ps1's) defaults apply again, as for a
        // player who never changed them.
        public bool Remove(ICollection<string> keys)
        {
            try
            {
                if (!File.Exists(path)) return true;
                List<string> lines = new List<string>(File.ReadAllLines(path));
                int n = lines.RemoveAll(delegate(string l)
                {
                    string t = l.TrimStart();
                    int eq = t.IndexOf('=');
                    return eq > 0 && keys.Contains(t.Substring(0, eq).TrimEnd());
                });
                if (n > 0) File.WriteAllLines(path, lines.ToArray());
                return true;
            }
            catch (Exception) { return false; }
        }
    }

    // One settings row: its label and one-line help (the F2 menu's words), the pill's text, and what a click does.
    sealed class LRow
    {
        public string Label, Help;
        public Func<string> Value;
        public Action<int> Step;          // +1 the next value, -1 the one before
        public Action Click;              // instead of Step (Mods: the folder)
        public Func<bool> Dim;            // greyed: not used now (Upscaler quality while the Upscaler is Off)
        public string[] Keys = new string[0];   // its settings.ini lines (Reset to defaults)
        public Func<string> HelpNow;      // help that depends on the values (the Quality preset's "Now: ...")
        public bool Heading;              // a sub-heading line ("Advanced"), not a setting
        public bool Info;                 // a line to read (a page only the game has)
        public bool GameOnly;             // works only while the game runs: greyed, "in game (F2)"
    }

    // One page of settings (a tab), as the F2 menu groups them.
    sealed class LPage
    {
        public string Name;
        public bool GameOnly;             // Cheats, Trophies: the running game's lists
        public readonly List<LRow> Rows = new List<LRow>();
        public LPage(string name) { Name = name; }
    }

    // ------------------------------------------------------------------ the game's folder in the port

    static class GameFolder
    {
        // game\disc (a junction to the player's game, or its copy): a disc's PS3_GAME, or a PSN copy's title folder
        public static string Dir(string root)
        {
            string d = Path.Combine(root, "game\\disc");
            string ps3 = Path.Combine(d, "PS3_GAME");
            return Directory.Exists(ps3) ? ps3 : d;
        }
    }

    sealed class LauncherForm : Form
    {
        readonly LauncherView view;

        public LauncherForm(string root, string exeDir)
        {
            float s = FitScale();
            Text = "inFAMOUS: Festival of Blood";
            try { Icon = Res.WindowIcon(exeDir); } catch (Exception) { }
            FormBorderStyle = FormBorderStyle.None;
            AutoScaleMode = AutoScaleMode.None;
            StartPosition = FormStartPosition.CenterScreen;
            BackColor = Look.Side;
            KeyPreview = true;
            ClientSize = new Size((int)Math.Round(LauncherView.W * s), (int)Math.Round(LauncherView.H * s));
            view = new LauncherView(this, root, s);
            view.Dock = DockStyle.Fill;
            Controls.Add(view);
        }

        // a borderless window that still minimizes from the taskbar, with Windows' drop shadow
        protected override CreateParams CreateParams
        {
            get
            {
                CreateParams cp = base.CreateParams;
                cp.Style |= 0x00020000 | 0x00080000;   // WS_MINIMIZEBOX, WS_SYSMENU
                cp.ClassStyle |= 0x00020000;           // CS_DROPSHADOW
                return cp;
            }
        }

        static float FitScale()
        {
            float s = 1f;
            try { using (Graphics g = Graphics.FromHwnd(IntPtr.Zero)) s = g.DpiX / 96f; } catch (Exception) { }
            s = Util.TestScale(s);
            try
            {
                Rectangle wa = Screen.PrimaryScreen.WorkingArea;
                s = Math.Min(s, Math.Min((wa.Width - 24) / (float)LauncherView.W, (wa.Height - 24) / (float)LauncherView.H));
            }
            catch (Exception) { }
            return Math.Max(0.5f, s);
        }

        protected override void OnShown(EventArgs e) { base.OnShown(e); view.Started(); }
        public bool Active;
        protected override void OnActivated(EventArgs e) { base.OnActivated(e); Active = true; view.Pace(); }
        protected override void OnDeactivate(EventArgs e) { base.OnDeactivate(e); Active = false; view.Pace(); }
        protected override void OnResize(EventArgs e) { base.OnResize(e); if (view != null) view.Pace(); }
        protected override void OnFormClosing(FormClosingEventArgs e) { view.Closing(); base.OnFormClosing(e); }
        // the wheel comes to the window (the view takes no focus): a value up or down, or the next page over the tabs
        protected override void OnMouseWheel(MouseEventArgs e)
        {
            base.OnMouseWheel(e);
            view.Wheel(view.PointToClient(Cursor.Position), e.Delta);
        }

        protected override bool ProcessCmdKey(ref Message msg, Keys keyData)
        {
            if (view.Key(keyData)) return true;
            return base.ProcessCmdKey(ref msg, keyData);
        }

        [DllImport("user32.dll")] static extern bool ReleaseCapture();
        [DllImport("user32.dll")] static extern IntPtr SendMessage(IntPtr h, int msg, IntPtr w, IntPtr l);
        public void Drag()
        {
            try { ReleaseCapture(); SendMessage(Handle, 0xA1, (IntPtr)2, IntPtr.Zero); } catch (Exception) { }   // WM_NCLBUTTONDOWN, HTCAPTION
        }
    }

    sealed partial class LauncherView : Control
    {
        // the design's size, in its pixels; everything is drawn in it, scaled by s. LW: the sidebar's width
        public const int W = 880, H = 640, LW = 340;
        const string IntroText = "Built from your own game and ready to play.";
        const string IdleText = "Point at a setting to see what it does. Click changes it; right click goes back.";

        // the page (design pixels): tabs (in rows), the settings' rows, the footer
        const float TabTop = 96, TabH = 28, TabGap = 4, RowH = 24, RX0 = 368, RX1 = 852, FootY = 606;
        const int MaxRows = 18;
        float RowTop = 180;             // under the tabs (MakeTabs)
        static readonly RectangleF CloseR = new RectangleF(846, 6, 28, 24), MinR = new RectangleF(816, 6, 28, 24);
        static readonly RectangleF BurstR = new RectangleF(30, 558, 280, 52);   // PLAY

        readonly LauncherForm form;
        readonly string root;
        readonly float s;
        readonly SettingsIni ini;
        readonly List<LPage> pages = new List<LPage>();
        int pageNo;
        readonly Rectangle leftDev, pageDev;
        Font fRow, fCap, fPill, fHead, fLink, fTab, fFoot, fPlay, fTitle, fSub;
        readonly LangButton langBtn;    // the window's language, top right
        readonly StringFormat typo;
        readonly System.Windows.Forms.Timer tick;
        Bitmap fg, page;
        bool fgDirty = true, pageDirty = true;

        // hit areas, set when the page is drawn
        readonly RectangleF[] prevR = new RectangleF[MaxRows];
        RectangleF[] tabR = new RectangleF[0];
        RectangleF linkR, resetR;
        // what the mouse is over or pressing; the keyboard's row
        int hoverRow = -1, keyRow = -1, pressRow = -1, hoverTab = -1;
        bool hoverPrev, hoverBurst, pressBurst, hoverLink, hoverClose, hoverMin, hoverReset;
        string pressOn;                 // "burst", "row", "link", "close", "min", "tab", "reset"
        MouseButtons pressBtn;
        DateTime resetArmed;            // Reset to defaults asks for a second click within 4 s

        string status;                  // caption 2; null = IdleText
        DateTime statusUntil;           // a short message's end
        bool starting;
        Process playProc;
        DateTime startAt;
        HashSet<int> gamesBefore;
        readonly string hdWhy;
        readonly bool hdPack;

        List<LRow> Rows { get { return pages[pageNo].Rows; } }

        public LauncherView(LauncherForm form, string root, float scale)
        {
            this.form = form; this.root = root; s = scale;
            SetStyle(ControlStyles.OptimizedDoubleBuffer | ControlStyles.AllPaintingInWmPaint | ControlStyles.UserPaint |
                     ControlStyles.Opaque, true);
            SetStyle(ControlStyles.Selectable, false);
            ini = new SettingsIni(root);
            leftDev = new Rectangle(0, 0, Dv(LW), Dv(H));
            pageDev = new Rectangle(Dv(LW), 0, Dv(W) - Dv(LW), Dv(H));
            MakeFonts();
            typo = new StringFormat(StringFormat.GenericTypographic);
            typo.FormatFlags |= StringFormatFlags.MeasureTrailingSpaces | StringFormatFlags.NoWrap;
            try { HdCheck.Verdict(root, out hdWhy); } catch (Exception) { hdWhy = ""; }
            try { string hdDir; hdPack = HdCheck.PackFiles(root, out hdDir) > 0; }   // where the game finds it (GitHub #152)
            catch (Exception) { }
            langBtn = new LangButton(s, Dv(MinR.X - 8), Dv(6), false);
            langBtn.Chosen += delegate { ini.Set(Lang.Key, Lang.Code); Relang(); };
            Controls.Add(langBtn);
            MakePages();
            MakeTabs();
            // PORT_LAUNCHER_PAGE=<n>: open on that page (tests: screenshots of every page)
            { int pn; if (int.TryParse(Environment.GetEnvironmentVariable("PORT_LAUNCHER_PAGE"), out pn) && pn >= 0 && pn < pages.Count) pageNo = pn; }
            tick = new System.Windows.Forms.Timer();
            tick.Interval = 500;
            tick.Tick += delegate { Tick(); };
            tick.Start();
        }

        void MakeFonts()
        {
            fRow = Fonts.Px(Fonts.Body, 13.5f, FontStyle.Regular);
            fCap = Fonts.Px(Fonts.Body, 14f, FontStyle.Regular);
            fPill = Fonts.Px(Fonts.Head, 13f, FontStyle.Regular);
            fHead = Fonts.Px(Fonts.Head, 26f, FontStyle.Regular);
            fLink = Fonts.Px(Fonts.Ui, 13.5f, FontStyle.Regular);
            fTab = Fonts.Px(Fonts.Head, 13f, FontStyle.Regular);
            fFoot = Fonts.Px(Fonts.Ui, 12f, FontStyle.Regular);
            fPlay = Fonts.Px(Fonts.Head, 18f, FontStyle.Regular);
            if (fTitle == null) fTitle = Fonts.Px(Fonts.LatinHead, 28f, FontStyle.Regular);
            fSub = Fonts.Px(Fonts.Body, 15f, FontStyle.Regular);
        }

        // another language: the fonts, the tabs' widths and both halves again
        void Relang()
        {
            MakeFonts();
            Lang.Apply(this);
            MakeTabs();
            if (!starting) { status = null; statusUntil = DateTime.MinValue; }
            PageAndCaption();
        }

        int Dv(float v) { return (int)Math.Round(v * s); }
        PointF L(Point p) { return new PointF(p.X / s, p.Y / s); }

        // ---------------------------------------------------------- the settings: LauncherSettings.cs builds the pages

        LPage Page(string name) { LPage p = new LPage(name); pages.Add(p); return p; }

        static int SliderNext(int cur, int d, int lo, int hi, int step)
        {
            int x = d > 0 ? (int)Math.Floor((cur - lo) / (double)step) * step + lo + step
                          : (int)Math.Ceiling((cur - lo) / (double)step) * step + lo - step;
            return Math.Max(lo, Math.Min(hi, x));
        }

        // The mods folder's mods (a folder with mod.json, or one deeper) that mods.ini does not turn off ("on = 0").
        int ModsOn()
        {
            try
            {
                string dir = Path.Combine(root, "mods");
                if (!Directory.Exists(dir)) return 0;
                HashSet<string> off = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
                string ini2 = Path.Combine(root, "mods.ini");
                if (File.Exists(ini2))
                {
                    string sec = null;
                    foreach (string l in File.ReadAllLines(ini2))
                    {
                        string t = l.Trim();
                        if (t.StartsWith("[") && t.EndsWith("]")) { sec = t.Substring(1, t.Length - 2); continue; }
                        int eq = t.IndexOf('=');
                        if (sec != null && eq > 0 && t.Substring(0, eq).Trim() == "on" && t.Substring(eq + 1).Trim() == "0") off.Add(sec);
                    }
                }
                int n = 0;
                foreach (string m in Directory.GetDirectories(dir))
                {
                    string name = Path.GetFileName(m);
                    if (name.StartsWith(".") || off.Contains(name)) continue;
                    if (File.Exists(Path.Combine(m, "mod.json")) || File.Exists(Path.Combine(m, name + "\\mod.json"))) n++;
                }
                return n;
            }
            catch (Exception) { return 0; }
        }

        void OpenMods()
        {
            try
            {
                string dir = Path.Combine(root, "mods");
                Directory.CreateDirectory(dir);
                Process.Start(new ProcessStartInfo("explorer.exe", Util.Arg(dir)) { UseShellExecute = true });
                Say("Mods: put them in this folder; turn them on and off in the game with F2 > Mods.");
            }
            catch (Exception ex) { Say("Could not open the mods folder: " + ex.Message); }
        }

        // an older launcher's art (work\launcher_art: stills and a video loop it took from the game's movies) is not
        // used any more: deleted once, in the background
        public void Started()
        {
            string old = Path.Combine(root, "work\\launcher_art");
            if (!Directory.Exists(old)) return;
            Thread t = new Thread(delegate() { try { Directory.Delete(old, true); } catch (Exception) { } });
            t.IsBackground = true;
            t.Start();
        }

        static void Swap(ref Bitmap field, Bitmap b) { if (field != null) field.Dispose(); field = b; }

        // ---------------------------------------------------------- pacing, closing

        public void Pace() { }

        public void Closing()
        {
            tick.Stop();
        }

        void Post(MethodInvoker m)
        {
            try { if (IsHandleCreated && !IsDisposed) BeginInvoke(m); } catch (Exception) { }
        }

        void Tick()
        {
            if (status != null && statusUntil != DateTime.MinValue && DateTime.Now > statusUntil) { status = null; statusUntil = DateTime.MinValue; FgChanged(); }
            if (resetArmed != DateTime.MinValue && DateTime.Now > resetArmed) { resetArmed = DateTime.MinValue; pageDirty = true; Invalidate(pageDev); }
            if (!starting) return;
            // the game's window comes up: the launcher's work is done
            try
            {
                foreach (Process p in Process.GetProcessesByName("FestivalOfBlood"))
                {
                    bool fresh = !gamesBefore.Contains(p.Id);
                    p.Dispose();
                    if (fresh) { form.Close(); return; }
                }
            }
            catch (Exception) { }
            bool ended = false;
            try { ended = playProc == null || playProc.HasExited; } catch (Exception) { }
            if (ended)
            {
                starting = false;
                Pace();
                Say("The game did not start: its start script ended (its log is in work\\logs). Press PLAY to try again, or Repair / update.", 0);
            }
            else if ((DateTime.Now - startAt).TotalSeconds > 120) form.Close();   // still starting: play_fob.ps1 carries on alone
        }

        // caption 2: a message (seconds = 0: until the next one)
        void Say(string text) { Say(text, 5); }
        void Say(string text, int seconds)
        {
            status = Lang.T(text);
            statusUntil = seconds > 0 ? DateTime.Now.AddSeconds(seconds) : DateTime.MinValue;
            FgChanged();
        }

        // ---------------------------------------------------------- the actions

        // As the desktop shortcut did (tools\shortcut.ps1): powershell -File tools\play_fob.ps1, its window minimized.
        void Play()
        {
            if (starting) return;
            string ps1 = Path.Combine(root, "tools\\play_fob.ps1");
            if (!File.Exists(ps1)) { Say("tools\\play_fob.ps1 is missing here: use Repair / update.", 0); return; }
            gamesBefore = new HashSet<int>();
            try { foreach (Process p in Process.GetProcessesByName("FestivalOfBlood")) { gamesBefore.Add(p.Id); p.Dispose(); } } catch (Exception) { }
            try
            {
                ProcessStartInfo si = new ProcessStartInfo(Util.PowerShellExe(), "-NoProfile -ExecutionPolicy Bypass -File " + Util.Arg(ps1));
                si.UseShellExecute = true;
                si.WindowStyle = ProcessWindowStyle.Minimized;
                si.WorkingDirectory = root;
                playProc = Process.Start(si);
            }
            catch (Exception ex) { Say("Could not start the game: " + ex.Message, 0); return; }
            starting = true;
            startAt = DateTime.Now;
            Pace();
            Say("Here we go! Starting the game...", 0);
        }

        void OpenWizard()
        {
            try
            {
                // the installer when it is there: this program's own file is then free to be replaced
                string setup = Path.Combine(root, Util.InstallerName + ".exe");
                if (!File.Exists(setup)) setup = Application.ExecutablePath;
                Process.Start(new ProcessStartInfo(setup, "--repair --folder " + Util.Arg(root)) { UseShellExecute = false, WorkingDirectory = root });
                form.Close();
            }
            catch (Exception ex) { Say("Could not open Setup: " + ex.Message); }
        }

        void Changed(int i)
        {
            pageDirty = true;
            Say(Lang.F("Saved: {0}. The game uses it when it starts.", Lang.T(Rows[i].Label) + " " + Lang.T(Rows[i].Value())), 4);
            Invalidate(pageDev);
        }

        bool Live(int i) { return i >= 0 && i < Rows.Count && !Rows[i].Heading && !Rows[i].Info && !Rows[i].GameOnly; }

        void Activate(int i, int dir)
        {
            if (!Live(i)) return;
            LRow r = Rows[i];
            if (r.Click != null) { r.Click(); pageDirty = true; Invalidate(pageDev); return; }
            if (r.Step == null) return;
            r.Step(dir);
            Changed(i);
        }

        void ShowPage(int n)
        {
            n = ((n % pages.Count) + pages.Count) % pages.Count;
            if (n == pageNo) return;
            pageNo = n;
            hoverRow = keyRow = pressRow = -1;
            resetArmed = DateTime.MinValue;
            PageAndCaption();
        }

        // Reset to defaults: this page's lines out of settings.ini, after a second click
        void Reset()
        {
            if (resetArmed == DateTime.MinValue || DateTime.Now > resetArmed)
            {
                resetArmed = DateTime.Now.AddSeconds(4);
                Say(Lang.F("Click again to put every setting on this page back to its default: {0}.", Lang.T(pages[pageNo].Name)), 4);
                pageDirty = true; Invalidate(pageDev);
                return;
            }
            resetArmed = DateTime.MinValue;
            List<string> keys = new List<string>();
            foreach (LRow r in Rows) keys.AddRange(r.Keys);
            if (ini.Remove(keys))
            {
                if (keys.Contains(Lang.Key)) { Lang.Picked = false; Lang.Start(null, root); Relang(); }
                Say(Lang.F("{0}: every setting is back to its default.", Lang.T(pages[pageNo].Name)), 5);
            }
            else Say("Could not write settings.ini (is it read-only?).", 6);
            pageDirty = true; Invalidate(pageDev);
        }

        public bool Key(Keys k)
        {
            int hi = hoverRow >= 0 ? hoverRow : keyRow;
            switch (k)
            {
                case Keys.Escape: form.Close(); return true;
                case Keys.Up: case Keys.Down:
                {
                    int n = Rows.Count, d = k == Keys.Up ? -1 : 1, j = hi < 0 ? (d > 0 ? -1 : n) : hi;
                    for (int t = 0; t < n; t++) { j = ((j + d) % n + n) % n; if (!Rows[j].Heading) break; }
                    keyRow = j; hoverRow = -1; PageAndCaption(); return true;
                }
                case Keys.Tab: case Keys.PageDown: case Keys.Control | Keys.Tab: ShowPage(pageNo + 1); return true;
                case Keys.Shift | Keys.Tab: case Keys.PageUp: case Keys.Control | Keys.Shift | Keys.Tab: ShowPage(pageNo - 1); return true;
                case Keys.Left:
                case Keys.Right:
                    if (hi < 0) return false;
                    if (Live(hi) && Rows[hi].Step != null) { Rows[hi].Step(k == Keys.Left ? -1 : 1); Changed(hi); }
                    return true;
                case Keys.Space:
                case Keys.Enter:
                    if (hi < 0) return false;
                    Activate(hi, 1);
                    return true;
            }
            if (k >= Keys.D1 && k < Keys.D1 + pages.Count) { ShowPage(k - Keys.D1); return true; }
            return false;
        }

        public void Wheel(Point at, int delta)
        {
            if (delta == 0) return;
            PointF p = L(at);
            int d = delta > 0 ? 1 : -1;
            for (int i = 0; i < tabR.Length; i++) if (tabR[i].Contains(p)) { ShowPage(pageNo - d); return; }
            int row = RowAt(p);
            if (Live(row) && Rows[row].Step != null) { Rows[row].Step(d); Changed(row); }
        }

        // ---------------------------------------------------------- the mouse

        RectangleF BurstHit() { return BurstR; }

        int RowAt(PointF p)
        {
            if (p.X < RX0 - 8 || p.X > RX1 + 8) return -1;
            int i = (int)Math.Floor((p.Y - RowTop) / RowH);
            return p.Y >= RowTop && i >= 0 && i < Rows.Count && i < MaxRows && !Rows[i].Heading ? i : -1;
        }

        protected override void OnMouseMove(MouseEventArgs e)
        {
            base.OnMouseMove(e);
            Hover(e.Location);
        }

        // what is under the pointer (also at a press and a release: they need no move before them, e.g. a touch)
        void Hover(Point at)
        {
            PointF p = L(at);
            bool burst = false;
            if (p.X < LW) burst = BurstR.Contains(p);
            bool link = linkR.Contains(p), cl = CloseR.Contains(p), mn = MinR.Contains(p), rs = resetR.Contains(p);
            int tab = -1;
            for (int i = 0; i < tabR.Length; i++) if (tabR[i].Contains(p)) tab = i;
            int row = RowAt(p);
            bool prev = row >= 0 && prevR[row].Contains(p);
            if (burst != hoverBurst || link != hoverLink) { hoverBurst = burst; hoverLink = link; FgChanged(); }
            if (row != hoverRow || prev != hoverPrev || cl != hoverClose || mn != hoverMin || tab != hoverTab || rs != hoverReset)
            {
                if (row != hoverRow) { hoverRow = row; if (row >= 0) keyRow = -1; fgDirty = true; Invalidate(leftDev); }
                hoverPrev = prev; hoverClose = cl; hoverMin = mn; hoverTab = tab; hoverReset = rs;
                pageDirty = true;
                Invalidate(pageDev);
            }
            Cursor = burst || link || cl || mn || rs || tab >= 0 || Live(row) ? Cursors.Hand : Cursors.Default;
        }

        protected override void OnMouseLeave(EventArgs e)
        {
            base.OnMouseLeave(e);
            if (hoverBurst || hoverLink) { hoverBurst = hoverLink = false; FgChanged(); }
            if (hoverRow >= 0 || hoverClose || hoverMin || hoverTab >= 0 || hoverReset)
            {
                hoverRow = hoverTab = -1; hoverClose = hoverMin = hoverReset = false;
                PageAndCaption();
            }
        }

        protected override void OnMouseDown(MouseEventArgs e)
        {
            base.OnMouseDown(e);
            Hover(e.Location);
            pressBtn = e.Button;
            pressOn = null;
            if (e.Button == MouseButtons.Left && hoverBurst && !starting) { pressOn = "burst"; pressBurst = true; FgChanged(); return; }
            if (e.Button == MouseButtons.Left && hoverLink) { pressOn = "link"; return; }
            if (e.Button == MouseButtons.Left && hoverClose) { pressOn = "close"; return; }
            if (e.Button == MouseButtons.Left && hoverMin) { pressOn = "min"; return; }
            if (e.Button == MouseButtons.Left && hoverReset) { pressOn = "reset"; return; }
            if (hoverTab >= 0 && (e.Button == MouseButtons.Left || e.Button == MouseButtons.Right)) { pressOn = "tab"; return; }
            if (Live(hoverRow) && (e.Button == MouseButtons.Left || e.Button == MouseButtons.Right))
            {
                pressOn = "row"; pressRow = hoverRow; pageDirty = true; Invalidate(pageDev);
                return;
            }
            if (e.Button == MouseButtons.Left) form.Drag();
        }

        protected override void OnMouseUp(MouseEventArgs e)
        {
            base.OnMouseUp(e);
            Hover(e.Location);
            string on = pressOn;
            pressOn = null;
            if (pressBurst) { pressBurst = false; FgChanged(); }
            int pr = pressRow;
            if (pressRow >= 0) { pressRow = -1; pageDirty = true; Invalidate(pageDev); }
            if (on == "burst" && hoverBurst) Play();
            else if (on == "link" && hoverLink) OpenWizard();
            else if (on == "close" && hoverClose) form.Close();
            else if (on == "min" && hoverMin) form.WindowState = FormWindowState.Minimized;
            else if (on == "reset" && hoverReset) Reset();
            else if (on == "tab" && hoverTab >= 0) ShowPage(hoverTab);
            else if (on == "row" && pr >= 0 && pr == hoverRow)
                Activate(pr, pressBtn == MouseButtons.Right || hoverPrev ? -1 : 1);
        }

        void FgChanged() { fgDirty = true; Invalidate(leftDev); }
        void PageAndCaption() { pageDirty = fgDirty = true; Invalidate(); }

        // ---------------------------------------------------------- painting

        protected override void OnPaintBackground(PaintEventArgs e) { }

        protected override void OnPaint(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.InterpolationMode = InterpolationMode.NearestNeighbor;
            g.PixelOffsetMode = PixelOffsetMode.HighSpeed;
            g.CompositingQuality = CompositingQuality.HighSpeed;
            Rectangle c = e.ClipRectangle;
            if (c.IntersectsWith(leftDev))
            {
                if (fgDirty || fg == null) BuildFg();
                g.DrawImage(fg, leftDev);
            }
            if (c.IntersectsWith(pageDev))
            {
                if (pageDirty || page == null) BuildPage();
                g.DrawImage(page, pageDev);
            }
        }

        Graphics Layer(ref Bitmap b, Size sz)
        {
            if (b == null) b = new Bitmap(sz.Width, sz.Height, PixelFormat.Format32bppPArgb);
            Graphics g = Graphics.FromImage(b);
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.TextRenderingHint = TextRenderingHint.AntiAlias;
            g.InterpolationMode = InterpolationMode.HighQualityBicubic;
            g.PixelOffsetMode = PixelOffsetMode.HighQuality;
            g.CompositingQuality = CompositingQuality.HighQuality;
            return g;
        }

        // the sidebar: the name, Repair / update, the notes, PLAY
        void BuildFg()
        {
            using (Graphics g = Layer(ref fg, leftDev.Size))
            {
                g.Clear(Look.Side);
                g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit;
                g.ScaleTransform(s, s);
                Look.Title(g, 30, 34, "PC port", fTitle, fSub);
                // Repair / update
                string lt = Lang.T("Repair / update");
                SizeF ls = g.MeasureString(lt, fLink, PointF.Empty, typo);
                linkR = new RectangleF(26, 110, ls.Width + 8, ls.Height + 8);
                using (SolidBrush lb = new SolidBrush(hoverLink ? Look.LinkHi : Look.Link))
                    g.DrawString(lt, fLink, lb, linkR.X + 4, linkR.Y + 4, typo);
                if (hoverLink) using (Pen up = new Pen(Look.LinkHi, 1f)) g.DrawLine(up, linkR.X + 4, linkR.Bottom - 3, linkR.Right - 4, linkR.Bottom - 3);
                // the notes, from PLAY up: the status (with a bar while the game starts), then the setting's help
                int hi = hoverRow >= 0 ? hoverRow : keyRow;
                string t1 = hi >= 0 && hi < Rows.Count ? (Rows[hi].HelpNow != null ? Rows[hi].HelpNow() : Lang.T(Rows[hi].Help)) : Lang.T(IntroText);
                string t2 = status ?? Lang.T(IdleText);
                const float cw = 280;
                using (StringFormat wrap = new StringFormat(StringFormat.GenericTypographic))
                {
                    float h2 = g.MeasureString(t2, fCap, (int)cw, wrap).Height, h1 = g.MeasureString(t1, fCap, (int)cw, wrap).Height;
                    float y2 = BurstR.Y - 24 - (starting ? 18 : 0) - h2, y1 = y2 - 16 - h1;
                    using (SolidBrush b = new SolidBrush(Look.Text)) g.DrawString(t1, fCap, b, new RectangleF(30, y1, cw, h1 + 4), wrap);
                    using (SolidBrush b = new SolidBrush(Look.Dim)) g.DrawString(t2, fCap, b, new RectangleF(30, y2, cw, h2 + 4), wrap);
                    if (starting) Look.Bar(g, new RectangleF(30, y2 + h2 + 10, cw, 8), 1);
                }
                Look.Action(g, BurstR, Lang.T(starting ? "Starting..." : "Play"), fPlay, hoverBurst, pressBurst, !starting, false);
                using (SolidBrush lb = new SolidBrush(Look.Line)) g.FillRectangle(lb, LW - 1, 0, 1, H);
            }
            fgDirty = false;
        }

        // the right side: the page, the tabs, the settings, Reset, the window's two buttons
        void BuildPage()
        {
            using (Graphics g = Layer(ref page, pageDev.Size))
            {
                g.ScaleTransform(s, s);
                g.TranslateTransform(-LW, 0);
                g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit;
                using (SolidBrush pb = new SolidBrush(Look.Bg)) g.FillRectangle(pb, LW, 0, W - LW + 1, H);
                using (SolidBrush ib = new SolidBrush(Look.Text)) Lang.DrawFit(g, Lang.T("Your settings"), fHead, ib, RX0 - 1, 40, RX1 - RX0);
                DrawTabs(g);
                int hi = hoverRow >= 0 ? hoverRow : keyRow;
                for (int i = 0; i < MaxRows; i++) prevR[i] = RectangleF.Empty;
                int shown = Math.Min(Rows.Count, MaxRows);
                for (int i = 0; i < shown; i++) DrawRow(g, i, i == hi);
                DrawFooter(g);
                // minimize and close
                if (hoverMin) Look.Fill(g, MinR, 4, Look.CardHi);
                using (Pen wp = new Pen(hoverMin ? Look.Text : Look.Dim, 1.5f)) g.DrawLine(wp, MinR.X + 9, MinR.Y + 12, MinR.Right - 9, MinR.Y + 12);
                if (hoverClose) Look.Fill(g, CloseR, 4, Look.Red);
                using (Pen wp = new Pen(hoverClose ? Color.White : Look.Dim, 1.5f))
                {
                    float cx = CloseR.X + CloseR.Width / 2, cy = CloseR.Y + CloseR.Height / 2;
                    g.DrawLine(wp, cx - 5, cy - 5, cx + 5, cy + 5);
                    g.DrawLine(wp, cx + 5, cy - 5, cx - 5, cy + 5);
                }
            }
            pageDirty = false;
        }

        // the pages' tabs: as wide as their names, in rows that fill the page's width (laid out once: RowTop under them)
        void MakeTabs()
        {
            tabR = new RectangleF[pages.Count];
            using (Bitmap b = new Bitmap(1, 1))
            using (Graphics g = Graphics.FromImage(b))
            {
                float avail = RX1 - RX0 + 4, y = TabTop;
                int start = 0;
                while (start < pages.Count)
                {
                    float sum = 0;
                    int end = start;
                    List<float> w = new List<float>();
                    while (end < pages.Count)
                    {
                        float tw = g.MeasureString(Lang.T(pages[end].Name), fTab, PointF.Empty, typo).Width + 20;
                        if (end > start && sum + TabGap + tw > avail) break;
                        sum += (end > start ? TabGap : 0) + tw;
                        w.Add(tw);
                        end++;
                    }
                    float extra = (avail - sum) / (end - start), x = RX0 - 4;
                    for (int i = start; i < end; i++)
                    {
                        tabR[i] = new RectangleF(x, y, w[i - start] + extra, TabH);
                        x += tabR[i].Width + TabGap;
                    }
                    start = end;
                    y += TabH + TabGap;
                }
                RowTop = y + 10;
            }
        }

        void DrawTabs(Graphics g)
        {
            for (int i = 0; i < pages.Count; i++)
            {
                RectangleF r = tabR[i];
                bool on = i == pageNo, hov = i == hoverTab && !on;
                if (on || hov) Look.Fill(g, r, 6, on ? Look.CardHi : Look.Card);
                using (StringFormat sf = Look.Centred())
                using (SolidBrush tb = new SolidBrush(on || hov ? Look.Text : Look.Dim))
                    g.DrawString(Lang.T(pages[i].Name), fTab, tb, r, sf);
            }
        }

        void DrawFooter(Graphics g)
        {
            bool armed = resetArmed != DateTime.MinValue && DateTime.Now <= resetArmed;
            string rt = Lang.T(armed ? "Click again to reset" : "Reset page to defaults");
            if (pages[pageNo].GameOnly) { resetR = RectangleF.Empty; return; }
            SizeF rs = g.MeasureString(rt, fFoot, PointF.Empty, typo);
            resetR = new RectangleF(RX1 - rs.Width - 20, FootY - 2, rs.Width + 20, rs.Height + 12);
            Look.Fill(g, resetR, 6, armed ? Look.Red : hoverReset ? Look.CardHi : Look.Card);
            if (!armed) Look.Border(g, resetR, 6, Look.Line, 1f);
            using (SolidBrush tb = new SolidBrush(armed ? Color.White : hoverReset ? Look.Text : Look.Dim))
                g.DrawString(rt, fFoot, tb, resetR.X + 10, resetR.Y + 6, typo);
            using (SolidBrush mb = new SolidBrush(Look.Dim))
                Lang.DrawFit(g, Lang.T("Click: next value   Right click: back   Wheel: both"), fFoot, mb, RX0, FootY + 4, resetR.X - RX0 - 12);
        }

        void DrawRow(Graphics g, int i, bool hi)
        {
            LRow r = Rows[i];
            RectangleF rr = new RectangleF(RX0 - 6, RowTop + i * RowH, RX1 - RX0 + 12, RowH);
            float mid = rr.Y + RowH / 2 - 1;
            if (r.Heading)   // "Advanced", "Performance HUD": a sub-heading over a red rule
            {
                string ht = Lang.Upper(r.Label);
                SizeF hs = g.MeasureString(ht, fTab, PointF.Empty, typo);
                using (SolidBrush rb = new SolidBrush(Look.Dim)) g.DrawString(ht, fTab, rb, RX0, rr.Bottom - hs.Height - 4, typo);
                using (SolidBrush lb = new SolidBrush(Look.Line)) g.FillRectangle(lb, RX0 + hs.Width + 10, rr.Bottom - 4 - hs.Height / 2, RX1 - RX0 - hs.Width - 10, 1);
                return;
            }
            bool dim = r.GameOnly || (r.Dim != null && r.Dim());
            if (hi) Look.Fill(g, new RectangleF(rr.X, rr.Y + 1, rr.Width, rr.Height - 2), 5, Look.Card);
            string val = Lang.T(r.Value());
            SizeF ts = g.MeasureString(val, fPill, PointF.Empty, typo);
            using (SolidBrush ib = new SolidBrush(dim ? Look.Dim : Look.Text))
            {
                string lab = Lang.T(r.Label);
                SizeF ls = g.MeasureString(lab, fRow, PointF.Empty, typo);
                Lang.DrawFit(g, lab, fRow, ib, RX0, mid - ls.Height / 2, RX1 - 14 - ts.Width - 18 - 28 - RX0);
            }
            float pw = ts.Width + 18, ph = 20, px = RX1 - 14 - pw, py = mid - ph / 2 + 1;
            bool live = hi && !r.Info && !dim;
            Color pbg = pressRow == i ? Look.RedDown : live ? Look.Red : hi ? Look.CardHi : Look.Card;
            Color pfg = live ? Color.White : dim ? Look.Dim : Look.Text;
            Look.Fill(g, new RectangleF(px, py, pw, ph), 5, pbg);
            using (SolidBrush b = new SolidBrush(pfg)) g.DrawString(val, fPill, b, px + 9, py + (ph - ts.Height) / 2, typo);
            float left = px;
            if (hi && r.Step != null && Live(i))
            {
                using (SolidBrush ab = new SolidBrush(hoverPrev ? Look.Text : Look.Dim))
                    g.FillPolygon(ab, new PointF[] { new PointF(left - 6, mid - 4), new PointF(left - 6, mid + 6), new PointF(left - 12, mid + 1) });
                using (SolidBrush ab = new SolidBrush(!hoverPrev && hoverRow == i ? Look.Text : Look.Dim))
                    g.FillPolygon(ab, new PointF[] { new PointF(RX1 - 8, mid - 4), new PointF(RX1 - 8, mid + 6), new PointF(RX1 - 2, mid + 1) });
                prevR[i] = new RectangleF(left - 18, rr.Y, 16, RowH);
            }
            if (!hi) using (SolidBrush lb = new SolidBrush(Color.FromArgb(110, Look.Line))) g.FillRectangle(lb, RX0, rr.Bottom - 1, RX1 - RX0, 1);
        }

        protected override void Dispose(bool disposing)
        {
            if (disposing)
            {
                tick.Dispose();
                Swap(ref fg, null); Swap(ref page, null);
                if (playProc != null) playProc.Dispose();
            }
            base.Dispose(disposing);
        }
    }
}
