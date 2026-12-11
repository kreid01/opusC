
cmake_minimum_required(VERSION 3.20)

project(opusC LANGUAGES C CXX)


set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(glfw3 REQUIRED)
find_package(glm REQUIRED)

# GLAD
add_library(glad STATIC
    src/glad.c
)

target_include_directories(glad PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# ImGuizmo (vendored from CedricGuillemet/ImGuizmo; uses the project's ImGui build)
add_library(imguizmo STATIC
    external/imguizmo_vendor/ImGuizmo.cpp
)
target_include_directories(imguizmo PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/external/imguizmo_vendor
    ${CMAKE_CURRENT_SOURCE_DIR}/external/imgui
)

# ImGui
set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/external/imgui)

# Executable
add_executable(opusC
    main.cpp
    modes/maker_scene.cpp
    modes/maker3d.cpp
    modes/maker2d.cpp
    scenes/scenes.cpp
    physics/physics.cpp
    prefabs/prefab.cpp
    sprite_tools/sprite_sheet_editor.cpp
    ui/ui_canvas.cpp
    ui/editor_ui.cpp
    ecs/preview_runtime.cpp
    ecs/input_system.cpp
    scripts/script_runtime.cpp
    audio/audio.cpp
    vfx/vfx_library.cpp
    vfx/vfx_renderer.cpp
    vfx/vfx_editor.cpp
    attacks/attack_library.cpp
    attacks/attack_editor.cpp
    resource_manager/resource_manager.cpp
    renderer/sprite_renderer.cpp
    logger/logger.cpp
)

# Header directories
target_include_directories(opusC PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/meshes
    ${CMAKE_CURRENT_SOURCE_DIR}/shader
    ${CMAKE_CURRENT_SOURCE_DIR}/json
    ${CMAKE_CURRENT_SOURCE_DIR}/object
    ${CMAKE_CURRENT_SOURCE_DIR}/modes
    ${CMAKE_CURRENT_SOURCE_DIR}/scenes
    ${CMAKE_CURRENT_SOURCE_DIR}/physics
    ${CMAKE_CURRENT_SOURCE_DIR}/prefabs
    ${CMAKE_CURRENT_SOURCE_DIR}/sprite_tools
    ${CMAKE_CURRENT_SOURCE_DIR}/ui
    ${CMAKE_CURRENT_SOURCE_DIR}/audio
    ${CMAKE_CURRENT_SOURCE_DIR}/vfx
    ${CMAKE_CURRENT_SOURCE_DIR}/attacks
    ${CMAKE_CURRENT_SOURCE_DIR}/scripts
    ${CMAKE_CURRENT_SOURCE_DIR}/texture
    ${CMAKE_CURRENT_SOURCE_DIR}/resource_manager
    ${CMAKE_CURRENT_SOURCE_DIR}/logger
    ${CMAKE_CURRENT_SOURCE_DIR}/handlers
    ${CMAKE_CURRENT_SOURCE_DIR}/renderer
    ${CMAKE_CURRENT_SOURCE_DIR}/external/miniaudio
    ${CMAKE_CURRENT_SOURCE_DIR}/external/stb
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
)

# ImGui sources
target_sources(opusC PRIVATE
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp

)

target_sources(opusC PRIVATE
    external/imgui/misc/cpp/imgui_stdlib.cpp
)

# Assets
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/assets
    DESTINATION ${CMAKE_CURRENT_BINARY_DIR}
)

# Linking
target_link_libraries(opusC PRIVATE
    glad
    imguizmo
    glfw
    glm::glm
)


find_package(nlohmann_json REQUIRED)

target_link_libraries(opusC PRIVATE nlohmann_json::nlohmann_json)

target_compile_definitions(opusC PRIVATE
    GL_SILENCE_DEPRECATION
    "OPUSC_SCRIPT_COMPILER=\"${CMAKE_CXX_COMPILER}\""
)
target_link_libraries(opusC PRIVATE ${CMAKE_DL_LIBS})
