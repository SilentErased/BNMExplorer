# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                    ./CMakeLists.txt
#      Build the Android library and Unity variants

cmake_minimum_required(VERSION 3.12...3.26)

project("BNMExplorer")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(bnm_precompile_headers "Precompile common BNM headers per Unity variant" ON)
option(bnm_enable_thin_lto "Enable ThinLTO for Android release builds" ON)
option(bnm_compact_release "Favor smaller Android release machine code" ON)
option(bnm_enable_hidden_visibility "Hide internal symbols in Android release builds" ON)
option(bnm_full_native_debug "Keep full DWARF for the native release variants" OFF)
option(bnm_fold_variants "Use full LTO, the machine outliner and function merging to fold near-identical Unity adapter code" OFF)
set(bnm_native_jobs "2" CACHE STRING "Maximum parallel native variant compiles with Ninja")
set(bnm_lto_jobs "2" CACHE STRING "Maximum parallel ThinLTO backends")
foreach(job_count IN ITEMS bnm_native_jobs bnm_lto_jobs)
    if(NOT ${job_count} MATCHES "^[1-9][0-9]*$")
        message(FATAL_ERROR "${job_count} must be a positive integer")
    endif()
endforeach()
if(CMAKE_GENERATOR MATCHES "Ninja")
    set_property(GLOBAL APPEND PROPERTY JOB_POOLS "bnm_native_pool=${bnm_native_jobs}")
endif()

