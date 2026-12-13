// JSON schema -> GBNF conversion (common/json-schema-to-grammar.cpp, common/json.cpp), then the
// generated grammar through the GBNF parser: the server's json_schema / response_format path.
#include <cstdint>
#include <string>
#include "json.h"
#include "json-schema-to-grammar.h"
#include "vocab_util.h"

static const llama_vocab * g_vocab;

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
    fuzz_quiet();
    llama_backend_init();
    g_vocab = llama_model_get_vocab(fuzz_load_vocab("llama-spm"));
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    std::string text((const char *) data, size);
    common_json schema = common_json::parse_no_throw(text);
    if (schema.is_discarded()) return 0;
    std::string grammar;
    try {
        grammar = json_schema_to_grammar(schema, true);
    } catch (const std::exception &) {
        return 0;
    }
    llama_sampler * s = llama_sampler_init_grammar(g_vocab, grammar.c_str(), "root");
    if (s) llama_sampler_free(s);
    return 0;
}
