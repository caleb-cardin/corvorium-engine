
target_link_libraries(CorvoriumEngine
        PRIVATE
        EASTL
        glfw
)


target_sources(CorvoriumEngine
        PUBLIC FILE_SET window_interface TYPE CXX_MODULES FILES
        Windows.cppm
        Window.cppm
        WindowSystem.cppm

        PRIVATE FILE_SET window_impl TYPE CXX_MODULES FILES
        private/Log.cppm
        private/ConversionHelpers.cppm
        private/Window.cppm
        private/WindowSystem.cppm
        private/WindowCallbacks.cppm
)
