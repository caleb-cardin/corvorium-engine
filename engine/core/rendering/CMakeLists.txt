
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
        Types.cppm
        Renderer.cppm
        RenderCore.cppm
        Array.cppm
        Buffer.cppm
        CommandBuffer.cppm
        TransientFrameArray.cppm
        RenderTarget.cppm
        PRIVATE FILE_SET rendering_impl TYPE CXX_MODULES FILES
        private/Renderer.cppm
        private/CommandBuffer.cppm
        private/RenderTarget.cppm
        private/Buffer.cppm
)

target_include_directories(CorvoriumEngine PUBLIC "${CORVORIUM_RESOURCES_DIR}/shaders/include")
target_include_directories(CorvoriumEngine PUBLIC "${CORVORIUM_ENGINE_SHADER_INCLUDE_DIR}")


