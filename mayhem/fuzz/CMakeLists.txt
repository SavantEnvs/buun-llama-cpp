# Fuzz harnesses: a wrapper project that pulls in the upstream tree, so include paths and link order
# come from upstream's own targets. Flags (sanitizers, -fsanitize=fuzzer-no-link, DWARF 3) come from
# CMAKE_C/CXX_FLAGS given by mayhem/build.sh.
cmake_minimum_required(VERSION 3.14)
project(llama_mayhem_fuzz C CXX)
set(CMAKE_CXX_STANDARD 17)

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../.. llama EXCLUDE_FROM_ALL)

add_library(fuzz_standalone_main OBJECT ${STANDALONE_FUZZ_MAIN})
set_source_files_properties(${STANDALONE_FUZZ_MAIN} PROPERTIES LANGUAGE C)
add_library(fuzz_lsan_off OBJECT ${LSAN_OFF_SRC})

set(FUZZERS fuzz_gguf fuzz_chat_parse fuzz_chat_template fuzz_grammar fuzz_json_schema fuzz_tokenizer fuzz_model_load)
foreach(f ${FUZZERS})
    add_executable(${f} ${f}.cpp $<TARGET_OBJECTS:fuzz_lsan_off>)
    target_link_libraries(${f} PRIVATE llama-common llama ggml)
    target_link_options(${f} PRIVATE ${LIB_FUZZING_ENGINE})
    add_executable(${f}-standalone ${f}.cpp $<TARGET_OBJECTS:fuzz_lsan_off> $<TARGET_OBJECTS:fuzz_standalone_main>)
    target_link_libraries(${f}-standalone PRIVATE llama-common llama ggml)
endforeach()
add_custom_target(fuzzers ALL)
foreach(f ${FUZZERS})
    add_dependencies(fuzzers ${f} ${f}-standalone)
endforeach()
