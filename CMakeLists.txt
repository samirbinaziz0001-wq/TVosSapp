cmake_minimum_required(VERSION 3.16)
project(TVosSapp VERSION 4.2.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig QUIET)

set(TVOSSAPP_SOURCES
    cpp/src/main.cpp
    cpp/src/config.cpp
    cpp/src/browser_engine.cpp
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

target_include_directories(TVosSapp PRIVATE cpp/src cpp/third_party)
target_compile_definitions(TVosSapp PRIVATE
    SDL_MAIN_HANDLED
    TVOS_VERSION="${PROJECT_VERSION}"
)

if(WIN32 AND MINGW)
    # Build a 100% standalone static Windows .exe with zero MinGW/SDL2 DLL errors
    if(PkgConfig_FOUND)
        execute_process(
            COMMAND ${PKG_CONFIG_EXECUTABLE} --static --cflags-only-I SDL2_ttf sdl2
            OUTPUT_VARIABLE WIN_SDL_INC_RAW
            OUTPUT_STRIP_TRAILING_WHITESPACE
        )
        execute_process(
            COMMAND ${PKG_CONFIG_EXECUTABLE} --static --libs SDL2_ttf sdl2
            OUTPUT_VARIABLE WIN_SDL_LIBS_RAW
            OUTPUT_STRIP_TRAILING_WHITESPACE
        )
        string(REPLACE "-I" "" WIN_SDL_INC_RAW "${WIN_SDL_INC_RAW}")
        string(REPLACE "-lSDL2main" "" WIN_SDL_LIBS_RAW "${WIN_SDL_LIBS_RAW}")
        string(REPLACE "-mwindows" "" WIN_SDL_LIBS_RAW "${WIN_SDL_LIBS_RAW}")
        string(REPLACE "-Wl,-Bdynamic" "" WIN_SDL_LIBS_RAW "${WIN_SDL_LIBS_RAW}")
        separate_arguments(WIN_SDL_INC UNIX_COMMAND "${WIN_SDL_INC_RAW}")
        separate_arguments(WIN_SDL_LIBS UNIX_COMMAND "${WIN_SDL_LIBS_RAW}")
        target_include_directories(TVosSapp PRIVATE ${WIN_SDL_INC})
        target_link_options(TVosSapp PRIVATE -static -static-libgcc -static-libstdc++)
        target_link_libraries(TVosSapp PRIVATE
            -Wl,-Bstatic
            -Wl,--start-group
            ${WIN_SDL_LIBS}
            -lwinpthread
            -Wl,--end-group
            ole32 oleaut32 shell32 uuid shlwapi winmm iphlpapi ws2_32 imm32 version setupapi rpcrt4 gdi32 user32 advapi32 usp10 dwrite cfgmgr32 hid bcrypt
        )
    else()
        find_package(SDL2 REQUIRED)
        find_package(SDL2_ttf REQUIRED)
        target_link_options(TVosSapp PRIVATE -static -static-libgcc -static-libstdc++)
        if(TARGET SDL2::SDL2-static AND TARGET SDL2_ttf::SDL2_ttf-static)
            target_link_libraries(TVosSapp PRIVATE -Wl,-Bstatic SDL2_ttf::SDL2_ttf-static SDL2::SDL2-static -lwinpthread)
        else()
            target_link_libraries(TVosSapp PRIVATE -Wl,-Bstatic SDL2_ttf::SDL2_ttf SDL2::SDL2 -lwinpthread)
        endif()
        target_link_libraries(TVosSapp PRIVATE ole32 oleaut32 shell32 uuid shlwapi winmm iphlpapi ws2_32 imm32 version setupapi rpcrt4 gdi32 user32 advapi32 usp10 dwrite cfgmgr32 hid bcrypt)
    endif()
else()
    find_package(SDL2 REQUIRED)
    find_package(SDL2_ttf QUIET)
    if(NOT SDL2_ttf_FOUND AND PkgConfig_FOUND)
        pkg_check_modules(SDL2_TTF REQUIRED SDL2_ttf)
    endif()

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

    find_package(Threads REQUIRED)
    target_link_libraries(TVosSapp PRIVATE Threads::Threads dl)

    # Debian/Linux No Mouse Edition (disables & hides mouse cursor completely when fullscreen opens)
    add_executable(tvossapp-nomouse ${TVOSSAPP_SOURCES})
    set_target_properties(tvossapp-nomouse PROPERTIES OUTPUT_NAME "tvossapp-nomouse")
    target_include_directories(tvossapp-nomouse PRIVATE cpp/src cpp/third_party)
    target_compile_definitions(tvossapp-nomouse PRIVATE
        SDL_MAIN_HANDLED
        TVOS_VERSION="${PROJECT_VERSION}"
        TVOS_NO_MOUSE=1
    )
    if(TARGET SDL2::SDL2)
        target_link_libraries(tvossapp-nomouse PRIVATE SDL2::SDL2)
    else()
        target_include_directories(tvossapp-nomouse PRIVATE ${SDL2_INCLUDE_DIRS})
        target_link_libraries(tvossapp-nomouse PRIVATE ${SDL2_LIBRARIES})
    endif()
    if(TARGET SDL2_ttf::SDL2_ttf)
        target_link_libraries(tvossapp-nomouse PRIVATE SDL2_ttf::SDL2_ttf)
    elseif(TARGET SDL2::SDL2_ttf)
        target_link_libraries(tvossapp-nomouse PRIVATE SDL2::SDL2_ttf)
    else()
        target_include_directories(tvossapp-nomouse PRIVATE ${SDL2_TTF_INCLUDE_DIRS})
        target_link_libraries(tvossapp-nomouse PRIVATE ${SDL2_TTF_LIBRARIES})
    endif()
    target_link_libraries(tvossapp-nomouse PRIVATE Threads::Threads dl)
endif()

# Companion CLI tool for adding apps directly from any terminal
if(WIN32)
    add_executable(tvos-add
        cpp/src/tvos_add.cpp
        cpp/src/config.cpp
        cpp/src/browser_engine.cpp
        cpp/src/platform_windows.cpp
    )
    if(MINGW)
        target_link_options(tvos-add PRIVATE -static -static-libgcc -static-libstdc++)
        target_link_libraries(tvos-add PRIVATE -Wl,-Bstatic -lwinpthread ole32 shell32 uuid shlwapi winmm iphlpapi ws2_32)
    else()
        target_link_libraries(tvos-add PRIVATE ole32 shell32 uuid shlwapi winmm iphlpapi ws2_32)
    endif()
else()
    add_executable(tvos-add
        cpp/src/tvos_add.cpp
        cpp/src/config.cpp
        cpp/src/browser_engine.cpp
        cpp/src/platform_linux.cpp
    )
endif()
target_include_directories(tvos-add PRIVATE cpp/src)

install(TARGETS TVosSapp tvos-add RUNTIME DESTINATION bin)
if(UNIX AND NOT APPLE)
    install(FILES packaging/tvossapp.desktop DESTINATION share/applications)
endif()
