if(WIN32)
    add_executable(kv1to3
        kv1to3.cpp
        ../../public/tier0/memoverride.cpp
    )

    target_include_directories(kv1to3 PRIVATE
        .
        ../../public
        ../../public/tier0
        ../../public/tier1
    )

    target_compile_definitions(kv1to3 PRIVATE
        DONT_PROTECT_FILEIO_FUNCTIONS=1
    )

    target_link_libraries(kv1to3 PRIVATE
        tier0
        tier1
        tier2
        mathlib
        vstdlib
        kv3lib
    )
endif()
