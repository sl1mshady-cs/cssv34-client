add_library(steam_api SHARED)

target_sources(steam_api PRIVATE
    auth.cpp
    steam_api.cpp
    steam.cpp
    steamclient.cpp
    steamid_mgr.cpp
    callback_system.cpp
    ../common/steamid.cpp
    murmur32.cpp
    vdf.cpp
    logging.cpp
    steamclient/gs_clientmsghandler.cpp
    steamclient/steamapps.cpp
    steamclient/steamfriends.cpp
    steamclient/steammatchmaking.cpp
    steamclient/steammatchmakingservers.cpp
    steamclient/steamuser.cpp
    steamclient/steamutils.cpp
    steamclient/steamgameserver.cpp
    steamclient/gameserver.cpp
    steamclient/steamnet.cpp
    steamclient/serverlist/masterserver.cpp
    steamclient/serverlist/serverinfo.cpp
    steamclient/serverlist/serverlan.cpp
    steamclient/serverlist/serverlist.cpp
    steamclient/serverlist/servermanager.cpp
    steamclient/serverlist/servermaster.cpp
    steamclient/serverlist/socket.cpp
)

if(EOS_ENABLED)
    target_sources(steam_api PRIVATE
        steamclient/networking/eos_networking.cpp
        steamclient/networking/eos_avatar.cpp
        steamclient/networking/eos_packet_handler.cpp
        steamclient/networking/eos_puid_mapper.cpp
    )
    target_compile_definitions(steam_api PRIVATE
        REVEMU_ENABLE_EOS
    )
    target_link_libraries(steam_api PRIVATE
        EOS
    )
endif()

target_include_directories(steam_api PRIVATE
    .
    ./steamclient
    ./serverlist
    ../common
    ../thirdparty
    ../public
    ../public/steam
    ../public/tier0
    ../public/tier1
    ${SDL2_INCLUDE_DIRS}
)

target_compile_definitions(steam_api PRIVATE
    STEAM_API_EXPORTS=1
)

target_link_libraries(steam_api PRIVATE
    tier0
    tier1
    tier2
    ${BZ2_LIBRARY}
    ${ANDROID_SUPPORT_LIBRARY}
)

if(ANDROID)
    target_link_libraries(steam_api PRIVATE
        SDL2
    )
endif()

if(WIN32)
    target_link_libraries(steam_api PRIVATE
        bzip2
        ${WS2_32_LIBRARY}
    )
endif()
