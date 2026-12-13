// GBNF grammars (src/llama-grammar.cpp parser, validation and accept) through llama_sampler_init_grammar,
// the path a server request's "grammar" field takes. Input: the grammar text. Tokens of a fixed
// string are then fed through the sampler until the grammar rejects one.
#include <cstdint>
#include <string>
#include "vocab_util.h"

static const llama_vocab * g_vocab;
static std::vector<llama_token> g_tokens;

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
    fuzz_quiet();
    llama_backend_init();
    g_vocab = llama_model_get_vocab(fuzz_load_vocab("llama-spm"));
    g_tokens = fuzz_tokenize(g_vocab, "{\"name\": \"Paris\", \"n\": [1, -2.5e3, true, null]} yes abc 123", false, false);
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    std::string gbnf((const char *) data, size);
    if (gbnf.find('\0') != std::string::npos) return -1;  // llama_sampler_init_grammar takes a C string
    llama_sampler * s = llama_sampler_init_grammar(g_vocab, gbnf.c_str(), "root");
    if (!s) return 0;
    try {
        for (llama_token t : g_tokens) llama_sampler_accept(s, t);
    } catch (const std::exception &) {
    }
    llama_sampler_free(s);
    return 0;
}
