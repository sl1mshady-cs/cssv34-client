if(NOT ANDROID)
    add_executable(cstrike_launcher
        main.cpp
        standby_cleanup.cpp
    )

    target_include_directories(cstrike_launcher PRIVATE
        ../public
    )

    if(WIN32)
        target_sources(cstrike_launcher PRIVATE
            launcher_main.rc
        )
        target_link_libraries(cstrike_launcher PRIVATE
            ${USER32_LIBRARY}
            ${SHELL32_LIBRARY}
            ${ADVAPI32_LIBRARY}
        )
        set_target_properties(cstrike_launcher PROPERTIES
            WIN32_EXECUTABLE TRUE
        )
    else()
        target_link_libraries(cstrike_launcher PRIVATE
            ${DL_LIBRARY}
        )
    endif()
endif()
