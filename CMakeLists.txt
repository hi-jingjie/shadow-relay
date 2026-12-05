cmake_minimum_required(VERSION 3.24)
project(ShadowRelay LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(relay_rules src/game.cpp src/progress.cpp src/editor.cpp)
target_include_directories(relay_rules PUBLIC src)
target_compile_features(relay_rules PUBLIC cxx_std_17)

include(CTest)
if(BUILD_TESTING)
    add_executable(relay_rules_test tests/game_test.cpp)
    target_link_libraries(relay_rules_test PRIVATE relay_rules)
    add_test(NAME relay_rules COMMAND relay_rules_test)

    add_executable(relay_progress_test tests/progress_test.cpp)
    target_link_libraries(relay_progress_test PRIVATE relay_rules)
    add_test(NAME relay_progress COMMAND relay_progress_test)

    add_executable(relay_editor_test tests/editor_test.cpp)
    target_link_libraries(relay_editor_test PRIVATE relay_rules)
    add_test(NAME relay_editor COMMAND relay_editor_test)
endif()

include(FetchContent)
set(BUILD_EXAMPLES OFF CACHE BOOL "Build raylib examples")
FetchContent_Declare(raylib
    URL https://codeload.github.com/raysan5/raylib/tar.gz/refs/tags/5.5
    URL_HASH SHA256=aea98ecf5bc5c5e0b789a76de0083a21a70457050ea4cc2aec7566935f5e258e
)
FetchContent_MakeAvailable(raylib)

add_executable(ShadowRelay WIN32 src/main.cpp)
target_link_libraries(ShadowRelay PRIVATE relay_rules raylib)
if(WIN32)
    target_sources(ShadowRelay PRIVATE src/windows_input.cpp)
    target_link_libraries(ShadowRelay PRIVATE imm32)
endif()
if(MSVC)
    target_compile_options(ShadowRelay PRIVATE /utf-8)
    target_link_options(ShadowRelay PRIVATE /ENTRY:mainCRTStartup)
elseif(MINGW)
    target_link_options(ShadowRelay PRIVATE -static -static-libgcc -static-libstdc++)
endif()
