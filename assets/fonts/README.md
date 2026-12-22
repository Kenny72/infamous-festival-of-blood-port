# Fonts

Open fonts the port carries, so Setup, the launcher and the F2 menu look the same on every Windows edition, under
Wine/Proton and on Linux. Each folder holds the font files and their license (`OFL.txt`, SIL Open Font License 1.1).
The fonts are unmodified copies from their official sources; they are not the game's.

| Folder | Font | Version | Used by | Source |
|---|---|---|---|---|
| `NotoSans/` | Noto Sans Regular, SemiBold, Bold (unhinted) | 2.015 | Setup and the launcher; the F2 menu (Latin, Latin Extended, Greek, Cyrillic) | [notofonts.github.io `fonts/NotoSans/unhinted/ttf`](https://github.com/notofonts/notofonts.github.io/tree/main/fonts/NotoSans/unhinted/ttf) (project: [notofonts/latin-greek-cyrillic](https://github.com/notofonts/latin-greek-cyrillic)) |

Setup.exe carries Noto Sans inside itself (`tools/setup_exe/build.cmd` embeds the three files).
The game looks for `assets/fonts/NotoSans` beside its program or up to four folders above it (`PS3_FONTS_DIR`
overrides); without it, it uses the PC's own fonts as before.
