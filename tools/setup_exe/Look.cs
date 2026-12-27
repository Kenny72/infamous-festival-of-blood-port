// Look.cs -- the plain look shared by the launcher (Launcher.cs, class LauncherView) and the Setup wizard
// (SetupWizard.cs, class MainForm): the palette, the fonts, the rounded buttons, the progress bar, the sidebar with the
// game's name, its notes and the main button. Flat and dark, one accent (red) for the main action; no pictures.
// Everything is drawn with GDI+ in "design pixels" (the caller's Graphics carries the DPI scale). Font: Noto Sans
// (SIL OFL, assets/fonts), embedded by build.cmd (class Fonts), so Wine/Proton and every Windows edition look the same.
// C# 5 (build.cmd), as SetupWizard.cs.

using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Text;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace Inf2Setup
{
    static class Look
    {
        public static readonly Color Side = Color.FromArgb(16, 17, 20);        // the sidebar
        public static readonly Color Bg = Color.FromArgb(25, 26, 30);          // the page
        public static readonly Color Card = Color.FromArgb(36, 38, 44);        // a value, a secondary button
        public static readonly Color CardHi = Color.FromArgb(48, 51, 58);      // the same under the pointer
        public static readonly Color Line = Color.FromArgb(62, 65, 74);        // borders, rules, the bar's track
        public static readonly Color Text = Color.FromArgb(236, 237, 240);
        public static readonly Color Dim = Color.FromArgb(162, 166, 176);      // quiet text (7:1 on Bg)
        public static readonly Color Red = Color.FromArgb(188, 38, 34);        // the main action (white text 5.9:1)
        public static readonly Color RedHot = Color.FromArgb(208, 50, 44);
        public static readonly Color RedDown = Color.FromArgb(156, 28, 26);
        public static readonly Color Link = Color.FromArgb(126, 172, 255);
        public static readonly Color LinkHi = Color.FromArgb(170, 200, 255);
        public static readonly Color Good = Color.FromArgb(104, 204, 138);
        public static readonly Color Amber = Color.FromArgb(232, 180, 92);
        public static readonly Color Bad = Color.FromArgb(255, 128, 116);
        public static readonly Color Off = Color.FromArgb(70, 72, 80);         // a button that can't be pressed
        public static readonly Color Log = Color.FromArgb(12, 13, 15);

        public const string Name = "Festival of Blood";

        public static FontFamily Family(string name)
        {
            try { return new FontFamily(name); } catch (Exception) { return FontFamily.GenericSansSerif; }
        }

        public static GraphicsPath Round(RectangleF r, float radius)
        {
            GraphicsPath p = new GraphicsPath();
            float d = Math.Min(radius * 2, Math.Min(r.Width, r.Height));
            if (d <= 1) { p.AddRectangle(r); return p; }
            p.AddArc(r.X, r.Y, d, d, 180, 90);
            p.AddArc(r.Right - d, r.Y, d, d, 270, 90);
            p.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90);
            p.AddArc(r.X, r.Bottom - d, d, d, 90, 90);
            p.CloseFigure();
            return p;
        }

        public static void Fill(Graphics g, RectangleF r, float radius, Color c)
        {
            using (GraphicsPath p = Round(r, radius))
            using (SolidBrush b = new SolidBrush(c)) g.FillPath(b, p);
        }

        public static void Border(Graphics g, RectangleF r, float radius, Color c, float w)
        {
            RectangleF i = new RectangleF(r.X + w / 2, r.Y + w / 2, r.Width - w, r.Height - w);
            using (GraphicsPath p = Round(i, radius))
            using (Pen pen = new Pen(c, w)) g.DrawPath(pen, p);
        }

        // the main button (Install, Play, Try again): red, rounded, its word centred; focus: a thin light ring inside
        public static void Action(Graphics g, RectangleF r, string word, Font f, bool hover, bool press, bool enabled, bool focus)
        {
            Fill(g, r, 8, !enabled ? Off : press ? RedDown : hover ? RedHot : Red);
            if (focus) Border(g, RectangleF.Inflate(r, -4, -4), 5, Color.FromArgb(150, 255, 255, 255), 1.5f);
            float tw = g.MeasureString(word ?? "", f, PointF.Empty, StringFormat.GenericTypographic).Width, fit = r.Width - 20;
            Font fs = tw > fit ? new Font(f.FontFamily, f.Size * Math.Max(0.6f, fit / tw), f.Style, f.Unit) : null;
            using (StringFormat sf = Centred())
            using (SolidBrush b = new SolidBrush(enabled ? Color.White : Dim))
                g.DrawString(word ?? "", fs ?? f, b, r, sf);
            if (fs != null) fs.Dispose();
        }

        // the progress bar: a rounded track, the done part in red
        public static void Bar(Graphics g, RectangleF bar, double frac)
        {
            frac = Math.Max(0, Math.Min(1, frac));
            float rad = bar.Height / 2;
            Fill(g, bar, rad, Line);
            if (frac > 0)
            {
                RectangleF done = new RectangleF(bar.X, bar.Y, Math.Max(bar.Height, (float)(bar.Width * frac)), bar.Height);
                Fill(g, done, rad, Red);
            }
        }

        // the game's name and the window's purpose, top left of the sidebar
        public static void Title(Graphics g, float x, float y, string sub, Font head, Font body)
        {
            using (SolidBrush tb = new SolidBrush(Text)) g.DrawString(Name, head, tb, x, y, StringFormat.GenericTypographic);
            if (string.IsNullOrEmpty(sub)) return;
            float h = g.MeasureString(Name, head, PointF.Empty, StringFormat.GenericTypographic).Height;
            using (SolidBrush db = new SolidBrush(Dim)) g.DrawString(Lang.T(sub), body, db, x + 1, y + h + 6, StringFormat.GenericTypographic);
        }

        public static StringFormat Centred()
        {
            StringFormat sf = new StringFormat(StringFormat.GenericTypographic);
            sf.Alignment = StringAlignment.Center; sf.LineAlignment = StringAlignment.Center;
            sf.FormatFlags |= StringFormatFlags.NoWrap;
            return sf;
        }
    }

    // The font, carried inside Setup.exe (build.cmd embeds it from assets/fonts; SIL Open Font License, see
    // assets/fonts/README.md) so the look never depends on what the PC has installed: Noto Sans (Regular and Bold) for
    // the text, Noto Sans SemiBold for headings and buttons. Each file is added twice: to a PrivateFontCollection for
    // GDI+ (Graphics.DrawString) and with AddFontMemResourceEx for GDI (TextRenderer, the standard controls). A font
    // missing from the exe falls back to Segoe UI.
    static class Fonts
    {
        static readonly string[] Files = { "NotoSans-Regular.ttf", "NotoSans-Bold.ttf", "NotoSans-SemiBold.ttf" };
        // one collection per family: GDI+ loses families when several share one collection loaded from memory.
        // SemiBold is a family of its own ("Noto Sans SemiBold"); Regular and Bold are one ("Noto Sans").
        static System.Collections.Generic.Dictionary<string, PrivateFontCollection> pfc;
        static FontFamily body, head, mono;

        [DllImport("gdi32.dll")]
        static extern IntPtr AddFontMemResourceEx(IntPtr data, uint len, IntPtr reserved, ref uint fonts);

        public static FontFamily Body { get { Load(); return Cjk() ? cjkBody : body; } }
        public static FontFamily Head { get { Load(); return Cjk() ? cjkHead : head; } }
        public static FontFamily Ui { get { return Body; } }
        public static FontFamily Latin { get { Load(); return body; } }
        public static FontFamily LatinHead { get { Load(); return head; } }   // the game's name

        // Korean, Japanese and Chinese: Windows' own fonts (every Windows 10 and 11 has them), its bold for headings
        static FontFamily cjkBody, cjkHead;
        static int cjkFor = -1;
        static bool Cjk()
        {
            if (!Lang.Cjk) return false;
            if (cjkFor != Lang.Cur)
            {
                string n = Lang.Code == "ko" ? "Malgun Gothic" : Lang.Code == "ja" ? "Yu Gothic UI" : "Microsoft YaHei UI";
                cjkBody = Look.Family(n); cjkHead = Look.Family(Lang.Code == "ja" ? "Yu Gothic UI Semibold" : n);
                cjkFor = Lang.Cur;
            }
            return true;
        }
        public static FontFamily Mono { get { Load(); return mono; } }

        // A Font in pixels; a style the family can't give falls back to Regular instead of throwing.
        public static Font Px(FontFamily f, float px, FontStyle st)
        {
            if (cjkHead != null && ReferenceEquals(f, cjkHead)) st = FontStyle.Bold;
            if (!f.IsStyleAvailable(st)) st = FontStyle.Regular;
            return new Font(f, px, st, GraphicsUnit.Pixel);
        }

        static void Load()
        {
            if (pfc != null) return;
            pfc = new System.Collections.Generic.Dictionary<string, PrivateFontCollection>();
            System.Reflection.Assembly a = typeof(Fonts).Assembly;
            foreach (string n in Files)
            {
                try
                {
                    using (System.IO.Stream s = a.GetManifestResourceStream(n))
                    {
                        if (s == null) continue;
                        byte[] b = new byte[s.Length];
                        int got = 0;
                        while (got < b.Length) { int r = s.Read(b, got, b.Length - got); if (r <= 0) break; got += r; }
                        IntPtr p = Marshal.AllocCoTaskMem(b.Length);   // never freed: both font lists keep using it
                        Marshal.Copy(b, 0, p, b.Length);
                        string fam = n.Contains("SemiBold") ? "semi" : "sans";
                        PrivateFontCollection c;
                        if (!pfc.TryGetValue(fam, out c)) { c = new PrivateFontCollection(); pfc[fam] = c; }
                        c.AddMemoryFont(p, b.Length);
                        uint count = 0;
                        AddFontMemResourceEx(p, (uint)b.Length, IntPtr.Zero, ref count);
                    }
                }
                catch (Exception) { }
            }
            body = Pick("Segoe UI", "Noto Sans");
            head = Pick("Segoe UI Semibold", "Noto Sans SemiBold", "Noto Sans Semibold");
            mono = Look.Family("Consolas");
            if (mono.Equals(FontFamily.GenericSansSerif)) mono = FontFamily.GenericMonospace;
        }

        static FontFamily Pick(string windows, params string[] mine)
        {
            foreach (string m in mine)
                foreach (PrivateFontCollection c in pfc.Values)
                    foreach (FontFamily f in c.Families)
                        if (string.Equals(f.Name, m, StringComparison.OrdinalIgnoreCase)) return f;
            return Look.Family(windows);
        }
    }

    // ------------------------------------------------------------------ the Setup wizard's sidebar and its controls

    // The wizard's left side (MainForm): the game's name, what this window is for, a rule at its right edge. Its
    // children (the notes, the main button) sit on it with its colour.
    sealed class SidePanel : Control, ITranslated
    {
        readonly float s;
        Font fHead, fSub;
        string sub = "PC port setup";

        public SidePanel(float scale)
        {
            s = scale;
            SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.ResizeRedraw, true);
            SetStyle(ControlStyles.Selectable, false);
            TabStop = false;
            BackColor = Look.Side;
            LangChanged();
        }

        public void LangChanged()
        {
            if (fHead == null) fHead = Fonts.Px(Fonts.LatinHead, 28f * s, FontStyle.Regular);   // the game's name: always the same
            if (fSub != null) fSub.Dispose();
            fSub = Fonts.Px(Fonts.Body, 15f * s, FontStyle.Regular);
            Invalidate();
        }

        public string Sub { get { return sub; } set { if (sub != value) { sub = value; Invalidate(); } } }

        protected override void OnPaint(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.Clear(Look.Side);
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit;
            Look.Title(g, 30 * s, 34 * s, sub, fHead, fSub);
            using (SolidBrush lb = new SolidBrush(Look.Line)) g.FillRectangle(lb, Width - Math.Max(1, (int)Math.Round(s)), 0, Math.Max(1, (int)Math.Round(s)), Height);
        }

        protected override void Dispose(bool disposing)
        {
            if (disposing) { fHead.Dispose(); fSub.Dispose(); }
            base.Dispose(disposing);
        }
    }

    // A note in the sidebar: the narration (quiet text) or the work's step with the progress bar under it. Trouble
    // (ForeColor == Theme.Bad): the text in red with a red rule at its left. It sizes its own height to the text; the
    // owner places it. A Bar given to it sits along its foot while the bar is Running.
    sealed class NoteBox : Control, ITranslated
    {
        readonly float s;
        readonly bool main;
        Font fNote;
        Bar bar;
        public event EventHandler Resized;

        // main: the work's note (normal text, with the bar); else the narration (quiet text)
        public NoteBox(float scale, bool main)
        {
            s = scale; this.main = main;
            SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.ResizeRedraw, true);
            SetStyle(ControlStyles.Selectable, false);
            TabStop = false;
            BackColor = Look.Side;
            fNote = Fonts.Px(Fonts.Body, 14f * s, FontStyle.Regular);
        }

        string en = "";
        public override string Text { get { return base.Text; } set { en = value ?? ""; base.Text = Lang.T(en); } }
        public void LangChanged()
        {
            fNote.Dispose();
            fNote = Fonts.Px(Fonts.Body, 14f * s, FontStyle.Regular);
            Text = en;
            Fit();
        }

        public void Hold(Bar b)
        {
            bar = b;
            Controls.Add(b);
            b.RunningChanged += delegate { Fit(); };
        }

        bool BarOn { get { return bar != null && bar.Running; } }
        bool Trouble { get { return ForeColor == Theme.Bad; } }
        int Indent { get { return Trouble ? (int)(12 * s) : 0; } }

        protected override void OnTextChanged(EventArgs e) { base.OnTextChanged(e); Fit(); Invalidate(); }
        protected override void OnForeColorChanged(EventArgs e) { base.OnForeColorChanged(e); Fit(); Invalidate(); }

        const TextFormatFlags Wrap = TextFormatFlags.WordBreak | TextFormatFlags.NoPrefix | TextFormatFlags.TextBoxControl;

        // the height for the text at this width (device px)
        public void Fit()
        {
            int w = Math.Max(10, Width - Indent);
            int th = string.IsNullOrEmpty(Text) ? 0 : TextRenderer.MeasureText(Text, fNote, new Size(w, 0), Wrap).Height;
            int bh = (int)Math.Round(8 * s), gap = th > 0 ? (int)Math.Round(10 * s) : 0;
            if (bar != null) bar.Bounds = new Rectangle(0, th + gap, Width, bh);
            int h = th + (BarOn ? gap + bh : 0);
            if (h != Height) { Height = h; if (Resized != null) Resized(this, EventArgs.Empty); }
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.Clear(Look.Side);
            if (string.IsNullOrEmpty(Text)) return;
            Color fg = Trouble ? Look.Bad : main ? Look.Text : Look.Dim;
            int th = TextRenderer.MeasureText(Text, fNote, new Size(Math.Max(10, Width - Indent), 0), Wrap).Height;
            if (Trouble) using (SolidBrush rb = new SolidBrush(Look.Red)) g.FillRectangle(rb, 0, 0, Math.Max(2, (int)(3 * s)), th);
            TextRenderer.DrawText(g, Text, fNote, new Rectangle(Indent, 0, Width - Indent, th), fg, Wrap);
        }

        protected override void Dispose(bool disposing)
        {
            if (disposing) fNote.Dispose();
            base.Dispose(disposing);
        }
    }

    // The main action (Install, Update, Play, Try again): a red rounded button, still a real Button (Enter, the
    // keyboard, screen readers).
    sealed class ActionBtn : Button, ITranslated
    {
        readonly float s;
        Font fWord;
        bool hover, down;

        public ActionBtn(float scale)
        {
            s = scale;
            SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.ResizeRedraw, true);
            FlatStyle = FlatStyle.Flat; FlatAppearance.BorderSize = 0; UseVisualStyleBackColor = false;
            UseMnemonic = false; Cursor = Cursors.Hand;
            fWord = Fonts.Px(Fonts.Head, 18f * s, FontStyle.Regular);
        }

        string en = "";
        public override string Text { get { return base.Text; } set { en = value ?? ""; base.Text = Lang.T(en); } }
        public void LangChanged()
        {
            fWord.Dispose();
            fWord = Fonts.Px(Fonts.Head, 18f * s, FontStyle.Regular);
            Text = en;
            Invalidate();
        }

        protected override void OnMouseEnter(EventArgs e) { hover = true; Invalidate(); base.OnMouseEnter(e); }
        protected override void OnMouseLeave(EventArgs e) { hover = false; down = false; Invalidate(); base.OnMouseLeave(e); }
        protected override void OnMouseDown(MouseEventArgs e) { if (e.Button == MouseButtons.Left) { down = true; Invalidate(); } base.OnMouseDown(e); }
        protected override void OnMouseUp(MouseEventArgs e) { down = false; Invalidate(); base.OnMouseUp(e); }
        protected override void OnEnabledChanged(EventArgs e) { Invalidate(); base.OnEnabledChanged(e); }
        protected override void OnTextChanged(EventArgs e) { Invalidate(); base.OnTextChanged(e); }
        protected override void OnGotFocus(EventArgs e) { Invalidate(); base.OnGotFocus(e); }
        protected override void OnLostFocus(EventArgs e) { Invalidate(); base.OnLostFocus(e); }

        protected override void OnPaint(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.Clear(Parent != null ? Parent.BackColor : Look.Side);
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit;
            Look.Action(g, new RectangleF(0.5f, 0.5f, Width - 1, Height - 1), Text, fWord, hover && Enabled, down && Enabled, Enabled,
                        Focused && ShowFocusCues);
        }

        protected override void Dispose(bool disposing)
        {
            if (disposing) fWord.Dispose();
            base.Dispose(disposing);
        }
    }

    // A check box: a rounded square, red with a white tick when on.
    sealed class CheckRow : CheckBox, ITranslated
    {
        bool hover;
        string en = "";
        public override string Text { get { return base.Text; } set { en = value ?? ""; base.Text = Lang.T(en); } }
        public void LangChanged() { Text = en; }

        public CheckRow()
        {
            SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.ResizeRedraw, true);
            UseMnemonic = false; Cursor = Cursors.Hand;
        }

        int Box { get { return Theme.S(18); } }

        public override Size GetPreferredSize(Size proposed)
        {
            Size t = TextRenderer.MeasureText(Text, Font, Size.Empty, TextFormatFlags.NoPrefix | TextFormatFlags.SingleLine);
            return new Size(Box + Theme.S(10) + t.Width + Theme.S(4), Math.Max(Box + Theme.S(4), t.Height + Theme.S(4)));
        }

        protected override void OnMouseEnter(EventArgs e) { hover = true; Invalidate(); base.OnMouseEnter(e); }
        protected override void OnMouseLeave(EventArgs e) { hover = false; Invalidate(); base.OnMouseLeave(e); }
        protected override void OnCheckedChanged(EventArgs e) { Invalidate(); base.OnCheckedChanged(e); }
        protected override void OnGotFocus(EventArgs e) { Invalidate(); base.OnGotFocus(e); }
        protected override void OnLostFocus(EventArgs e) { Invalidate(); base.OnLostFocus(e); }

        protected override void OnPaint(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.Clear(BackColor.A == 255 ? BackColor : Parent != null ? Parent.BackColor : Theme.Bg);
            g.SmoothingMode = SmoothingMode.AntiAlias;
            int b = Box;
            float k = Theme.Scale;
            RectangleF r = new RectangleF(1, (Height - b) / 2f, b - 2, b - 2);
            if (Checked) Look.Fill(g, r, 4 * k, Enabled ? (hover ? Look.RedHot : Look.Red) : Look.Off);
            else
            {
                Look.Fill(g, r, 4 * k, hover && Enabled ? Look.CardHi : Look.Card);
                Look.Border(g, r, 4 * k, Look.Line, Math.Max(1f, 1.5f * k));
            }
            if (Checked)
                using (Pen tick = new Pen(Color.White, Math.Max(1.5f, 2f * k)) { StartCap = LineCap.Round, EndCap = LineCap.Round, LineJoin = LineJoin.Round })
                    g.DrawLines(tick, new PointF[] { new PointF(r.X + r.Width * 0.24f, r.Y + r.Height * 0.52f),
                                                     new PointF(r.X + r.Width * 0.43f, r.Y + r.Height * 0.72f),
                                                     new PointF(r.X + r.Width * 0.78f, r.Y + r.Height * 0.30f) });
            Rectangle tr = new Rectangle(b + Theme.S(10), 0, Width - b - Theme.S(10), Height);
            TextRenderer.DrawText(g, Text, Font, tr, Enabled ? ForeColor : Look.Dim,
                TextFormatFlags.VerticalCenter | TextFormatFlags.Left | TextFormatFlags.NoPrefix | TextFormatFlags.SingleLine);
            if (Focused && ShowFocusCues)
            {
                Size ts = TextRenderer.MeasureText(Text, Font, Size.Empty, TextFormatFlags.NoPrefix | TextFormatFlags.SingleLine);
                using (Pen fp = new Pen(Look.Dim, 1f) { DashStyle = DashStyle.Dot })
                    g.DrawRectangle(fp, tr.X - 2, (Height - ts.Height) / 2 - 1, ts.Width + 3, ts.Height + 1);
            }
        }
    }
}
