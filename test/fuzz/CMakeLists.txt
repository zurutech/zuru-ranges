# libFuzzer targets. Requires Clang (-fsanitize=fuzzer). fake_unreal and zr are
# defined by the parent (test/) and top-level CMakeLists.
if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(WARNING "ZR_BUILD_FUZZERS=ON requires Clang; skipping fuzz targets.")
    return()
endif()

add_executable(concat_fuzzer concat_fuzzer.cpp)
target_link_libraries(concat_fuzzer PRIVATE zuru-ranges fake_unreal)
target_compile_definitions(concat_fuzzer PRIVATE ZR_FAKE_UE_RANGED_FOR_CHECKS=1)
# With the build's sanitizer (ZR_SANITIZER, in the global flags), else ASan + UBSan.
if(ZR_SANITIZER STREQUAL "memory")
    # The libFuzzer of the libc++ root (scripts/build_libcxx.sh), found through the root's -L:
    # the compiler's may be linked against another standard library.
    target_compile_options(concat_fuzzer PRIVATE -g -fsanitize=fuzzer-no-link)
    target_link_libraries(concat_fuzzer PRIVATE Fuzzer)
else()
    set(sanitizers fuzzer)
    if(ZR_SANITIZER STREQUAL "none")
        string(APPEND sanitizers ",address,undefined")
    endif()
    target_compile_options(concat_fuzzer PRIVATE -g -fsanitize=${sanitizers})
    target_link_options(concat_fuzzer PRIVATE -fsanitize=${sanitizers})
endif()

# A short, bounded run so CI exercises the fuzzer without an open-ended campaign.
add_test(NAME concat_fuzzer_smoke COMMAND concat_fuzzer -runs=50000 -max_len=128)
