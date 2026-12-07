# `.lang` UI strings and `.spn` sponsor links

## `.lang`

One file per language at the disc root: `swedish.lang` (PUE1), `english.lang` +
`swedish.lang` (PUE2), `portuguese.lang` (PT-BR). Tool: `tools/lang.py`.

**Format.** Latin-1 text, CRLF, one entry per line:

```
STRING_NEW_GAME		= Novo jogo
STRING_CREDITS_LIST		= Pickup Express\n___________________\n\nCopyright (c) 1999-2002 UDS\n...
```

**How the game reads it** (`Pickup.exe` `FUN_004118e0`, PT-BR): `fgets` lines of up to
4,094 bytes; strip CR/LF; split at the first `=`; trim spaces and tabs around key
and value; match the key **case-insensitively** against a table compiled into the
exe of `{u32 id, char* name}` pairs (PT-BR: 131 entries at `0x441558`, IDs 0–130 in
table order). Unknown keys are ignored; a repeated key replaces the earlier one.
The value is stored raw: `\n` stays a backslash and an `n` (expanded later by the
text code; not traced). Strings live in a linked list on the game object
(`+0x12c4`); `FUN_00411b50(list, id)` returns the value or `"<Error>"`.

The file name is `<language>.lang`, built in `FUN_00412490`.

**IDs are not stable across versions** (the same key has ID 90 in PUE1/PUE2 and 92
in PT-BR); our port must use the key names.

| Disc | Exe IDs | File keys | Missing in file (shows `<Error>`) | Ignored keys in file |
|---|---|---|---|---|
| PUE1 `swedish` | 124 | 124 | `STRING_PRESS_ENTER_DO_DOWNLOAD_VEHICLE` | `…_TO_DOWNLOAD_VEHICLE` |
| PUE2 `english` | 128 | 124 | the same, plus `SEND_HISCORE`, `ASK_SEND`, `URL_GLOBALFUN`, `DECLINE_INTERNET` | `…_TO_DOWNLOAD_VEHICLE` |
| PUE2 `swedish` | 128 | 130 | `STRING_PRESS_ENTER_DO_DOWNLOAD_VEHICLE` | `…_TO_DOWNLOAD_VEHICLE`, `CONNECT_GLOBALFUN`, `URL_MAIN_GLOBALFUN` |
| PT-BR `portuguese` | 131 | 133 | `STRING_PRESS_ENTER_DO_DOWNLOAD_VEHICLE` | `…_TO_DOWNLOAD_VEHICLE`, `CONNECT_GLOBALFUN`, `URL_MAIN_GLOBALFUN` |

**An original bug in every release:** the exe looks up
`STRING_PRESS_ENTER_DO_DOWNLOAD_VEHICLE` ("DO") but every language file defines
`STRING_PRESS_ENTER_TO_DOWNLOAD_VEHICLE` ("TO"), so that prompt shows `<Error>`
(where it appears in the UI: not traced).

Key order: each release appends its new keys at the end (PUE1's file is a prefix of
PT-BR's), except PUE2 `swedish`. The first key, `STRING_MOTOR_MANIA` = "PickUp
Express", is apparently the working title. The PT-BR credits say "Version 1.4,
Copyright (c) 1999-2002 UDS".

```sh
python3 -I tools/lang.py dump <file.lang>
python3 -I tools/lang.py check <file.lang> <Pickup.exe>   # finds the exe's table itself
```

## `.spn` (PT-BR only)

`Sponsors\<name>.spn` next to `Sponsors\<name>.gti` (the logo). One line, no newline:
`Open: <url>` (e.g. `Open: www.bobs.com.br`). `Pickup.exe` lists `Sponsors\*.gti`
("Added Sponsor: %s") and reads `Sponsors\%s.spn`; the menu entry
`STRING_SPONSORS` opens the URL (how: not traced). 12 files: agora, amd, beta
(Beto Carrero), bobs, globalfun, gugu, monkey, ofuxico, panamericano, sbt, shell,
variglog; URLs in [../archives.md](../original/archives.md).
