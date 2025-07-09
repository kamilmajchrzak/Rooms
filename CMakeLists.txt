cmake_minimum_required(VERSION 3.31)
project(Rooms)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Jeśli raylib jest zainstalowane przez system (np. brew lub apt)
find_package(raylib REQUIRED)

# Dodajemy main.cpp jako główny plik źródłowy
#add_executable(Rooms main.cpp)
file(GLOB SOURCES "*.cpp")
add_executable(Rooms ${SOURCES}
        IObserver.h
        ISubject.h)

# Linkowanie raylib i jego zależności
target_link_libraries(Rooms raylib)

# Opcjonalnie (przy niektórych instalacjach) trzeba dodać dodatkowe biblioteki:
# macOS (OpenGL i inne):
if(APPLE)
    target_link_libraries(Rooms "-framework OpenGL" "-framework Cocoa" "-framework IOKit" "-framework CoreVideo")
endif()

# Linux (czasem trzeba dołączyć dodatkowe biblioteki ręcznie):
# target_link_libraries(Rooms m pthread dl GL X11 Xrandr Xinerama Xi Xxf86vm Xcursor)