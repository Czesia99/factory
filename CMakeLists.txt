cmake_minimum_required(VERSION 3.30)

project(factory VERSION 1.0)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(LIB_DIR ${CMAKE_SOURCE_DIR}/libs)

include_directories(
    ${LIB_DIR}/stb
    ${LIB_DIR}/rapidjson
)

#Vulkan
find_package(Vulkan REQUIRED)

add_library(VulkanConfig INTERFACE)
target_compile_definitions(VulkanConfig INTERFACE
    VULKAN_HPP_DISPATCH_LOADER_DYNAMIC=1
    VULKAN_HPP_NO_STRUCT_CONSTRUCTORS=1
    VULKAN_HPP_NO_SPACESHIP_OPERATOR=1
)
target_link_libraries(VulkanConfig INTERFACE Vulkan::Vulkan)

#GLFW
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(${LIB_DIR}/glfw-3.4)
include_directories(${LIB_DIR}/glfw-3.4/deps)

#GLM
add_subdirectory(${LIB_DIR}/glm)

#VMA
add_subdirectory(${LIB_DIR}/vma)

#SPIRV-Reflect
add_library(spirv_reflect STATIC
    "${LIB_DIR}/SPIRV-Reflect/spirv_reflect.c"
)

target_include_directories(spirv_reflect PUBLIC
    "${LIB_DIR}/SPIRV-Reflect"
)

#ASSIMP
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_SAMPLES OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ZLIB ON CACHE BOOL "" FORCE)
add_subdirectory(${LIB_DIR}/assimp)
include_directories(${LIB_DIR}/assimp/include)

#IMGUI
set(IMGUI_DIR ${LIB_DIR}/imgui-docking)
include_directories(${IMGUI_DIR} ${IMGUI_DIR}/backends ..)

#SOURCES
set(SRC
    src/main.cpp
    mvel/tools/stb.cpp
    mvel/vkapi/vma.cpp
    mvel/MvelEngine.cpp
    mvel/vkapi/Instance.cpp
    mvel/vkapi/Device.cpp
    mvel/vkapi/GpuAllocator.cpp
    mvel/vkapi/WindowSurface.cpp
    mvel/vkapi/Swapchain.cpp
    mvel/vkapi/Pipeline.cpp
    mvel/vkapi/ResourceManager.cpp
    mvel/vkapi/Renderer.cpp
    mvel/InputManager.cpp
    mvel/scene/Camera.cpp
    mvel/scene/Scene.cpp
    mvel/scene/Skybox.cpp
    mvel/editor/EditorUI.cpp
    mvel/editor/SettingsUI.cpp
    mvel/editor/HierarchyUI.cpp
    mvel/editor/MaterialUI.cpp
    mvel/loaders/AssimpLoader.cpp
    mvel/loaders/ShapeLoader.cpp
    mvel/loaders/MapLoader.cpp
    mvel/ecs/EntityManager.cpp
    mvel/ecs/systems/RenderSystem.cpp
    mvel/ecs/systems/BoxColliderSystem.cpp
    src/TestScene.cpp
    src/Clouds.cpp
)

set(IMGUI_SRC
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_vulkan.cpp
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/misc/cpp/imgui_stdlib.cpp
    ${LIB_DIR}/ImGuiFileDialog/ImGuiFileDialog.cpp
)

# file(GLOB SRC_SHADERS "${CMAKE_CURRENT_SOURCE_DIR}/sigel/shaders/*.slang")
# set(SRC_SHADERS
#     "${CMAKE_CURRENT_SOURCE_DIR}/sigel/shaders/shader.slang"
# )

# function (add_slang_shader_target TARGET)
#   cmake_parse_arguments ("SHADER" "" "" "SOURCES" ${ARGN})
#   set (SHADERS_DIR ${CMAKE_CURRENT_LIST_DIR}/sigel/shaders)
#   set (ENTRY_POINTS -entry vertMain -entry fragMain)
#   add_custom_command (
#           OUTPUT ${SHADERS_DIR}
#           COMMAND ${CMAKE_COMMAND} -E make_directory ${SHADERS_DIR}
#   )
#   add_custom_command (
#           OUTPUT  ${SHADERS_DIR}/slang.spv
#           COMMAND ${SLANGC_EXECUTABLE} ${SHADER_SOURCES} -target spirv -profile spirv_1_4 -emit-spirv-directly -fvk-use-entrypoint-name ${ENTRY_POINTS} -o slang.spv
#           WORKING_DIRECTORY ${SHADERS_DIR}
#           DEPENDS ${SHADERS_DIR} ${SHADER_SOURCES}
#           COMMENT "Compiling Slang Shaders"
#           VERBATIM
#   )
#   add_custom_target (${TARGET} DEPENDS ${SHADERS_DIR}/slang.spv)
# endfunction()

# add_slang_shader_target(foo SOURCES ${SRC_SHADERS})

option(ENABLE_ASAN "Enable AddressSanitizer" OFF)

add_executable(${PROJECT_NAME} ${SRC} ${IMGUI_SRC})
target_include_directories(${PROJECT_NAME} PRIVATE ${LIB_DIR}/ImGuiFileDialog)
# add_dependencies(${PROJECT_NAME} foo)

#asan
if(ENABLE_ASAN)
    if(MSVC)
        target_compile_options(${PROJECT_NAME} PRIVATE /fsanitize=address)
        target_link_options(${PROJECT_NAME} PRIVATE /INCREMENTAL:NO)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
        target_compile_options(${PROJECT_NAME} PRIVATE
            -fsanitize=address
            -fno-omit-frame-pointer
        )
        target_link_options(${PROJECT_NAME} PRIVATE -fsanitize=address)
    endif()
endif()

option(FACTORY_DISABLE_LIBDECOR "Disable libdecor on Wayland" OFF)
if(FACTORY_DISABLE_LIBDECOR)
    target_compile_definitions(${PROJECT_NAME} PRIVATE FACTORY_DISABLE_LIBDECOR)
endif()

#link lib
target_link_libraries(${PROJECT_NAME} PRIVATE
    VulkanConfig
    glfw
    glm
    assimp
    GPUOpen::VulkanMemoryAllocator
    spirv_reflect
)

target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_SOURCE_DIR} SYSTEM PRIVATE ${LIB_DIR})

# set_target_properties(${PROJECT_NAME} PROPERTIES
#     RUNTIME_OUTPUT_DIRECTORY         ${CMAKE_SOURCE_DIR}/build
#     RUNTIME_OUTPUT_DIRECTORY_DEBUG   ${CMAKE_SOURCE_DIR}/build
#     RUNTIME_OUTPUT_DIRECTORY_RELEASE ${CMAKE_SOURCE_DIR}/build
# )
