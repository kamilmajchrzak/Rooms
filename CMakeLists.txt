cmake_minimum_required(VERSION 3.30)
project(Rooms)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Zawsze włącz debug symbols, niezależnie od build type (można ograniczyć do Debug niżej)
set(CMAKE_BUILD_WITH_INSTALL_RPATH ON)  # ułatwia linkage bibliotek

file(GLOB SOURCES "*.cpp")

if(EMSCRIPTEN)
    include(FetchContent)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
    set(PLATFORM "Web" CACHE STRING "" FORCE)

    FetchContent_Declare(
        raylib
        GIT_REPOSITORY https://github.com/raysan5/raylib.git
        GIT_TAG 5.5
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(raylib)

    add_executable(Rooms ${SOURCES})
    target_link_libraries(Rooms raylib)

    set_target_properties(Rooms PROPERTIES
        SUFFIX ".html"
        OUTPUT_NAME "index"
    )

    target_link_options(Rooms PRIVATE
        -sUSE_GLFW=3
        -sASYNCIFY
        -sALLOW_MEMORY_GROWTH=1
        -sFORCE_FILESYSTEM=1
        -lidbfs.js
        --shell-file "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
    )
    set_property(TARGET Rooms APPEND PROPERTY LINK_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
    )

    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        target_compile_options(Rooms PRIVATE -O0 -g)
    else()
        target_compile_options(Rooms PRIVATE -O2)
    endif()
else()
    find_package(raylib REQUIRED)

    add_executable(Rooms ${SOURCES})
    target_link_libraries(Rooms raylib)

    if(APPLE)
        # macOS dependencies
        target_link_libraries(Rooms
                "-framework OpenGL"
                "-framework Cocoa"
                "-framework IOKit"
                "-framework CoreVideo"
        )

        # 🔥 Włącz debug info i sanitizery TYLKO dla Debug
        if(CMAKE_BUILD_TYPE STREQUAL "Debug")
            target_compile_options(Rooms PRIVATE -g -O0 -fno-omit-frame-pointer -fsanitize=undefined)
            target_link_options(Rooms PRIVATE -g -fsanitize=undefined)

            # Sanitizery — OK, ale mogą spowalniać i zakłócać Instruments
            # target_compile_options(Rooms PRIVATE -fsanitize=address,undefined)
            # target_link_options(Rooms PRIVATE -fsanitize=address,undefined)
        endif()

        # 🛠️ Automatyczne generowanie .dSYM po budowie (dla Debug)
        if(CMAKE_BUILD_TYPE STREQUAL "Debug")
            add_custom_command(TARGET Rooms POST_BUILD
                    COMMAND dsymutil $<TARGET_FILE:Rooms> -o $<TARGET_FILE:Rooms>.dSYM
                    COMMENT "Generating dSYM for Instruments..."
            )
        endif()
    endif()
endif()
