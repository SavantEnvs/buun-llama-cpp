#!/usr/bin/env python3
"""Writes the small GGUF seeds for fuzz_gguf and fuzz_model_load (GGUF v3, hand-encoded)."""
import struct, sys, os

T_U32, T_I32, T_F32, T_BOOL, T_STR, T_ARR, T_U64 = 4, 5, 6, 7, 8, 9, 10

def s(x):
    b = x.encode()
    return struct.pack('<Q', len(b)) + b

def kv(key, t, val):
    out = s(key) + struct.pack('<I', t)
    if t == T_STR: out += s(val)
    elif t == T_U32: out += struct.pack('<I', val)
    elif t == T_I32: out += struct.pack('<i', val)
    elif t == T_F32: out += struct.pack('<f', val)
    elif t == T_U64: out += struct.pack('<Q', val)
    elif t == T_BOOL: out += struct.pack('<B', val)
    elif t == T_ARR:
        at, items = val
        out += struct.pack('<IQ', at, len(items))
        for it in items:
            if at == T_STR: out += s(it)
            elif at == T_F32: out += struct.pack('<f', it)
            elif at == T_I32: out += struct.pack('<i', it)
    return out

def gguf(kvs, tensors=()):
    body = b'GGUF' + struct.pack('<IQQ', 3, len(tensors), len(kvs)) + b''.join(kvs)
    data = b''
    for name, dims, ttype, payload in tensors:
        off = len(data)
        body += s(name) + struct.pack('<I', len(dims)) + b''.join(struct.pack('<Q', d) for d in dims)
        body += struct.pack('<IQ', ttype, off)
        data += payload
        data += b'\0' * ((-len(data)) % 32)
    body += b'\0' * ((-len(body)) % 32)
    return body + data

def write(path, b):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, 'wb').write(b)

out = sys.argv[1] if len(sys.argv) > 1 else 'mayhem'
# metadata + two F32 tensors
meta = gguf([kv('general.architecture', T_STR, 'llama'), kv('general.name', T_STR, 'tiny'),
             kv('general.alignment', T_U32, 32), kv('x.f', T_F32, 1.5), kv('x.b', T_BOOL, 1),
             kv('x.arr', T_ARR, (T_I32, [1, 2, 3])), kv('x.sarr', T_ARR, (T_STR, ['a', 'bc']))],
            [('t0', [4], 0, struct.pack('<4f', 1, 2, 3, 4)), ('t1', [2, 2], 0, struct.pack('<4f', 5, 6, 7, 8))])
# vocab-only llama model with a tiny SPM vocab
toks = ['<unk>', '<s>', '</s>'] + ['<0x%02X>' % i for i in range(256)] + ['▁', '▁Hello', '▁world', 'H', 'e', 'l', 'o', 'w', 'r', 'd', ',', '1', '2', '3']
vocab = gguf([kv('general.architecture', T_STR, 'llama'), kv('llama.context_length', T_U32, 128),
              kv('llama.embedding_length', T_U32, 8), kv('llama.block_count', T_U32, 1),
              kv('llama.feed_forward_length', T_U32, 16), kv('llama.attention.head_count', T_U32, 1),
              kv('llama.attention.layer_norm_rms_epsilon', T_F32, 1e-5),
              kv('tokenizer.ggml.model', T_STR, 'llama'),
              kv('tokenizer.ggml.tokens', T_ARR, (T_STR, toks)),
              kv('tokenizer.ggml.scores', T_ARR, (T_F32, [0.0] * 3 + [-1000.0] * 256 + [-float(i) for i in range(len(toks) - 259)])),
              kv('tokenizer.ggml.token_type', T_ARR, (T_I32, [2, 3, 3] + [6] * 256 + [1] * (len(toks) - 259))),
              kv('tokenizer.ggml.bos_token_id', T_U32, 1), kv('tokenizer.ggml.eos_token_id', T_U32, 2)])
for tgt in ('fuzz_gguf', 'fuzz_model_load'):
    write(f'{out}/{tgt}/testsuite/meta.gguf', meta)
    write(f'{out}/{tgt}/testsuite/vocab-spm.gguf', vocab)
