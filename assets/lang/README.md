# Languages

The words of the game's F2 menu, of Setup and of the launcher (and of the Linux installer, at the end of each file), in the
languages other than English. One plain text file
(UTF-8) each:

| File | Language |
|---|---|
| `fr.txt` | French |
| `de.txt` | German |
| `it.txt` | Italian |
| `es-es.txt` | Spanish (Spain) |
| `es-419.txt` | Spanish (Latin America) |
| `pt-pt.txt` | Portuguese (Portugal) |
| `pt-br.txt` | Portuguese (Brazil) |
| `nl.txt` | Dutch |
| `pl.txt` | Polish |
| `ru.txt` | Russian |
| `ko.txt` | Korean |
| `ja.txt` | Japanese |
| `zh-s.txt` | Chinese (Simplified) |

They were made by a machine. Corrections from people who speak the language are very welcome, as a GitHub issue or a pull
request.

## The format

```
= Frame rate cap
Limite d'images par seconde
```

- A line that starts with `=` is the English text, exactly as the program has it. The line under it is the translation.
  Change only the translation.
- `{0}`, `{1}`... stand for something the program fills in (a number, a name). Keep each of them; their order may change.
- `\n` is a new line.
- Lines that start with `#` are notes.
- A text that is missing is shown in English.
- Names of buttons in the PS3's own words, technical names (V-Sync, SMAA, FSR 1) and file names stay as they are.

`checked: no` at the top of a file makes the menu and Setup say that the language is a machine translation. Once a person
who speaks it has gone over every line, `checked: yes` takes that notice away.

## Trying a change

The game and the launcher read these files when they start (`PS3_MENU_LANG_DIR` names another folder for the game), so a
change shows after a restart. Setup.exe also carries a copy inside itself, for the moment before anything is downloaded:
`tools/setup_exe/build.cmd` puts it there.

Korean, Japanese and Chinese: the F2 menu's fonts (`assets/fonts/NotoSansCJK`) hold only the characters these files use. A
new character needs them made again with `tools/lang_fonts.py`; `tools/lang_fonts.py --check` says whether one is missing.
