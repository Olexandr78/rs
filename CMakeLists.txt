cmake_minimum_required(VERSION 3.24)

project(RetroStation VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets)

qt_add_executable(RetroStation
    src/main.cpp
    src/frontend/MainWindow.cpp
    src/frontend/MainWindow.h
    src/library/GameScanner.cpp
    src/library/GameScanner.h
    src/library/GameEntry.h
    src/storage/MemoryCardManager.cpp
    src/storage/MemoryCardManager.h
    src/storage/DiscDriveManager.cpp
    src/storage/DiscDriveManager.h
)

target_include_directories(RetroStation PRIVATE src)
target_link_libraries(RetroStation PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)

if(MSVC)
    target_compile_options(RetroStation PRIVATE /W4 /permissive-)
else()
    target_compile_options(RetroStation PRIVATE -Wall -Wextra -Wpedantic)
endif()

install(TARGETS RetroStation
    BUNDLE DESTINATION .
    RUNTIME DESTINATION bin
)
