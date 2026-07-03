cmake_minimum_required(VERSION 3.15)
project(CheatDemo VERSION 1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# MSVC: treat source files as UTF-8
if(MSVC)
    add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:/utf-8>")
endif()

# --- Lua source files (embed into cheat_dll) ---
file(GLOB LUA_SOURCES "${CMAKE_SOURCE_DIR}/lua54/src/*.c")
list(REMOVE_ITEM LUA_SOURCES
    "${CMAKE_SOURCE_DIR}/lua54/src/lua.c"
    "${CMAKE_SOURCE_DIR}/lua54/src/ltests.c"
    "${CMAKE_SOURCE_DIR}/lua54/src/onelua.c"
)

# output directory for all binaries + scripts
set(OUT_DIR "${CMAKE_BINARY_DIR}/bin")

# --- test_target: the "game" process (GUI subsystem) ---
add_executable(test_target WIN32 test_target/main.cpp)
set_target_properties(test_target PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${OUT_DIR}"
)

# --- injector: pushes cheat_dll into target process ---
add_executable(injector injector/main.cpp)
set_target_properties(injector PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${OUT_DIR}"
)

# --- cheat_dll: injected DLL with embedded Lua engine ---
add_library(cheat_dll SHARED
    cheat_dll/dllmain.cpp
    cheat_dll/lua_api.cpp
    ${LUA_SOURCES}
)
target_include_directories(cheat_dll PRIVATE "${CMAKE_SOURCE_DIR}/lua54/src")
set_target_properties(cheat_dll PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${OUT_DIR}"
)

# --- console: pipe client, sends commands on hotkeys ---
add_executable(console console/main.cpp)
set_target_properties(console PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${OUT_DIR}"
)

# --- copy scripts/ next to cheat_dll after build ---
foreach(tgt cheat_dll console injector test_target)
    add_custom_command(TARGET ${tgt} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/scripts"
            "$<TARGET_FILE_DIR:${tgt}>/scripts"
    )
endforeach()
