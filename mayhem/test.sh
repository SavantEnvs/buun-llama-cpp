#!/usr/bin/env bash
# mayhem/test.sh — run upstream's own unit tests that cover the fuzzed parsers (GGUF, GBNF, JSON schema,
# Jinja, tokenizer), built by mayhem/build.sh with normal flags, plus known-answer tokenizer checks
# against upstream's golden files (models/ggml-vocab-*.gguf.inp/.out). Emits CTRF.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
SRC="${SRC:-/mayhem}"
cd "$SRC"
B="$SRC/mayhem/build-tests/bin"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

for b in test-gguf test-grammar-parser test-json-schema-to-grammar test-tokenizer-0 test-jinja llama-tokenize; do
  [ -x "$B/$b" ] || { echo "missing $B/$b — run mayhem/build.sh first" >&2; emit_ctrf ctest+golden 0 1; exit 1; }
done

passed=0 failed=0
# 1) upstream unit tests through ctest
TESTS='^(test-gguf|test-grammar-parser|test-json-schema-to-grammar|test-jinja|test-tokenizer-0-llama-spm|test-tokenizer-0-llama-bpe|test-tokenizer-0-bert-bge)$'
out=$(cd mayhem/build-tests && ctest -R "$TESTS" --output-on-failure 2>&1); echo "$out" | tail -15
p=$(echo "$out" | grep -cE 'Test +#[0-9]+: .* Passed')
f=$(echo "$out" | grep -cE 'Test +#[0-9]+: .*(Failed|Exception|Timeout|Not Run)')
passed=$((passed + p)); failed=$((failed + f))
[ "$p" -eq 7 ] || { echo "expected 7 ctest tests to pass, got $p"; failed=$((failed + 1)); }

# 2) known-answer tokenization: llama-tokenize output must equal upstream's golden token ids
for v in llama-spm llama-bpe bert-bge; do
  python3 - "$B/llama-tokenize" "models/ggml-vocab-$v.gguf" <<'PY'
import subprocess, sys
tok, model = sys.argv[1], sys.argv[2]
inp = open(model + '.inp', encoding='utf-8').read().split('\n__ggml_vocab_test__\n')
exp = open(model + '.out', encoding='utf-8').read().split('\n')
ok = bad = 0
for i, text in enumerate(inp[:40]):
    text = text.rstrip('\n') if i == len(inp) - 1 else text
    if not text or text.startswith("-"):
        continue
    r = subprocess.run([tok, '-m', model, '-p', text, '--ids', '--log-disable', '--no-bos', '--no-escape'],
                       capture_output=True, text=True)
    line = r.stdout.strip().splitlines()[-1] if r.stdout.strip() else ''
    got = [int(x) for x in line.strip('[]').split(',') if x.strip()] if line.startswith('[') else None
    want = [int(x) for x in exp[i].split()]
    if got == want:
        ok += 1
    else:
        bad += 1
        print(f'MISMATCH {model} case {i}: {text!r} got {got} want {want}')
print(f'GOLDEN {model} {ok} {bad}')
PY
done > /tmp/golden.$$ 2>&1
cat /tmp/golden.$$
while read -r _ _ ok bad; do passed=$((passed + ok)); failed=$((failed + bad)); done < <(grep '^GOLDEN' /tmp/golden.$$)
[ "$(grep -c '^GOLDEN' /tmp/golden.$$)" -eq 3 ] || failed=$((failed + 1))
rm -f /tmp/golden.$$

emit_ctrf ctest+golden "$passed" "$failed" 0
