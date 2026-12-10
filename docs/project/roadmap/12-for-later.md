# 12 For later, not planned

Details of ROADMAP 12, work kept in view with no time set (2026-12-05, the user); the board with every step's status: [ROADMAP.md](../../../ROADMAP.md).

## 12.1 Pre-public scrub

Pre-public scrub (user 2026-12-05; plan 2026-12-06): one repository, `pickup-express` (private until there is a web version), with a curated copy of the development history: every commit kept (but those left empty) and re-signed, minus personal data, machine details, the research about the release and its companies, and game-derived material (decompiler output, recordings); old step numbers in commit messages renamed, cited commit hashes mapped. The private material moves to a git-ignored local repository (`private/`). (Was 8.5, before that 8.7; moved 2026-12-05.) It is the last part of the final goal: the public repository

## 12.1.2 The tracked tree public-clean

docs, ROADMAP, code and tool comments generalized; `docs/project/distribution.md` (the distribution plan); a public `CLAUDE.md`, the machine-specific part in a git-ignored `CLAUDE.local.md` — 8a96981

## 12.1.3 The curate tool

The curate tool (`private/scrub/`): rebuilds every commit without the private paths, with text and section rules, mapped hashes and message overrides, signed again — in `private/` (not in this repository): 289 of 296 commits kept, the head equal to the development head, every commit signed and verified

## 12.1.5 The audit at zero over every blob, message and path

the curated head equal to the development head minus the dropped paths: the signed build of 3d884bf passes `private/scrub/check.py` (audit, head, hash references, 291 signatures, authors and dates); run again on the last commit before the push

## 12.1.7 `nivaldomcj/pickup-express` created

`nivaldomcj/pickup-express` created (private) and pushed; the working copy swapped at the same path — 2026-12-07, `main` at 7f11026 (295 commits, every one signed; no tags); the build, the disc checks and the replay check pass in the new working copy

## 12.2 Distribution plan

Distribution plan (user 2026-12-06, docs/project/distribution.md): public = our code, docs, tools and a GitHub Pages web version (nivaldomcj.github.io/pickup-express, 10.7 + 11.11); never the game's assets, text (.lang, string tables), exe/dlls, analysis/ or captures/pxrec. The player brings an ISO, CUE/BIN, CloneCD image or the physical disc. README and page get the user's wording with DuckDuckGo search links (`"pickup express" site:archive.org`, `site:myabandonware.com`); if anyone complains, the line goes. After 12.1. Still open: asking the rights holders for permission
