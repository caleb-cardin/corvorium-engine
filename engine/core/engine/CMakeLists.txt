target_sources(CorvoriumEngine
    PUBLIC FILE_SET engine_interface TYPE CXX_MODULES FILES
        CorvoriumEngine.cppm
        Engine.cppm
        Client.cppm

    PUBLIC FILE_SET engine_impl TYPE CXX_MODULES FILES
        private/Engine.cppm
        private/Client.cppm
)
