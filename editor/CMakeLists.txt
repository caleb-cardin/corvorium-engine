
add_executable(CorvoriumEditor EditorMain.cpp)
target_link_libraries(CorvoriumEditor PUBLIC CorvoriumEngine EASTL)

add_subdirectory(ui)

target_sources(CorvoriumEditor
        PUBLIC FILE_SET editor_interface TYPE CXX_MODULES FILES
        Editor.cppm

        #PRIVATE FILE_SET editor_impl TYPE CXX_MODULES FILES

)

corvorium_stage_runtime(CorvoriumEditor)
