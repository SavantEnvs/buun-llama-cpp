#pragma once
#include <string>
#include <vector>
#include "fuzz_common.h"

// Loads a bundled vocab-only GGUF (models/ggml-vocab-<name>.gguf) once; read-only afterwards.
static inline llama_model * fuzz_load_vocab(const char * name) {
    llama_model_params mp = llama_model_default_params();
    mp.vocab_only = true;
    mp.n_gpu_layers = 0;
    std::string path = fuzz_repo_root() + "/models/ggml-vocab-" + name + ".gguf";
    llama_model * m = llama_model_load_from_file(path.c_str(), mp);
    if (!m) abort();  // a missing vocab file is a broken image, not an input
    return m;
}

static inline std::vector<llama_token> fuzz_tokenize(const llama_vocab * v, const std::string & s, bool add_special, bool parse_special) {
    std::vector<llama_token> toks(s.size() + 16);
    int n = llama_tokenize(v, s.data(), (int32_t) s.size(), toks.data(), (int32_t) toks.size(), add_special, parse_special);
    if (n < 0) {
        toks.resize(-n);
        n = llama_tokenize(v, s.data(), (int32_t) s.size(), toks.data(), (int32_t) toks.size(), add_special, parse_special);
    }
    toks.resize(n < 0 ? 0 : n);
    return toks;
}
