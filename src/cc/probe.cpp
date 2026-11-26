#include "probe.h"

#include "runtime.h"

namespace pux::cc::probe {

unsigned g_calls[Count][4];
ControlWord g_words[8];

static const char* const kNames[Count] = {
#define CC_PROBE_NAME(id, name) name,
    CC_PROBE_LIST(CC_PROBE_NAME)
#undef CC_PROBE_NAME
};

void write_log() {
    const char* path = getenv("CC_PROBE");
    if (!path || !path[0]) return;
    FILE* f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "# x87 control words seen:");
    for (const ControlWord& w : g_words)
        if (w.count) fprintf(f, " %04x (%u calls)", w.cw, w.count);
    fprintf(f, "\n# calls by x87 precision control: pc24 pc53 pc64 function\n");
    for (int i = 0; i < Count; ++i) {
        const unsigned* c = g_calls[i];
        if (c[0] | c[1] | c[2] | c[3])
            fprintf(f, "%10u %10u %10u  %s%s\n", c[0], c[2], c[3], kNames[i], c[1] ? " (pc=1 seen)" : "");
    }
    fclose(f);
}

}  // namespace pux::cc::probe
