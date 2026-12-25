# ------------------------------------------------- #
# waf2cmake automatically generated CMakeLists.txt,
# Fix if needed before using.
# ------------------------------------------------- #

add_library(shaderapidx9 SHARED)

target_sources(shaderapidx9 PRIVATE
    colorformatdx8.cpp
    ../../public/filesystem_helpers.cpp
    hardwareconfig.cpp
    meshbase.cpp
    meshdx8.cpp
    shaderapidx8.cpp
    shaderdevicebase.cpp
    shaderapibase.cpp
    shaderdevicedx8.cpp
    shadershadowdx8.cpp
    texturedx8.cpp
    TransitionTable.cpp
    cvballoctracker.cpp
    vertexdecl.cpp
    vertexshaderdx8.cpp
    ../../public/tier0/memoverride.cpp
)

if(WIN32 AND NOT GL)
    target_sources(shaderapidx9 PRIVATE
        recording.cpp
        wmi.cpp
    )
endif()
if(NOT WIN32)
    target_sources(shaderapidx9 PRIVATE
        winutils.cpp
    )
endif()
target_include_directories(shaderapidx9 PRIVATE
    .
    ../../public
    ../../public/tier0
    ../../public/tier1
    ../../common
    ../
    ${SDL2_INCLUDE_DIRS}
)

target_compile_definitions(shaderapidx9 PRIVATE
    SHADERAPIDX9
    SHADER_DLL_EXPORT
    strncpy=use_Q_strncpy_instead
)

if(WIN32 AND NOT GL)
    target_compile_definitions(shaderapidx9 PRIVATE
        USE_ACTUAL_DX
    )
endif()
target_link_libraries(shaderapidx9 PRIVATE
    tier0
    tier1
    tier2
    vstdlib
    bitmap
    mathlib
)

if(TOGLES)
    target_link_libraries(shaderapidx9 PRIVATE togles)
elseif(GL)
    target_link_libraries(shaderapidx9 PRIVATE togl)
endif()

if(ANDROID)
    target_link_libraries(shaderapidx9 PRIVATE
        ${ANDROID_SUPPORT_LIBRARY}
    )
endif()
if(NOT ANDROID)
    if(WIN32 AND NOT GL)
        target_link_libraries(shaderapidx9 PRIVATE
            ${D3D9_LIBRARY}
            ${D3DX9_LIBRARY}
            bzip2
            ${LEGACY_STDIO_DEFINITIONS_LIBRARY}
            ${GDI32_LIBRARY}
        )
    endif()
endif()
