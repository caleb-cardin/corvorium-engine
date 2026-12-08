

target_sources(CorvoriumEngine
        PUBLIC FILE_SET event_interface TYPE CXX_MODULES FILES
        Event.cppm
        GlobalEventBus.cppm
        EventType.cppm

        events/InputEvents.cppm
        events/RenderEvents.cppm
        events/WindowEvents.cppm
)

target_include_directories(CorvoriumEngine PUBLIC ./include)
