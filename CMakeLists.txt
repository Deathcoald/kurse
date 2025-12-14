cmake_minimum_required(VERSION 3.16)
project(fastelf LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK REQUIRED gtk+-3.0)

add_executable(fastelf
    src/main.cpp
    src/elf_parse.cpp
    src/memory_manager.cpp
    src/dep_resolver.cpp
    src/cache_manager.cpp
    src/reloc_optimizer.cpp
)
target_link_libraries(fastelf PUBLIC dl)

add_executable(fastelf_gui
    src/fastelf_gui.cpp
)

target_include_directories(fastelf_gui PRIVATE ${GTK_INCLUDE_DIRS})
target_link_libraries(fastelf_gui PRIVATE ${GTK_LIBRARIES})
add_definitions(${GTK_CFLAGS_OTHER})

add_custom_target(run-gui
    COMMAND env -i
        HOME=$ENV{HOME}
        DISPLAY=$ENV{DISPLAY}
        XAUTHORITY=$ENV{XAUTHORITY}
        PATH=/usr/bin:/bin
        ${CMAKE_BINARY_DIR}/fastelf_gui
    DEPENDS fastelf_gui
)
