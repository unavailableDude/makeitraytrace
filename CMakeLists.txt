cmake_minimum_required(VERSION 3.16)
project(Raytracer LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Default to a debug build (matches the old "-O0 -g" flags) unless told otherwise
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

if(MINGW)
    # Windows/MinGW: bundle the GCC runtime into the exe
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -static-libgcc -static-libstdc++")
endif()

if(APPLE)
    # Apple marks OpenGL as deprecated; silence the flood of warnings
    add_compile_definitions(GL_SILENCE_DEPRECATION)
endif()

#### Dependencies ####

# SDL2
#  - Windows (MinGW): the SDL2 MinGW dev package bundled in lib/SDL2.
#  - macOS / Linux:   the system SDL2 (e.g. `brew install sdl2`); if it isn't
#                     installed, it is downloaded and built automatically.
if(WIN32 AND MINGW)
    set(SDL2_DIR ${CMAKE_CURRENT_LIST_DIR}/lib/SDL2/cmake)
    find_package(SDL2 REQUIRED CONFIG)
else()
    if(APPLE)
        list(APPEND CMAKE_PREFIX_PATH /opt/homebrew /usr/local)
    endif()
    find_package(SDL2 CONFIG QUIET)
    if(SDL2_FOUND)
        message(STATUS "Using system SDL2 ${SDL2_VERSION}")
    else()
        message(STATUS "System SDL2 not found - downloading and building SDL2 from source")
        include(FetchContent)
        set(SDL_SHARED ON  CACHE BOOL "" FORCE)
        set(SDL_STATIC OFF CACHE BOOL "" FORCE)
        set(SDL_TEST   OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(SDL2
            GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
            GIT_TAG        release-2.32.4
            GIT_SHALLOW    TRUE
        )
        FetchContent_MakeAvailable(SDL2)
    endif()
endif()

# OpenGL
find_package(OpenGL REQUIRED)

# GLM (header-only)
add_library(glm_lib INTERFACE)
target_include_directories(glm_lib INTERFACE ${CMAKE_CURRENT_LIST_DIR}/lib/glm)

# GLAD
add_library(glad_lib STATIC lib/glad/src/glad.c)
target_include_directories(glad_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/lib/glad/include)
target_link_libraries(glad_lib PUBLIC OpenGL::GL ${CMAKE_DL_LIBS})

# ImGui (git submodule in lib/imgui)
set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lib/imgui)
if(NOT EXISTS ${IMGUI_DIR}/imgui.cpp)
    message(FATAL_ERROR
        "lib/imgui is empty - the ImGui submodule hasn't been downloaded.\n"
        "Run this in the project folder, then configure again:\n"
        "    git submodule update --init --recursive")
endif()
add_library(imgui_lib STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_sdl2.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(imgui_lib PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends)
target_link_libraries(imgui_lib PUBLIC SDL2::SDL2 OpenGL::GL ${CMAKE_DL_LIBS})

#### MIRT core library ####

set(MIRT_CORE_SOURCES
    src/Camera.cpp
    src/Canvas.cpp
    src/Color4.cpp
    src/ComputeShaderProgram.cpp
    src/Material.cpp
    src/OpenGLLayer.cpp
    src/Ray.cpp
    src/RayHit.cpp
    src/Renderer.cpp
    src/Scene.cpp
    src/ShaderLoader.cpp
    src/ShaderProgram.cpp
    src/Sphere.cpp
    src/PointLight.cpp
    src/Vec4.cpp
    src/Window.cpp
)

add_library(MIRT_CORE STATIC ${MIRT_CORE_SOURCES})
target_include_directories(MIRT_CORE PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(MIRT_CORE PUBLIC glm_lib glad_lib imgui_lib SDL2::SDL2 OpenGL::GL)
target_compile_options(MIRT_CORE PUBLIC $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall>)

#### Main program ####

add_executable(raytracer src/main.cpp)
if(TARGET SDL2::SDL2main)
    target_link_libraries(raytracer PRIVATE SDL2::SDL2main)
endif()
target_link_libraries(raytracer PRIVATE MIRT_CORE)

if(MINGW)
    target_link_options(raytracer PRIVATE -mconsole)
endif()
if(WIN32)
    # copy SDL2.dll next to the exe so it runs straight from the build folder
    add_custom_command(TARGET raytracer POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:SDL2::SDL2> $<TARGET_FILE_DIR:raytracer>
    )
endif()

#### Testing ####

enable_testing()

# test_Canvas writes ../outputPPM/output.ppm relative to where it is run (the build folder)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/outputPPM)

file(GLOB TEST_SOURCES CONFIGURE_DEPENDS "test/test_*.cpp")

add_custom_target(build_tests)
foreach(test_file ${TEST_SOURCES})
    get_filename_component(test_name ${test_file} NAME_WE)
    add_executable(${test_name} ${test_file})
    if(test_name STREQUAL "test_Renderer" AND TARGET SDL2::SDL2main)
        target_link_libraries(${test_name} PRIVATE SDL2::SDL2main)
    endif()
    target_link_libraries(${test_name} PRIVATE MIRT_CORE)
    if(MINGW)
        target_link_options(${test_name} PRIVATE -mconsole)
    endif()
    set_target_properties(${test_name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests)
    add_dependencies(build_tests ${test_name})

    # The renderer needs OpenGL 4.3 compute shaders, which macOS doesn't support
    # (it stops at OpenGL 4.1), so its test is built but not run on macOS.
    if(APPLE AND test_name STREQUAL "test_Renderer")
        continue()
    endif()
    add_test(NAME ${test_name} COMMAND ${test_name} WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
endforeach()
