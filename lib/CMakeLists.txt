
set(_saved_message_log_level ${CMAKE_MESSAGE_LOG_LEVEL})
set(CMAKE_MESSAGE_LOG_LEVEL WARNING)

include(cmake/FetchISPC.cmake)
include(cmake/FetchSlang.cmake)

add_subdirectory(EASTL SYSTEM)
target_compile_options(EASTL PRIVATE /wd5311)

add_subdirectory(glfw SYSTEM)
add_subdirectory(glm SYSTEM)
target_compile_definitions(glm
        PUBLIC
        GLM_FORCE_DEPTH_ZERO_TO_ONE
        GLM_FORCE_LEFT_HANDED
        GLM_FORCE_INLINE
)

set(MI_BUILD_TESTS OFF)
add_subdirectory(mimalloc SYSTEM)

add_subdirectory(spdlog SYSTEM)
add_subdirectory(stb SYSTEM)
add_subdirectory(vma SYSTEM)

set(CMAKE_CXX_MODULE_STD ON)
set(FASTGLTF_ENABLE_CPP_MODULES ON CACHE BOOL "" FORCE)
set(FASTGLTF_USE_STD_MODULE ON CACHE BOOL "" FORCE)
add_subdirectory(fastgltf SYSTEM)
set(CMAKE_CXX_MODULE_STD OFF)

set(CMAKE_MESSAGE_LOG_LEVEL _saved_message_log_level)

add_library(imgui STATIC)
target_sources(imgui
        PUBLIC
        ./imgui/imgui.cpp
        ./imgui/imgui_demo.cpp
        ./imgui/imgui_draw.cpp
        ./imgui/imgui_tables.cpp
        ./imgui/imgui_widgets.cpp)
target_compile_definitions(imgui PUBLIC
        ImTextureID_Invalid=0xFFFFFFFFFFFFFFFFull;
)

target_include_directories(imgui PUBLIC ./imgui)



# TEST
add_library(ImGuiTestLib)

target_sources(ImGuiTestLib
    PUBLIC
        ./imgui/backends/imgui_impl_vulkan.h
        ./imgui/backends/imgui_impl_glfw.h
    PRIVATE
        ./imgui/backends/imgui_impl_vulkan.cpp
        ./imgui/backends/imgui_impl_glfw.cpp
)
find_package(Vulkan)
target_link_libraries(ImGuiTestLib PUBLIC Vulkan::Vulkan glfw imgui)
target_include_directories(ImGuiTestLib PUBLIC ./imgui)

