set(SERVER_SOURCES
    main.cpp
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
    chatserver.cpp
    chatserver.h
    serverworker.cpp
    serverworker.h
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(ChatServer
        MANUAL_FINALIZATION
        ${SERVER_SOURCES}
    )
else()
    add_executable(ChatServer ${SERVER_SOURCES})
endif()

target_link_libraries(ChatServer PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Network
)

set_target_properties(ChatServer PROPERTIES
    WIN32_EXECUTABLE TRUE
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(ChatServer)
endif()
