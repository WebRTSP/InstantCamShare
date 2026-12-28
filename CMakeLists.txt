cmake_minimum_required(VERSION 3.28)

project(InstantCamShare VERSION 0.1.0)

if(WIN32)
    option(MICROSOFT_STORE_BUILD "Build to publish to Microsoft Store" OFF)
endif()

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(ONVIF_SUPPORT OFF CACHE BOOL "App doesn't use ONVIF")

find_package(Qt6 REQUIRED
    COMPONENTS
        Widgets
        MultimediaWidgets
        Network
        Svg
)

qt_standard_project_setup()

if(WIN32)
    include(FetchContent)

    set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build shared libraries" FORCE)

    FetchContent_Declare(
        spdlog
        GIT_REPOSITORY https://github.com/gabime/spdlog.git
        GIT_TAG v1.15.3
        EXCLUDE_FROM_ALL
    )
    FetchContent_MakeAvailable(spdlog)

    FetchContent_Declare(
        libconfig
        GIT_REPOSITORY https://github.com/hyperrealm/libconfig.git
        GIT_TAG v1.8.1
        EXCLUDE_FROM_ALL
    )
    FetchContent_MakeAvailable(libconfig)

    set(GSTREAMER_ROOT_DIR "$ENV{GSTREAMER_1_0_ROOT_MSVC_X86_64}")
    set(GSTREAMER_INCLUDE_DIRS
        "${GSTREAMER_ROOT_DIR}/include/glib-2.0"
        "${GSTREAMER_ROOT_DIR}/lib/glib-2.0/include"
        "${GSTREAMER_ROOT_DIR}/include/gstreamer-1.0"
    )
    set(GSTREAMER_LIBRARIES
        "${GSTREAMER_ROOT_DIR}/lib/glib-2.0.lib"
        "${GSTREAMER_ROOT_DIR}/lib/gobject-2.0.lib"
        "${GSTREAMER_ROOT_DIR}/lib/gstreamer-1.0.lib"
    )

    add_subdirectory(WebRTSP/RtStreaming/deps/CxxPtr)
else()
    find_package(Threads REQUIRED)
    find_package(PkgConfig REQUIRED)
    pkg_search_module(GLIB REQUIRED glib-2.0)
    pkg_search_module(SPDLOG REQUIRED spdlog)
    pkg_search_module(LIBCONFIG REQUIRED libconfig)
endif()

add_subdirectory(WebRTSP)

set(SOURCES
    Constants.h
    Log.h
    Log.cpp
    Config.h
    Config.cpp
    Theme.h
    Theme.cpp
    AppContext.h
    AppContext.cpp
    SvgWidget.h
    SvgWidget.cpp
    MainDialog.h
    MainDialog.cpp
    MainDialog.ui
    AgentSession.h
    AgentSession.cpp
    GstVideoBuffer.h
    GstVideoBuffer.cpp
    Streamer.h
    Streamer.cpp
    main.cpp
    README.md
)

set(RESOURCES
    app.qrc
    icons/camera-video-light.svg
    icons/camera-video-dark.svg
    icons/log-out-light.svg
    icons/log-out-dark.svg
)

if(WIN32)
    set(PLATFORM_SOURCES
        app.rc
    )
endif()

if(WIN32)
    set(INSTALLER_FILES
        installer/MakeAppX.cmake
        installer/camera-video-44.png
        installer/camera-video-50.png
        installer/camera-video-150.png
    )
endif()

qt_add_executable(${PROJECT_NAME}
    WIN32
    ${SOURCES}
    ${RESOURCES}
    ${PLATFORM_SOURCES}
    ${INSTALLER_FILES}
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/WebRTSP/
)

if(WIN32)
    target_include_directories(${PROJECT_NAME} PRIVATE
        ${GSTREAMER_INCLUDE_DIRS}
    )
    target_link_libraries(${PROJECT_NAME} PRIVATE
        ${GSTREAMER_LIBRARIES}
        spdlog
        libconfig
    )
else()
    target_include_directories(${PROJECT_NAME} PRIVATE
        ${GLIB_INCLUDE_DIRS}
        ${SPDLOG_INCLUDE_DIRS}
        ${LIBCONFIG_INCLUDE_DIRS}
        ${GSTREAMER_INCLUDE_DIRS}
    )
    target_link_libraries(${PROJECT_NAME} PRIVATE
        ${GLIB_LDFLAGS}
        ${SPDLOG_LDFLAGS}
        ${LIBCONFIG_LDFLAGS}
        ${GSTREAMER_LDFLAGS}
        Threads::Threads
    )
