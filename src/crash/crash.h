// The crash log (ROADMAP 10.10): when pux-game crashes, a report written to
// <folder>/crash-<UTC date and time>.log, and a message saying where it is.
//
// The report holds the header the program gives (its build, release, system),
// the fault (the signal or Windows exception, its address, the program
// counter), the stack (each frame's function by name, from the program's own
// symbol table, and its module + offset), the reason a fatal error noted, and
// the game's last log lines. Nothing else about the machine: modules by their
// file names, no paths.
//
// install() does every allocation and file read; the handler only formats into
// static buffers and writes (open, write, fsync), as a signal handler may.
// Linux, macOS: sigaction on an alternate stack (a stack overflow still gets its
// report). Windows: the unhandled-exception filter, and SIGABRT for abort().
// The web build: install() does nothing (no signals; web/pux.js reports a trap).
// docs/port/crash-log.md.
#pragma once

namespace pux::crash {

// After the report is written: path is the file (UTF-8). For the program's
// message box; called inside the handler, so last, and the report never
// depends on it.
using After = void (*)(const char* path);

// header: lines written first in every report ("PickUp Express v0.7.0\n...").
// folder: where reports go (UTF-8; made at the first report, its parent now).
void install(const char* folder, const char* header, After after = nullptr);

// One line of the game's log, kept in a ring of the last 64 (fixed buffers,
// no allocation; any thread).
void line(const char* text);

// A fatal error's reason, written in the report ("arena: out of memory").
void note(const char* text);

// The folder install() was given, as the reports' paths start (tests).
const char* folder();

}  // namespace pux::crash
