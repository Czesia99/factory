cmake_minimum_required(VERSION 3.30)

project(factory VERSION 1.0)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_program(UNHOLYC_EXECUTABLE NAMES unholyc REQUIRED)

set(LIB_DIR ${CMAKE_SOURCE_DIR}/libs)

include_directories(${LIB_DIR}/stb)
include_directories(${LIB_DIR}/tinyobj)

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

#ASSIMP
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_SAMPLES OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(${LIB_DIR}/assimp)
include_directories(${LIB_DIR}/assimp/include)

#IMGUI
set(IMGUI_DIR ${LIB_DIR}/imgui-docking)
include_directories(${IMGUI_DIR} ${IMGUI_DIR}/backends ..)

include(FetchContent)
FetchContent_Declare(imgui_file_dialog
    GIT_REPOSITORY https://github.com/aiekick/ImGuiFileDialog.git
    GIT_TAG ee77f190861193a995435c388682f1512f6fd29a # v0.6.8
    SOURCE_SUBDIR _unused # Compile the library with our existing Dear ImGui sources.
)
FetchContent_MakeAvailable(imgui_file_dialog)

#SOURCES
set(SRC
    src/main.cpp
    mvel/stb.cpp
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
    mvel/Camera.cpp
    mvel/Scene.cpp
    mvel/editor/EditorUI.cpp
    mvel/editor/SettingsUI.cpp
    mvel/editor/HierarchyUI.cpp
    mvel/Loader.cpp
    mvel/ecs/EntityManager.cpp
    mvel/ecs/systems/RenderSystem.cpp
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
    ${imgui_file_dialog_SOURCE_DIR}/ImGuiFileDialog.cpp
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

set(UHC_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/unholyc")
file(GLOB_RECURSE UHC_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.uhc"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.uhh"
)

set(UHC_GENERATED)
foreach(UHC_SOURCE IN LISTS UHC_SOURCES)
    file(RELATIVE_PATH UHC_OUTPUT "${CMAKE_CURRENT_SOURCE_DIR}/src" "${UHC_SOURCE}")
    string(REGEX REPLACE "\\.uhc$" ".cc" UHC_OUTPUT "${UHC_OUTPUT}")
    string(REGEX REPLACE "\\.uhh$" ".hh" UHC_OUTPUT "${UHC_OUTPUT}")
    list(APPEND UHC_GENERATED "${UHC_OUTPUT_DIR}/${UHC_OUTPUT}")
endforeach()

add_custom_command(
    OUTPUT ${UHC_GENERATED}
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${UHC_OUTPUT_DIR}"
    COMMAND "${UNHOLYC_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${UHC_OUTPUT_DIR}"
        "-I${CMAKE_CURRENT_SOURCE_DIR}/src"
    DEPENDS ${UHC_SOURCES} "${UNHOLYC_EXECUTABLE}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Transpiling UnholyC sources"
    VERBATIM
)

add_custom_target(transpile_uhc DEPENDS ${UHC_GENERATED})

add_executable(${PROJECT_NAME} ${SRC} ${IMGUI_SRC} ${UHC_GENERATED})
add_dependencies(${PROJECT_NAME} transpile_uhc)
target_include_directories(${PROJECT_NAME} PRIVATE ${imgui_file_dialog_SOURCE_DIR})

#uhc
target_include_directories(${PROJECT_NAME} PRIVATE
    "${UHC_OUTPUT_DIR}"
)

#asan
if (ENABLE_ASAN AND MSVC)
    add_compile_options(/fsanitize=address)
    add_link_options(/INCREMENTAL:NO)
endif()

#link lib
target_link_libraries(${PROJECT_NAME} PRIVATE
    VulkanConfig
    glfw
    glm
    assimp
    GPUOpen::VulkanMemoryAllocator
)

target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_SOURCE_DIR} SYSTEM PRIVATE ${LIB_DIR})

set_target_properties(${PROJECT_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY         ${CMAKE_SOURCE_DIR}/build
    RUNTIME_OUTPUT_DIRECTORY_DEBUG   ${CMAKE_SOURCE_DIR}/build
    RUNTIME_OUTPUT_DIRECTORY_RELEASE ${CMAKE_SOURCE_DIR}/build
)
