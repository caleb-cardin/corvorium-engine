target_link_libraries(CorvoriumEditor
        PRIVATE
        EASTL
        imgui
        glm
)

target_sources(CorvoriumEditor
        PUBLIC FILE_SET ui_interface TYPE CXX_MODULES FILES
        UI.cppm
        Types.cppm
        UISystem.cppm
        WindowUI.cppm

        widgets/WidgetBase.cppm
        widgets/TestWidget.cppm

        backend/WindowBackend.cppm
        backend/RenderBackend.cppm

        PRIVATE FILE_SET ui_impl TYPE CXX_MODULES FILES
        private/UISystem.cppm
        private/WindowUI.cppm
)
