cmake_minimum_required(VERSION 3.30)
project(Rooms)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Zawsze włącz debug symbols, niezależnie od build type (można ograniczyć do Debug niżej)
set(CMAKE_BUILD_WITH_INSTALL_RPATH ON)  # ułatwia linkage bibliotek

find_package(raylib REQUIRED)

file(GLOB SOURCES "*.cpp")
add_executable(Rooms ${SOURCES} IObserver.h ISubject.h)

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