// Model output -> chat message parsing (common/chat.cpp, chat-peg-parser.cpp, peg-parser.cpp) for the
// bundled chat templates, the path the server runs on every generated response.
// Input: byte 0 picks the template, byte 1 the options (partial, reasoning format, tools, tool choice,
// parallel calls), the rest is the model's output text.
#include <algorithm>
#include <cstdint>
#include <dirent.h>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
#include "chat.h"
#include "fuzz_common.h"

static std::vector<std::string> g_templates;
// Cache of rendered parser params per (template, options): read-only once filled, and a pure function
// of the key, so an input's result depends only on that input.
static std::map<int, std::unique_ptr<common_chat_params>> g_cache;

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
    fuzz_quiet();
    std::string dir = fuzz_repo_root() + "/models/templates";
    std::vector<std::string> names;
    if (DIR * d = opendir(dir.c_str())) {
        while (dirent * e = readdir(d)) {
            std::string n = e->d_name;
            if (n.size() > 6 && n.substr(n.size() - 6) == ".jinja") names.push_back(n);
        }
        closedir(d);
    }
    std::sort(names.begin(), names.end());
    for (auto & n : names) {
        std::ifstream f(dir + "/" + n);
        std::stringstream ss; ss << f.rdbuf();
        g_templates.push_back(ss.str());
    }
    if (g_templates.empty()) abort();  // missing models/templates is a broken image, not an input
    return 0;
}

static common_chat_params * params_for(int tidx, uint8_t opt) {
    int key = tidx * 256 + (opt & 0x7e);
    auto it = g_cache.find(key);
    if (it != g_cache.end()) return it->second.get();
    common_chat_params * out = nullptr;
    try {
        auto tmpls = common_chat_templates_init(nullptr, g_templates[tidx], "<s>", "</s>");
        common_chat_templates_inputs in;
        common_chat_msg user; user.role = "user"; user.content = "What is the weather in Paris?";
        in.messages.push_back(user);
        in.reasoning_format = (opt & 0x02) ? COMMON_REASONING_FORMAT_DEEPSEEK : COMMON_REASONING_FORMAT_NONE;
        in.enable_thinking  = (opt & 0x04) != 0;
        if (opt & 0x08) {
            in.tools.push_back({"get_weather", "Get the weather",
                "{\"type\":\"object\",\"properties\":{\"city\":{\"type\":\"string\"},\"days\":{\"type\":\"integer\"}},\"required\":[\"city\"]}"});
            in.tools.push_back({"python", "Run code",
                "{\"type\":\"object\",\"properties\":{\"code\":{\"type\":\"string\"}},\"required\":[\"code\"]}"});
            in.tool_choice = (opt & 0x10) ? COMMON_CHAT_TOOL_CHOICE_REQUIRED : COMMON_CHAT_TOOL_CHOICE_AUTO;
            in.parallel_tool_calls = (opt & 0x20) != 0;
        }
        out = new common_chat_params(common_chat_templates_apply(tmpls.get(), in));
    } catch (const std::exception &) {
        out = nullptr;
    }
    g_cache[key].reset(out);
    return out;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size) {
    if (size < 2) return -1;
    int tidx = data[0] % g_templates.size();
    uint8_t opt = data[1];
    common_chat_params * p = params_for(tidx, opt);
    if (!p) return 0;
    std::string text((const char *) data + 2, size - 2);
    try {
        common_chat_parser_params pp(*p);
        pp.reasoning_format = (opt & 0x02) ? COMMON_REASONING_FORMAT_DEEPSEEK : COMMON_REASONING_FORMAT_NONE;
        pp.parse_tool_calls = (opt & 0x08) != 0;
        if (!p->parser.empty()) pp.parser.load(p->parser);
        common_chat_msg msg = common_chat_parse(text, (opt & 0x01) != 0, pp);
        volatile size_t sink = msg.content.size() + msg.reasoning_content.size();
        for (auto & tc : msg.tool_calls) sink += tc.name.size() + tc.arguments.size();
        (void) sink;
    } catch (const std::exception &) {
    }
    return 0;
}
