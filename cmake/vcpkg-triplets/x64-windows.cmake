set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)

set(VCPKG_BUILD_TYPE release)

# HACK(@getchoo): We run into ABI compat issues when our dependencies aren't built with ASAN, but the main binary is
# So enable ASAN here too we know the launcher is using it
set(VCPKG_ENV_PASSTHROUGH DEBUG_ADDRESS_SANITIZER)
if(DEFINED ENV{DEBUG_ADDRESS_SANITIZER})
    if (CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        set(ASAN_FLAGS "/fsanitize=address /Oy-")
    else()
        set(ASAN_FLAGS "-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=null")
    endif()

    set(VCPKG_C_FLAGS ${ASAN_FLAGS})
    set(VCPKG_CXX_FLAGS ${ASAN_FLAGS})
endif()

# local build: SDK tools are not on vcpkg's sanitized PATH
set(CMAKE_RC_COMPILER "C:/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64/rc.exe" CACHE FILEPATH "" FORCE)
set(CMAKE_MT "C:/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64/mt.exe" CACHE FILEPATH "" FORCE)
