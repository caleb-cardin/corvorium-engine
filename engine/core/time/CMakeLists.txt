target_sources(CorvoriumEngine
        PUBLIC FILE_SET time_interface TYPE CXX_MODULES FILES
        Time.cppm
        #PRIVATE FILE_SET time_impl TYPE CXX_MODULES FILES
)
