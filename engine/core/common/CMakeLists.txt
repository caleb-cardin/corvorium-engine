target_sources(CorvoriumEngine
        PUBLIC FILE_SET common_interface TYPE CXX_MODULES FILES
        Build.cppm
        Debug.cppm
        Flags.cppm
        Hash.cppm
        Logging.cppm
        ResultValue.cppm
        TypeDefs.cppm
        CommonTypes.cppm
        Primitives.cppm

        PRIVATE FILE_SET common_impl TYPE CXX_MODULES FILES
        private/Logging.cppm
)

target_include_directories(CorvoriumEngine PUBLIC ./include PRIVATE ./private)

target_link_libraries(CorvoriumEngine PUBLIC
        spdlog::spdlog # TODO: spdlog causing problems using the logger macros in the Editor. Logging should be reworked.
        EASTL)
