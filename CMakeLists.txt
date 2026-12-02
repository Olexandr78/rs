cmake_minimum_required(VERSION 3.21)
project(RetroStation VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Multimedia)

add_executable(retrostation
    src/main.cpp
)

target_include_directories(retrostation PRIVATE third_party/libretro)
target_link_libraries(retrostation PRIVATE Qt6::Widgets Qt6::Multimedia)

if(WIN32)
    target_link_libraries(retrostation PRIVATE Xinput9_1_0 dinput8 dxguid)
endif()

if(WIN32)
    set_target_properties(retrostation PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

add_custom_command(TARGET retrostation POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/tools
            $<TARGET_FILE_DIR:retrostation>/tools
)
install(TARGETS retrostation RUNTIME DESTINATION bin)
install(DIRECTORY tools/ DESTINATION bin/tools)
