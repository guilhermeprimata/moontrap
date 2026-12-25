cmake_minimum_required(VERSION 3.20)
project(moontrap C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(MTR_BUILD_TESTS "Build unit tests" ON)
option(MTR_BUILD_TOOLS "Build offline render and verification tools" ON)
option(MTR_ENABLE_SANITIZERS "Enable ASan + UBSan (Linux GCC/Clang)" OFF)
option(MTR_BUILD_WEB "Build Emscripten WebAssembly module" OFF)

if (CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Werror)
    if (MTR_ENABLE_SANITIZERS)
        add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    endif()
endif()

file(GLOB_RECURSE MTR_CORE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/core/*.c"
)

add_library(mtr_core STATIC ${MTR_CORE_SOURCES})
target_include_directories(mtr_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/core/include"
)
if (UNIX AND NOT EMSCRIPTEN)
    target_link_libraries(mtr_core PUBLIC m)
endif()

if (MTR_BUILD_TESTS AND NOT EMSCRIPTEN)
    enable_testing()
    add_library(mtr_hal_test STATIC
        "${CMAKE_CURRENT_SOURCE_DIR}/platform/test/mtr_hal_test.c"
    )
    target_include_directories(mtr_hal_test PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/hal"
        "${CMAKE_CURRENT_SOURCE_DIR}/core/include"
    )

    function(mtr_add_test name src)
        add_executable(${name} "${CMAKE_CURRENT_SOURCE_DIR}/${src}")
        target_include_directories(${name} PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mtr_test"
            "${CMAKE_CURRENT_SOURCE_DIR}/hal"
        )
        target_link_libraries(${name} PRIVATE mtr_core mtr_hal_test)
        if (UNIX AND NOT APPLE)
            target_link_libraries(${name} PRIVATE m)
        endif()
        add_test(NAME ${name} COMMAND ${name})
    endfunction()

    mtr_add_test(test_moontrap_core tests/unit/test_moontrap_core.c)
endif()

if (MTR_BUILD_TOOLS AND NOT EMSCRIPTEN)
    add_executable(mtr_verify "${CMAKE_CURRENT_SOURCE_DIR}/tools/verify_suite/mtr_verify.c")
    target_link_libraries(mtr_verify PRIVATE mtr_core)
    if (UNIX AND NOT APPLE)
        target_link_libraries(mtr_verify PRIVATE m)
    endif()
    set_target_properties(mtr_verify PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tools")
endif()

if (EMSCRIPTEN OR MTR_BUILD_WEB)
    add_executable(moontrap_web "${CMAKE_CURRENT_SOURCE_DIR}/platform/web/main_web.c")
    target_include_directories(moontrap_web PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/hal")
    target_link_libraries(moontrap_web PRIVATE mtr_core)
    set_target_properties(moontrap_web PROPERTIES OUTPUT_NAME "moontrap" SUFFIX ".js")
    target_link_options(moontrap_web PRIVATE
        "-sMODULARIZE=1"
        "-sEXPORT_NAME=MoonTrapModule"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sEXPORTED_FUNCTIONS=['_malloc','_free','_mtr_web_init','_mtr_web_process','_mtr_web_service','_mtr_web_render','_mtr_web_fb_rgba','_mtr_web_button','_mtr_web_key','_mtr_web_encoder','_mtr_web_btn_led','_mtr_web_key_led']"
        "-sEXPORTED_RUNTIME_METHODS=['HEAPF32','HEAPU8']"
    )
endif()
