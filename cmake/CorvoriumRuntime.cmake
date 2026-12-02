
function(corvorium_stage_runtime TARGET)
    set(STAGE_DIR "$<TARGET_FILE_DIR:${TARGET}>/resources")

    add_custom_target(${TARGET}_StageResources ALL
            COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
            "${CORVORIUM_RESOURCES_DIR}" "${STAGE_DIR}"
            COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
            "${CORVORIUM_ENGINE_SHADER_INCLUDE_DIR}" "${STAGE_DIR}/shaders/include"
            COMMENT "Staging resources for ${TARGET}"
            VERBATIM)
    add_dependencies(${TARGET} ${TARGET}_StageResources)

    add_custom_command(TARGET ${TARGET} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_RUNTIME_DLLS:${TARGET}> $<TARGET_FILE_DIR:${TARGET}>
            COMMAND_EXPAND_LISTS VERBATIM)

    if (MSVC)
        add_custom_command(TARGET ${TARGET} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_PDB_FILE:CorvoriumEngine> $<TARGET_FILE_DIR:${TARGET}>
                VERBATIM)
    endif ()
endfunction()
