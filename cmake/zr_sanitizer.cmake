# ---------------------------------------------------------------------------------------
# ZR_SANITIZER: the sanitizer of zr's test build, appended to CMAKE_CXX_FLAGS in the
# including directory (they also reach the link line of C++ executables).
#
# The global flags, not zr_flags: MSan reads whatever an object built without it writes as
# uninitialised, so googletest and the consumer builds (test/install) take the same flags.
# That holds for the standard library as well: `memory` needs a libc++ built with MSan in
# those flags (scripts/build_libcxx.sh; scripts/make.sh --msan). ctest zr_msan_libcxx
# fails on any other.
#
# Ignored by MSVC-style compilers.
# ---------------------------------------------------------------------------------------

set(_zr_sanitizer "")
if(ZR_SANITIZER STREQUAL "address")
    set(_zr_sanitizer "-fsanitize=address,undefined")
elseif(ZR_SANITIZER STREQUAL "memory")
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang" OR MSVC)
        message(FATAL_ERROR "ZR_SANITIZER=memory requires Clang (not clang-cl).")
    endif()
    set(_zr_sanitizer "-fsanitize=memory,undefined -fsanitize-memory-track-origins")
elseif(NOT ZR_SANITIZER STREQUAL "none")
    message(FATAL_ERROR "ZR_SANITIZER must be none, address or memory (got '${ZR_SANITIZER}').")
endif()
if(_zr_sanitizer AND NOT MSVC)
    string(APPEND CMAKE_CXX_FLAGS " ${_zr_sanitizer} -fno-omit-frame-pointer -fno-sanitize-recover=all")
endif()
unset(_zr_sanitizer)
