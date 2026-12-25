# ------------------------------------------------- #
# waf2cmake automatically generated CMakeLists.txt,
# Fix if needed before using.
# ------------------------------------------------- #

add_library(vstdlib SHARED)

target_sources(vstdlib PRIVATE
    coroutine.cpp
    cvar.cpp
    jobthread.cpp
    KeyValuesSystem.cpp
    random.cpp
    vcover.cpp
    ../public/tier0/memoverride.cpp
)

if(WIN32)
    target_sources(vstdlib PRIVATE
        processutils.cpp
    )
    if(ARCH_X86_64)
        target_sources(vstdlib PRIVATE
            coroutine_win64.masm
            GetStackPtr64.masm
        )
        set_source_files_properties(
            coroutine_win64.masm
            GetStackPtr64.masm
            PROPERTIES LANGUAGE ASM_MASM
        )
    endif()
endif()

target_include_directories(vstdlib PRIVATE
    .
    ../public
    ../public/tier0
    ../public/tier1
    ../public/vstdlib
)

target_compile_definitions(vstdlib PRIVATE
    VSTDLIB_DLL_EXPORT=1
)

if(NOT ANDROID)
    if(APPLE)
        target_link_options(vstdlib PRIVATE
            -framework
            CoreServices
        )
    endif()
endif()
target_link_libraries(vstdlib PRIVATE
    tier0
    tier1
)

if(ANDROID)
    target_link_libraries(vstdlib PRIVATE
        ${ANDROID_SUPPORT_LIBRARY}
    )
endif()
