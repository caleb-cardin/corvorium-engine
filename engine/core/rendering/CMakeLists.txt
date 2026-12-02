
add_subdirectory(common)
add_subdirectory(shaderCompiler)
add_subdirectory(vulkan)

target_link_libraries(CorvoriumEngine
        PRIVATE
        glfw
        glm
)

target_sources(CorvoriumEngine
        PUBLIC FILE_SET rendering_interface TYPE CXX_MODULES FILES
        Rendering.cppm
        RenderTypes.cppm
        Renderer.cppm
        IRenderCore.cppm
        GPUBuffer.cppm
        GPUArray.cppm
        CommandBuffer.cppm
        PRIVATE FILE_SET rendering_impl TYPE CXX_MODULES FILES
        private/Renderer.cppm
        private/GPUBuffer.cppm
        private/GPUArray.cppm
        private/CommandBuffer.cppm
)

target_include_directories(CorvoriumEngine PRIVATE "${CORVORIUM_RESOURCES_DIR}/shaders/include")
target_include_directories(CorvoriumEngine PRIVATE "${CORVORIUM_ENGINE_SHADER_INCLUDE_DIR}")


