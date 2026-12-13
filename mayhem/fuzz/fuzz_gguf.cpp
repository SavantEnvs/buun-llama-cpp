// GGUF reader (ggml/src/gguf.cpp) through its public entry point gguf_init_from_buffer.
#include <cstdint>
#include <cstring>
#include "ggml.h"
#include "gguf.h"
#include "fuzz_common.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***) { fuzz_quiet(); return 0; }

static void walk(const gguf_context * ctx) {
    volatile size_t sink = gguf_get_meta_size(ctx);
    const int64_t n_kv = gguf_get_n_kv(ctx);
    for (int64_t i = 0; i < n_kv; i++) {
        sink += strlen(gguf_get_key(ctx, i));
        const enum gguf_type t = gguf_get_kv_type(ctx, i);
        if (t == GGUF_TYPE_STRING) {
            sink += strlen(gguf_get_val_str(ctx, i));
        } else if (t == GGUF_TYPE_ARRAY) {
            const enum gguf_type at = gguf_get_arr_type(ctx, i);
            const size_t n = gguf_get_arr_n(ctx, i);
            for (size_t j = 0; j < n && j < 64; j++) {
                if (at == GGUF_TYPE_STRING) sink += strlen(gguf_get_arr_str(ctx, i, j));
            }
            if (at != GGUF_TYPE_STRING && n) sink += (size_t) gguf_get_arr_data(ctx, i) != 0;
        }
    }
    const int64_t n_t = gguf_get_n_tensors(ctx);
    for (int64_t i = 0; i < n_t; i++) {
        sink += strlen(gguf_get_tensor_name(ctx, i));
        sink += gguf_get_tensor_offset(ctx, i) + gguf_get_tensor_size(ctx, i);
        sink += gguf_get_tensor_type(ctx, i);
        sink += gguf_find_tensor(ctx, gguf_get_tensor_name(ctx, i));
    }
    (void) sink;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    for (int no_alloc = 1; no_alloc >= 0; no_alloc--) {
        ggml_context * meta = nullptr;
        gguf_init_params params = { /*no_alloc*/ (bool) no_alloc, /*ctx*/ &meta };
        gguf_context * ctx = gguf_init_from_buffer(data, size, params);
        if (ctx) {
            walk(ctx);
            gguf_free(ctx);
        }
        if (meta) ggml_free(meta);
        if (!ctx) break;  // the second pass only adds tensor-data loading
    }
    return 0;
}