endif()

target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt::Core
    Qt::Widgets
    Qt::MultimediaWidgets
    Qt::Network
    Qt::Svg
    CxxPtr
    Helpers
    Signalling
    RtStreaming
)

if(WIN32)
    file(TO_CMAKE_PATH "$ENV{GSTREAMER_1_0_ROOT_MSVC_X86_64}/bin" GSTREAMER_BIN_DIR)
    file(TO_CMAKE_PATH "$ENV{GSTREAMER_1_0_ROOT_MSVC_X86_64}/lib/gstreamer-1.0" GSTREAMER_LIB_DIR)

    set(GSTREAMER_BIN_FILES
        ffi-7.dll
        gio-2.0-0.dll
        glib-2.0-0.dll
        gmodule-2.0-0.dll
        gobject-2.0-0.dll
        gstaudio-1.0-0.dll
        gstbase-1.0-0.dll
        gstnet-1.0-0.dll
        gstpbutils-1.0-0.dll
        gstreamer-1.0-0.dll
        gstriff-1.0-0.dll
        gstrtp-1.0-0.dll
        gstrtsp-1.0-0.dll
        gstsdp-1.0-0.dll
        gsttag-1.0-0.dll
        gstvideo-1.0-0.dll
        intl-8.dll
        libcrypto-3-x64.dll
        libssl-3-x64.dll
        orc-0.4-0.dll
        pcre2-8-0.dll
        rtmp-1.dll
        z-1.dll
    )
    list(TRANSFORM GSTREAMER_BIN_FILES PREPEND "${GSTREAMER_BIN_DIR}/")

    set(GSTREAMER_LIB_FILES
        gstasf.dll
        gstaudiotestsrc.dll
        gstcoreelements.dll
        gstflv.dll
        gstplayback.dll
        gstrtmp.dll
        gstrtp.dll
        gstrtpmanager.dll
        gstrtsp.dll
        gstudp.dll
    )
    list(TRANSFORM GSTREAMER_LIB_FILES PREPEND "${GSTREAMER_LIB_DIR}/")

    if(MICROSOFT_STORE_BUILD)
        set(INSTALLER_FILES
            video-44.png
            video-50.png
            video-150.png
        )
        configure_file(
            ${CMAKE_CURRENT_SOURCE_DIR}/installer/AppxManifest.xml.template
            ${CMAKE_CURRENT_BINARY_DIR}/installer/AppxManifest.xml
        )
        set(INSTALLER_MANIFEST_FILE "${CMAKE_CURRENT_BINARY_DIR}/installer/AppxManifest.xml")
        list(TRANSFORM INSTALLER_FILES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/installer/")
    endif()

    #include(InstallRequiredSystemLibraries)
    qt_generate_deploy_app_script(
        TARGET ${PROJECT_NAME}
        OUTPUT_SCRIPT DEPLOY_SCRIPT
        NO_UNSUPPORTED_PLATFORM_ERROR
    )
    install(SCRIPT ${DEPLOY_SCRIPT})
    install(TARGETS ${PROJECT_NAME}
        RUNTIME DESTINATION bin
        LIBRARY DESTINATION lib
    )
    install(FILES
        ${GSTREAMER_BIN_FILES}
        DESTINATION bin)
    install(FILES
        ${GSTREAMER_LIB_FILES}
        DESTINATION lib/gstreamer-1.0)

    if(MICROSOFT_STORE_BUILD)
        install(FILES
            ${INSTALLER_FILES}
            DESTINATION .)
        install(FILES
            ${INSTALLER_MANIFEST_FILE}
            DESTINATION .
            RENAME AppxManifest.xml)

        if(YOUTUBE_LIVE_STREAMER)
            set(CPACK_PACKAGE_NAME "YouTubeLiveStreamer")
        endif()
        set(CPACK_GENERATOR "External")
        set(CPACK_EXTERNAL_ENABLE_STAGING TRUE)
        set(CPACK_EXTERNAL_PACKAGE_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/installer/MakeAppX.cmake")
        include(CPack)
    endif()
endif()
