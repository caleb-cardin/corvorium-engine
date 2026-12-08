
target_link_libraries(CorvoriumEngine
        PRIVATE
        EASTL
        glfw
)


target_sources(CorvoriumEngine
        PUBLIC FILE_SET input_interface TYPE CXX_MODULES FILES

        interface/InputConsumer.cppm
        interface/InputRecordListener.cppm
        common/InputTypes.cppm

        Input.cppm
        InputTypes.cppm
        InputSystem.cppm

        private/InputSystem.cppm
        private/PhysicalState.cppm
)
