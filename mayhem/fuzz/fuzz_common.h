// Shared helpers for the mayhem/fuzz harnesses.
#pragma once
#include <climits>
#include <cstdlib>
#include <string>
#include <unistd.h>
#include <sys/stat.h>

#include "ggml.h"
#include "llama.h"
#include "log.h"

static void fuzz_noop_log(enum ggml_log_level, const char *, void *) {}

// Silence library logging once; nothing an input does changes these settings.
static inline void fuzz_quiet() {
    llama_log_set(fuzz_noop_log, nullptr);
    ggml_log_set(fuzz_noop_log, nullptr);
    common_log_set_verbosity_thold(-1000);
    common_log_pause(common_log_main());
}

// The repo root: $LLAMA_FUZZ_ROOT, else the first ancestor of the binary that holds models/templates
// (binaries live in /mayhem/mayhem/out, the source in /mayhem). Read-only use only.
static inline std::string fuzz_repo_root() {
    if (const char * e = getenv("LLAMA_FUZZ_ROOT")) return e;
    char buf[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    std::string p = n > 0 ? std::string(buf, n) : std::string(".");
    for (int i = 0; i < 6; i++) {
        size_t s = p.rfind('/');
        if (s == std::string::npos) break;
        p = p.substr(0, s);
        struct stat st;
        if (stat((p + "/models/templates").c_str(), &st) == 0) return p;
    }
    return "/mayhem";
}
