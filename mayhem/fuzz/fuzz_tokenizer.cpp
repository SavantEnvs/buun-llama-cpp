// Tokenizers (src/llama-vocab.cpp SPM/BPE/WPM, src/unicode.cpp pre-tokenizer regexes) on bundled vocabs.
// Byte 0 picks the vocab and flags; the rest is the text to tokenize, detokenize and render back.
#include <cstdint>
#include <string>
#include "vocab_util.h"

static const llama_vocab * g_vocabs[3];

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
    fuzz_quiet();
    llama_backend_init();
    g_vocabs[0] = llama_model_get_vocab(fuzz_load_vocab("llama-spm"));
    g_vocabs[1] = llama_model_get_vocab(fuzz_load_vocab("llama-bpe"));
    g_vocabs[2] = llama_model_get_vocab(fuzz_load_vocab("bert-bge"));
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    if (size < 1) return -1;
    const llama_vocab * v = g_vocabs[(data[0] & 0x0f) % 3];
    bool add_special = data[0] & 0x10, parse_special = data[0] & 0x20, remove_special = data[0] & 0x40;
    std::string text((const char *) data + 1, size - 1);
    try {
        std::vector<llama_token> toks = fuzz_tokenize(v, text, add_special, parse_special);
        std::string out(text.size() * 4 + 64, '\0');
        int n = llama_detokenize(v, toks.data(), (int32_t) toks.size(), &out[0], (int32_t) out.size(), remove_special, parse_special);
        if (n < 0) {
            out.resize(-n);
            llama_detokenize(v, toks.data(), (int32_t) toks.size(), &out[0], (int32_t) out.size(), remove_special, parse_special);
        }
        char piece[256];
        for (llama_token t : toks) llama_token_to_piece(v, t, piece, sizeof(piece), 0, parse_special);
    } catch (const std::exception &) {
    }
    return 0;
}
