cmake_minimum_required(VERSION 3.16)
project(TVosSapp VERSION 4.2.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig QUIET)

# Locate SDL2, SDL2_ttf, SDL2_image across Debian 13, MSYS2/MinGW, and MSVC/vcpkg
find_package(SDL2 REQUIRED)
find_package(SDL2_ttf QUIET)
find_package(SDL2_image QUIET)

if(NOT SDL2_ttf_FOUND AND PkgConfig_FOUND)
    pkg_check_modules(SDL2_TTF REQUIRED SDL2_ttf)
endif()
if(NOT SDL2_image_FOUND AND PkgConfig_FOUND)
    pkg_check_modules(SDL2_IMAGE REQUIRED SDL2_image)
endif()

set(TVOSSAPP_SOURCES
    cpp/src/main.cpp
    cpp/src/config.cpp
    cpp/src/renderer.cpp
    cpp/src/tv_os_app.cpp
)

if(WIN32)
    list(APPEND TVOSSAPP_SOURCES cpp/src/platform_windows.cpp)
else()
    list(APPEND TVOSSAPP_SOURCES cpp/src/platform_linux.cpp)
endif()

if(WIN32)
    add_executable(TVosSapp WIN32 ${TVOSSAPP_SOURCES})
else()
    add_executable(TVosSapp ${TVOSSAPP_SOURCES})
    set_target_properties(TVosSapp PROPERTIES OUTPUT_NAME "tvossapp")
endif()

target_include_directories(TVosSapp PRIVATE cpp/src)
target_compile_definitions(TVosSapp PRIVATE
    SDL_MAIN_HANDLED
    TVOS_VERSION="${PROJECT_VERSION}"
)

if(TARGET SDL2::SDL2)
    target_link_libraries(TVosSapp PRIVATE SDL2::SDL2)
else()
    target_include_directories(TVosSapp PRIVATE ${SDL2_INCLUDE_DIRS})
    target_link_libraries(TVosSapp PRIVATE ${SDL2_LIBRARIES})
endif()

if(TARGET SDL2_ttf::SDL2_ttf)
    target_link_libraries(TVosSapp PRIVATE SDL2_ttf::SDL2_ttf)
elseif(TARGET SDL2::SDL2_ttf)
    target_link_libraries(TVosSapp PRIVATE SDL2::SDL2_ttf)
else()
    target_include_directories(TVosSapp PRIVATE ${SDL2_TTF_INCLUDE_DIRS})
    target_link_libraries(TVosSapp PRIVATE ${SDL2_TTF_LIBRARIES})
endif()

if(TARGET SDL2_image::SDL2_image)
    target_link_libraries(TVosSapp PRIVATE SDL2_image::SDL2_image)
elseif(TARGET SDL2::SDL2_image)
    target_link_libraries(TVosSapp PRIVATE SDL2::SDL2_image)
else()
    target_include_directories(TVosSapp PRIVATE ${SDL2_IMAGE_INCLUDE_DIRS})
    target_link_libraries(TVosSapp PRIVATE ${SDL2_IMAGE_LIBRARIES})
endif()

if(WIN32)
    target_link_libraries(TVosSapp PRIVATE ole32 shell32 uuid shlwapi winmm iphlpapi ws2_32)
    if(MINGW)
        target_link_options(TVosSapp PRIVATE -static-libgcc -static-libstdc++)
    endif()
else()
    find_package(Threads REQUIRED)
    target_link_libraries(TVosSapp PRIVATE Threads::Threads dl)
endif()

# Companion CLI tool for adding apps directly from any terminal
if(WIN32)
    add_executable(tvos-add
        cpp/src/tvos_add.cpp
        cpp/src/config.cpp
        cpp/src/platform_windows.cpp
    )
else()
    add_executable(tvos-add
        cpp/src/tvos_add.cpp
        cpp/src/config.cpp
        cpp/src/platform_linux.cpp
    )
endif()
target_include_directories(tvos-add PRIVATE cpp/src)

if(WIN32)
    target_link_libraries(tvos-add PRIVATE ole32 shell32 uuid shlwapi winmm iphlpapi ws2_32)
    if(MINGW)
        target_link_options(tvos-add PRIVATE -static-libgcc -static-libstdc++)
    endif()
endif()

install(TARGETS TVosSapp tvos-add RUNTIME DESTINATION bin)
if(UNIX AND NOT APPLE)
    install(FILES packaging/tvossapp.desktop DESTINATION share/applications)
endif()
