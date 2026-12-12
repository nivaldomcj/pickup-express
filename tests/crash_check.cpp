// pux-crash-check [<scratch folder>]: the crash log (src/crash, ROADMAP 10.10)
// without a disc. The program starts itself again once per case, as a child
// that installs the handler into <folder>/<case>, logs 70 lines, and crashes:
//   segv      a write through a null pointer, in fault_here()
//   fail      a fatal error of the native layer (its reason noted), abort()
//   overflow  a stack overflow (the handler on its own stack)
//   trap      __builtin_trap() (SIGILL on x86-64, SIGTRAP on arm64)
// The parent checks each child died of it, wrote exactly one report, and that
// the report holds the build, the fault, a stack with names, the reason and
// the last 64 lines in order; and that the program's message hook ran.
// Default folder: crash-check beside the current folder's.
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#if !defined(_WIN32)
#include <sys/wait.h>
#endif

#include "cc/native/platform.h"
#include "crash/crash.h"
#include "version/version.h"

namespace fs = std::filesystem;

namespace {

int failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++failures;
}

char g_after_file[1200];
void after(const char*) {
    if (std::FILE* f = std::fopen(g_after_file, "w")) std::fputs("the hook ran\n", f), std::fclose(f);
}

#if defined(__clang__) || defined(__GNUC__)
#define NOINLINE __attribute__((noinline))
#else
#define NOINLINE
#endif

NOINLINE void fault_here() {
    volatile int* volatile p = nullptr;
    *p = 1;
}
NOINLINE void trap_here() { __builtin_trap(); }
std::atomic<int> g_depth{0};
#if defined(__clang__)
#pragma clang diagnostic ignored "-Winfinite-recursion"
#endif
NOINLINE int deep(int n) {
    volatile char pad[4096];
    pad[0] = char(n);
    g_depth = n;
    return deep(n + 1) + pad[0];
}

NOINLINE int child(const char* mode, const char* folder) {
    std::snprintf(g_after_file, sizeof g_after_file, "%s/after.txt", folder);
    std::string header = std::string("PickUp Express ") + pux::version() + " crash report\nthe crash check: " + mode + "\n";
    pux::crash::install(folder, header.c_str(), after);
    pux::cc::native::set_fail_hook(pux::crash::note);
    for (int i = 1; i <= 70; ++i) pux::crash::line(("line " + std::to_string(i)).c_str());
    if (!std::strcmp(mode, "segv")) fault_here();
    if (!std::strcmp(mode, "fail")) pux::cc::native::fail("arena: the check's fatal error %d", 42);
    if (!std::strcmp(mode, "overflow")) return deep(0);
    if (!std::strcmp(mode, "trap")) trap_here();
    return 0;  // not crashed: the parent sees exit 0
}

std::string read(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

bool any_of(const std::string& text, std::initializer_list<const char*> words) {
    for (const char* w : words)
        if (text.find(w) != std::string::npos) return true;
    return false;
}

void run_case(const std::string& self, const fs::path& root, const char* mode) {
    const fs::path dir = root / mode;
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    std::string cmd = "exec \"" + self + "\" --child " + mode + " \"" + dir.string() + "\"";
#if defined(_WIN32)
    cmd = "\"" + cmd.substr(5) + "\"";  // no exec; cmd.exe keeps the inner quotes
#else
    cmd += " 2>/dev/null";
#endif
    const int status = std::system(cmd.c_str());
#if defined(_WIN32)
    check(status != 0, std::string(mode) + ": the child did not exit normally (exit " + std::to_string(status) + ")");
#else
    check(status != -1 && WIFSIGNALED(status), std::string(mode) + ": the child died of a signal (" +
                                                   (WIFSIGNALED(status) ? std::to_string(WTERMSIG(status)) : "none") + ")");
#endif
    std::vector<fs::path> reports;
    for (const auto& e : fs::directory_iterator(dir, ec))
        if (e.path().filename().string().rfind("crash-", 0) == 0) reports.push_back(e.path());
    check(reports.size() == 1, std::string(mode) + ": one report (" + std::to_string(reports.size()) + ")");
    if (reports.empty()) return;
    const std::string r = read(reports[0]);
    check(r.find(std::string("PickUp Express ") + pux::version()) == 0, std::string(mode) + ": the build's name first");
    if (!std::strcmp(mode, "segv")) {
        check(any_of(r, {"SIGSEGV", "SIGBUS", "EXCEPTION_ACCESS_VIOLATION"}), "segv: the fault named");
        check(r.find("fault_here") != std::string::npos, "segv: the function named (the symbol table read)");
    }
    if (!std::strcmp(mode, "fail")) {
        check(r.find("SIGABRT") != std::string::npos, "fail: SIGABRT");
        check(r.find("reason: arena: the check's fatal error 42") != std::string::npos, "fail: the reason noted");
        check(r.find("pux::cc::native::fail") != std::string::npos, "fail: fail() in the stack");
    }
    if (!std::strcmp(mode, "overflow")) {
        check(any_of(r, {"SIGSEGV", "SIGBUS", "EXCEPTION_STACK_OVERFLOW"}), "overflow: the fault named");
        check(r.find("deep(int)") != std::string::npos, "overflow: the recursing function named");
    }
    if (!std::strcmp(mode, "trap"))
        check(any_of(r, {"SIGILL", "SIGTRAP", "EXCEPTION_ILLEGAL_INSTRUCTION", "EXCEPTION_BREAKPOINT"}), "trap: the fault named");
    int frames = 0;
    for (size_t at = r.find("\n  #"); at != std::string::npos; at = r.find("\n  #", at + 1)) ++frames;
    check(frames >= 3, std::string(mode) + ": a stack (" + std::to_string(frames) + " frames)");
    const size_t first = r.find("  line 7\n"), last = r.find("  line 70\n");
    check(r.find("  line 6\n") == std::string::npos && first != std::string::npos && last != std::string::npos && first < last &&
              r.find("(64 of 70)") != std::string::npos,
          std::string(mode) + ": the last 64 lines, oldest first");
    check(fs::exists(dir / "after.txt"), std::string(mode) + ": the program's hook ran after the report");
    if (!std::strcmp(mode, "segv")) std::printf("---- the segv report ----\n%s----\n", r.c_str());
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 4 && !std::strcmp(argv[1], "--child")) return child(argv[2], argv[3]);
    const fs::path root = argc >= 2 ? fs::path(argv[1]) : fs::current_path() / "crash-check";
    std::string self = argv[0];
#if defined(_WIN32)
    if (self.size() < 4 || self.compare(self.size() - 4, 4, ".exe") != 0) self += ".exe";
#endif
    for (const char* mode : {"segv", "fail", "overflow", "trap"}) run_case(self, root, mode);
    std::error_code ec;
    if (!failures) fs::remove_all(root, ec);
    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}
