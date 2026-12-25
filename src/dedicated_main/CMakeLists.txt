if(NOT ANDROID)
    add_executable(dedicated_launcher
        main.cpp
    )

    target_include_directories(dedicated_launcher PRIVATE
        ../public
        ../public/tier0
    )

    if(WIN32)
        target_sources(dedicated_launcher PRIVATE
            dedicated_main.rc
        )
        target_link_libraries(dedicated_launcher PRIVATE
            ${USER32_LIBRARY}
            ${SHELL32_LIBRARY}
        )
        set_target_properties(dedicated_launcher PROPERTIES
            WIN32_EXECUTABLE TRUE
        )
    else()
        target_link_libraries(dedicated_launcher PRIVATE
            ${DL_LIBRARY}
        )
    endif()
endif()
