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
    set(GSTREAMER_ROOT "$ENV{GSTREAMER_1_0_ROOT_MSVC_X86_64}")
endif()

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

    set(GLIB_INCLUDE_DIRS
    )

    set(GLIB_LIBRARIES
    )
else()
    find_package(Threads REQUIRED)
    find_package(PkgConfig REQUIRED)
    pkg_search_module(GLIB REQUIRED glib-2.0)
    pkg_search_module(SPDLOG REQUIRED spdlog)
    pkg_search_module(LIBCONFIG REQUIRED libconfig)
endif()

set(SOUP_WS_CLIENT_SUPPORT ON CACHE BOOL "libsoup based client is required" FORCE)
set(SIGNALLING_SUPPORT OFF CACHE BOOL "app doesn't use libwebsocket based signaling" FORCE)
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
    )
    target_link_libraries(${PROJECT_NAME} PRIVATE
        spdlog
        libconfig
    )
else()
    target_include_directories(${PROJECT_NAME} PRIVATE
        ${GLIB_INCLUDE_DIRS}
        ${SPDLOG_INCLUDE_DIRS}
        ${LIBCONFIG_INCLUDE_DIRS}
    )
    target_link_libraries(${PROJECT_NAME} PRIVATE
        ${GLIB_LDFLAGS}
        ${SPDLOG_LDFLAGS}
        ${LIBCONFIG_LDFLAGS}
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
    SoupWsClient
    Signalling
    RtStreaming
)

if(WIN32)
    file(TO_CMAKE_PATH "$ENV{GSTREAMER_1_0_ROOT_MSVC_X86_64}/bin" GSTREAMER_BIN_DIR)
    file(TO_CMAKE_PATH "$ENV{GSTREAMER_1_0_ROOT_MSVC_X86_64}/lib/gstreamer-1.0" GSTREAMER_LIB_DIR)

    set(GSTREAMER_BIN_FILES
    )
    list(TRANSFORM GSTREAMER_BIN_FILES PREPEND "${GSTREAMER_BIN_DIR}/")

    set(GSTREAMER_LIB_FILES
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

        set(CPACK_GENERATOR "External")
        set(CPACK_EXTERNAL_ENABLE_STAGING TRUE)
        set(CPACK_EXTERNAL_PACKAGE_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/installer/MakeAppX.cmake")
        include(CPack)
    endif()
endif()
