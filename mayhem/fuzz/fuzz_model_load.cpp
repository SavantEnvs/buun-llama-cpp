// GGUF model loading (src/llama-model-loader.cpp, llama-model.cpp hparams/arch, llama-vocab.cpp vocab
// import) via llama_model_load_from_file_ptr on the input bytes (fmemopen, no mmap, CPU, vocab only).
// On success a fixed string is tokenized with the loaded vocab.
#include <cstdint>
#include <cstdio>
#include <string>
#include "vocab_util.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
    fuzz_quiet();
    llama_backend_init();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    if (size == 0) return -1;  // fmemopen rejects a zero-size buffer
    FILE * f = fmemopen((void *) data, size, "rb");
    if (!f) return 0;
    llama_model_params mp = llama_model_default_params();
    mp.vocab_only = true;
    mp.load_mode = LLAMA_LOAD_MODE_NONE;
    mp.n_gpu_layers = 0;
    llama_model * m = nullptr;
    try {
        m = llama_model_load_from_file_ptr(f, mp);
    } catch (const std::exception &) {
    }
    fclose(f);
    if (m) {
        const llama_vocab * v = llama_model_get_vocab(m);
        try {
            auto toks = fuzz_tokenize(v, "Hello world, <s> 123 \xc3\xa9", true, true);
            char piece[128];
            for (auto t : toks) llama_token_to_piece(v, t, piece, sizeof(piece), 0, true);
        } catch (const std::exception &) {
        }
        char buf[256];
        llama_model_desc(m, buf, sizeof(buf));
        llama_model_free(m);
    }
    return 0;
}