if(ANDROID AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    if(bnm_enable_thin_lto AND bnm_fold_variants)
        add_compile_options($<$<CONFIG:Release>:-flto=full>)
        add_link_options($<$<CONFIG:Release>:-flto=full>)
        add_compile_options($<$<CONFIG:Release>:-fmerge-all-constants>)
        add_link_options($<$<CONFIG:Release>:LINKER:-mllvm,-enable-machine-outliner=always>)
        add_link_options($<$<CONFIG:Release>:LINKER:-mllvm,-enable-merge-functions>)
    elseif(bnm_enable_thin_lto)
        add_compile_options($<$<CONFIG:Release>:-flto=thin>)
        add_link_options($<$<CONFIG:Release>:-flto=thin>)
    endif()
    if(bnm_enable_hidden_visibility)
        add_compile_options($<$<CONFIG:Release>:-fvisibility=hidden>)
        add_compile_options($<$<CONFIG:Release>:-fvisibility-inlines-hidden>)
    endif()
endif()

set(bnm_release_opt "-Os")
if(ANDROID AND CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND bnm_compact_release)
    set(bnm_release_opt "-Oz")
endif()

set(CMAKE_C_FLAGS_RELEASE "${bnm_release_opt} -ffunction-sections -fdata-sections -fno-unwind-tables -fno-asynchronous-unwind-tables")
set(CMAKE_CXX_FLAGS_RELEASE "${bnm_release_opt} -ffunction-sections -fdata-sections")
set(CMAKE_C_FLAGS_DEBUG "-Os -gline-tables-only -fno-omit-frame-pointer -ffunction-sections -fdata-sections")
set(CMAKE_CXX_FLAGS_DEBUG "-Os -gline-tables-only -fno-omit-frame-pointer -ffunction-sections -fdata-sections")
add_link_options(-Wl,--gc-sections -Wl,--icf=all -Wl,--ignore-data-address-equality)
if(ANDROID AND ANDROID_ABI STREQUAL "arm64-v8a")
    add_link_options(-Wl,-z,max-page-size=16384)
endif()

option(BNM_DUMMY_DLL "Include DummyDLL and advanced ARM64 export" ON)
if(NOT BNM_DUMMY_DLL)
    add_compile_definitions(BNM_NO_DUMMY_DLL)
endif()

option(BNM_DEFAULT_HTTPS "Enable HTTPS support in the embedded HTTP server by default" ON)
set(BNM_OPENSSL_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/extern/OpenSSL/${ANDROID_ABI}" CACHE PATH "OpenSSL package for the selected Android ABI")

set(BNM_ENABLE_HTTPS OFF)
if(BNM_DEFAULT_HTTPS)
    if(EXISTS "${BNM_OPENSSL_ROOT}/include/openssl/ssl.h" AND EXISTS "${BNM_OPENSSL_ROOT}/lib/libssl.a" AND EXISTS "${BNM_OPENSSL_ROOT}/lib/libcrypto.a")
        set(BNM_ENABLE_HTTPS ON)
    else()
        message(WARNING "BNM_DEFAULT_HTTPS is ON, but OpenSSL was not found under ${BNM_OPENSSL_ROOT}; building without HTTPS")
    endif()
endif()

macro(SET_OPTION option value)
    set(${option} ${value} CACHE INTERNAL "" FORCE)
endmacro()

option(bnm_enable_dobby_symbol_resolver "Enable Dobby symbol resolver support" OFF)

SET_OPTION(DOBBY_DEBUG OFF)
SET_OPTION(DOBBY_GENERATE_SHARED OFF)
if(bnm_enable_dobby_symbol_resolver)
    SET_OPTION(Plugin.SymbolResolver ON)
else()
    SET_OPTION(Plugin.SymbolResolver OFF)
endif()
set(FullFloatingPointRegisterPack ON CACHE BOOL "" FORCE)
add_subdirectory(extern/Dobby dobby)

set(BNM_SOURCES
        extern/BNM-Android/src/Class.cpp
        extern/BNM-Android/src/ClassesManagement.cpp
        extern/BNM-Android/src/Coroutine.cpp
        extern/BNM-Android/src/Defaults.cpp
        extern/BNM-Android/src/Delegates.cpp
        extern/BNM-Android/src/EventBase.cpp
        extern/BNM-Android/src/Exceptions.cpp
        extern/BNM-Android/src/FieldBase.cpp
        extern/BNM-Android/src/Hooks.cpp
        extern/BNM-Android/src/Image.cpp
        extern/BNM-Android/src/Internals.cpp
        extern/BNM-Android/src/Loading.cpp
        extern/BNM-Android/src/MethodBase.cpp
        extern/BNM-Android/src/MonoStructures.cpp
        extern/BNM-Android/src/PropertyBase.cpp
        extern/BNM-Android/src/UnityStructures.cpp
        extern/BNM-Android/src/Utils.cpp
)

set(BNM_INCLUDE_DIRS
        extern/BNM-Android/include
        extern/BNM-Android/external/include
        extern/BNM-Android/external
        extern/BNM-Android/external/utf8
        extern/BNM-Android/src/private
        extern/Dobby/include
)

set(PUBLIC_INCLUDE_DIRS
        extern/BNM-Android/include
        extern/BNM-Android/external/include
)

set(LUA_SOURCES
        lua/lapi.c lua/lauxlib.c lua/lbaselib.c lua/lcode.c lua/ldebug.c
        lua/ldo.c lua/ldump.c lua/lfunc.c lua/lgc.c lua/llex.c lua/lmathlib.c
        lua/lmem.c lua/lobject.c lua/lopcodes.c lua/lparser.c lua/lstate.c
        lua/lstring.c lua/lstrlib.c lua/ltable.c lua/ltablib.c lua/ltm.c
        lua/lundump.c lua/lvm.c lua/lzio.c lua/linit.c
)

set_source_files_properties(${LUA_SOURCES} PROPERTIES LANGUAGE CXX)
set_source_files_properties(${LUA_SOURCES} PROPERTIES COMPILE_FLAGS "-fexceptions -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -O3 -fomit-frame-pointer")

set(explorer_page explorer/explorer_html.cpp)
if(bnm_compact_release)
    find_program(page_python NAMES python3 python NO_CMAKE_FIND_ROOT_PATH)
    if(page_python)
        set(page_generator "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../tools/pack_html.py")
        set(packed_page "${CMAKE_CURRENT_BINARY_DIR}/packed_page.inc")
        add_custom_command(OUTPUT "${packed_page}"
            COMMAND "${page_python}" -B "${page_generator}" "${CMAKE_CURRENT_SOURCE_DIR}/explorer/explorer_html.cpp" "${packed_page}"
            DEPENDS "${page_generator}" explorer/explorer_html.cpp
            VERBATIM)
        set(explorer_page explorer/compact_html.cpp "${packed_page}")
    endif()
endif()

add_library(${CMAKE_PROJECT_NAME} SHARED
        unity_dispatch.cpp
        explorer/variant_callbacks.cpp
        ${explorer_page}
        explorer/rewind_assets.cpp
        explorer/native_view.cpp
        explorer/calls_capture.cpp
        explorer/native_guard.cpp
        explorer/rewind_input.cpp
        explorer/rewind_package.cpp
        explorer/rewind_android_input.cpp
        explorer/lua_docs.cpp
        explorer/lua_audio.cpp
        explorer/signal_capture.cpp
        Include/autodetect/unity_version.cpp
        Include/autodetect/il2cpp_runtime.cpp
        extern/audio/stb_vorbis.c
        ${LUA_SOURCES}
)

set(bnm_rewind_assets "" CACHE PATH "Embedded Rewind WebAssembly assets or empty to disable")
if(bnm_rewind_assets)
    if(NOT EXISTS "${bnm_rewind_assets}/rewind_manifest.hpp" OR NOT EXISTS "${bnm_rewind_assets}/rewind_payload.S")
        message(FATAL_ERROR "Missing generated Rewind bundle")
    endif()
    enable_language(ASM)
    target_sources(${CMAKE_PROJECT_NAME} PRIVATE "${bnm_rewind_assets}/rewind_payload.S")
    set_source_files_properties("${bnm_rewind_assets}/rewind_payload.S" PROPERTIES OBJECT_DEPENDS "${bnm_rewind_assets}/rewind_payload.bin")
    set_source_files_properties(explorer/rewind_assets.cpp PROPERTIES COMPILE_DEFINITIONS BNM_REWIND_EMBEDDED INCLUDE_DIRECTORIES "${bnm_rewind_assets}")
endif()

if(ANDROID AND bnm_enable_hidden_visibility)
    target_link_options(${CMAKE_PROJECT_NAME} PRIVATE
            "$<$<CONFIG:Release>:LINKER:--exclude-libs,libc++_static.a:libc++abi.a:libunwind.a>")
endif()
target_link_options(${CMAKE_PROJECT_NAME} PRIVATE "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/BNMExplorer.map")
if(ANDROID AND CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND bnm_enable_thin_lto AND NOT bnm_fold_variants)
    target_link_options(${CMAKE_PROJECT_NAME} PRIVATE
            "$<$<CONFIG:Release>:LINKER:--thinlto-jobs=${bnm_lto_jobs}>"
            "$<$<CONFIG:Release>:LINKER:--thinlto-cache-dir=${CMAKE_CURRENT_BINARY_DIR}/thinlto-cache>"
            "$<$<CONFIG:Release>:LINKER:--thinlto-cache-policy=cache_size_bytes=2g:cache_size=10%>"
    )
endif()
if(ANDROID AND CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND ANDROID_PLATFORM_LEVEL GREATER_EQUAL 23)
    target_link_options(${CMAKE_PROJECT_NAME} PRIVATE "$<$<CONFIG:Release>:LINKER:--pack-dyn-relocs=android>")
endif()

set_source_files_properties(explorer/signal_capture.cpp PROPERTIES COMPILE_OPTIONS "-O3")
set_source_files_properties(extern/audio/stb_vorbis.c PROPERTIES LANGUAGE C)

target_include_directories(${CMAKE_PROJECT_NAME}
        PUBLIC
        ${PUBLIC_INCLUDE_DIRS}
        Include
        explorer
        lua
        extern/audio
)

function(add_bnm_variant variant unity_version unity_patch unity_header)
    set(bnm_target "BNM_${variant}")
    set(native_target "BNMNative_${variant}")
    set(namespace_name "BNM_${variant}")
    set(app_namespace "BNMExplorer_${variant}")
    set(entry_name "bnm_init_${variant}")

    add_library(${bnm_target} STATIC ${BNM_SOURCES})
    target_include_directories(${bnm_target} PUBLIC ${BNM_INCLUDE_DIRS})
    target_compile_definitions(${bnm_target} PRIVATE
            BNM=${namespace_name}
            BNM_UNITY_HEADER="Il2CppHeaders/${unity_header}"
            UNITY_VER=${unity_version}
            UNITY_PATCH_VER=${unity_patch}
            BNM_TAG="BNMExplorer"
    )
    set_target_properties(${bnm_target} PROPERTIES POSITION_INDEPENDENT_CODE ON)
    if(bnm_precompile_headers)
        target_precompile_headers(${bnm_target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/extern/BNM-Android/src/private/Internals.hpp")
    endif()

    add_library(${native_target} OBJECT native-lib.cpp)
    if(CMAKE_GENERATOR MATCHES "Ninja")
        set_property(TARGET ${native_target} PROPERTY JOB_POOL_COMPILE bnm_native_pool)
    endif()
    if(ANDROID AND CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND NOT bnm_full_native_debug)
        target_compile_options(${native_target} PRIVATE "$<$<CONFIG:Release>:-g0>")
    endif()
    target_include_directories(${native_target} PRIVATE
            ${PUBLIC_INCLUDE_DIRS}
            ${BNM_INCLUDE_DIRS}
            Include
            explorer
            lua
            extern/audio
    )
    if(BNM_ENABLE_HTTPS)
        target_include_directories(${native_target} PRIVATE ${BNM_OPENSSL_ROOT}/include)
        target_compile_definitions(${native_target} PRIVATE BNM_ENABLE_HTTPS)
    endif()
    target_compile_definitions(${native_target} PRIVATE
            BNM=${namespace_name}
            BNM_UNITY_HEADER="Il2CppHeaders/${unity_header}"
            UNITY_VER=${unity_version}
            UNITY_PATCH_VER=${unity_patch}
            BNM_INIT_ENTRY=${entry_name}
            BNM_APP_NAMESPACE=${app_namespace}
            BNM_TAG="BNMExplorer"
    )
    if(ANDROID AND CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND bnm_compact_release)
        target_compile_options(${native_target} PRIVATE "$<$<CONFIG:Release>:-fno-rtti>")
    endif()
    set_target_properties(${native_target} PROPERTIES POSITION_INDEPENDENT_CODE ON)

    target_sources(${CMAKE_PROJECT_NAME} PRIVATE $<TARGET_OBJECTS:${native_target}>)
    target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE ${bnm_target})
endfunction()

set(bnm_variants "all" CACHE STRING "Unity adapters, comma separated or all")
string(REPLACE "," ";" selected_variants "${bnm_variants}")
list(REMOVE_DUPLICATES selected_variants)
set(variant_file "${CMAKE_CURRENT_SOURCE_DIR}/Include/autodetect/unity_variants.inc")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${variant_file}")
file(STRINGS "${variant_file}" variant_lines)
set(variant_entries "")
set(remaining_variants ${selected_variants})
foreach(line IN LISTS variant_lines)
    if(NOT line MATCHES "^bnm_variant[(]([a-z0-9_]+),([0-9]+),([0-9]+),")
        message(FATAL_ERROR "Invalid Unity adapter: ${line}")
    endif()
    set(name "${CMAKE_MATCH_1}")
    set(version "${CMAKE_MATCH_2}")
    set(patch "${CMAKE_MATCH_3}")
    string(REGEX MATCH "[0-9]+[.][0-9]+[.]h" unity_header "${line}")
    if(NOT unity_header OR NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/extern/BNM-Android/include/BNM/Il2CppHeaders/${unity_header}")
        message(FATAL_ERROR "Missing IL2CPP header for ${name}")
    endif()
    if(bnm_variants STREQUAL "all" OR name IN_LIST selected_variants)
        add_bnm_variant(${name} ${version} ${patch} ${unity_header})
        string(APPEND variant_entries "bnm_entry(${name})\n")
        list(REMOVE_ITEM remaining_variants "${name}")
    endif()
endforeach()
if(NOT variant_entries OR (NOT bnm_variants STREQUAL "all" AND NOT "${remaining_variants}" STREQUAL ""))
    message(FATAL_ERROR "Invalid Unity adapter selection: ${bnm_variants}")
endif()
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/bnm_entries.inc" CONTENT "${variant_entries}")
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

target_link_libraries(${CMAKE_PROJECT_NAME}
        PUBLIC
        android
        log
        dl
        z
        EGL
        GLESv3
        mediandk
        dobby
)

if(BNM_ENABLE_HTTPS)
    target_link_options(${CMAKE_PROJECT_NAME} PRIVATE
            "$<$<CONFIG:Release>:LINKER:--exclude-libs,libssl.a>"
            "$<$<CONFIG:Release>:LINKER:--exclude-libs,libcrypto.a>"
    )
    target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE
            ${BNM_OPENSSL_ROOT}/lib/libssl.a
            ${BNM_OPENSSL_ROOT}/lib/libcrypto.a
    )
endif()
