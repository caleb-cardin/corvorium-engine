
target_compile_definitions(CorvoriumEngine PUBLIC VULKAN_HPP_NO_EXCEPTIONS)
target_link_libraries(CorvoriumEngine
        PRIVATE
        EASTL
        stb
        mimalloc
)


target_sources(CorvoriumEngine
        PUBLIC FILE_SET io_image_interface TYPE CXX_MODULES FILES
        IO.cppm
        IOUtils.cppm
        Image.cppm

        PRIVATE FILE_SET io_image_impl TYPE CXX_MODULES FILES
        private/Image.cppm
)
