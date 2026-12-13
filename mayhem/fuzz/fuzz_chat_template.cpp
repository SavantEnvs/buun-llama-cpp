// Jinja chat templates (common/jinja lexer/parser/runtime + caps detection in common/chat.cpp).
// A model's chat template comes from its GGUF metadata, so it is attacker-controlled. The input is the
// template; it is initialised and rendered with a fixed conversation and tool set.
#include <cstdint>
#include <string>
#include "chat.h"
#include "fuzz_common.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***) { fuzz_quiet(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    // common_chat_templates_init contract (common/chat.cpp): an empty override means "use the model's
    // template" and requires a model (GGML_ASSERT(model != nullptr)); this harness has no model.
    if (size == 0) return -1;
    std::string tmpl((const char *) data, size);
    try {
        auto tmpls = common_chat_templates_init(nullptr, tmpl, "<s>", "</s>");
        common_chat_templates_inputs in;
        common_chat_msg sys; sys.role = "system"; sys.content = "You are helpful.";
        common_chat_msg user; user.role = "user"; user.content = "Hi <b>there</b> {{x}}";
        common_chat_msg asst; asst.role = "assistant"; asst.content = "Calling."; asst.reasoning_content = "think";
        asst.tool_calls.push_back({"get_weather", "{\"city\":\"Paris\"}", "call_1"});
        common_chat_msg tool; tool.role = "tool"; tool.content = "{\"temp\":20}"; tool.tool_call_id = "call_1"; tool.tool_name = "get_weather";
        in.messages = {sys, user, asst, tool};
        in.tools.push_back({"get_weather", "Get the weather",
            "{\"type\":\"object\",\"properties\":{\"city\":{\"type\":\"string\"}},\"required\":[\"city\"]}"});
        in.use_jinja = true;
        common_chat_params p = common_chat_templates_apply(tmpls.get(), in);
        volatile size_t sink = p.prompt.size() + p.grammar.size();
        (void) sink;
    } catch (const std::exception &) {
    }
    return 0;
}
