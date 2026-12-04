add_executable(ChatRoomTest
    main.cpp
    ../ChatServer/chatserver.cpp
    ../ChatServer/chatserver.h
    ../ChatServer/serverworker.cpp
    ../ChatServer/serverworker.h
    ../ChatClient/chatclient.cpp
    ../ChatClient/chatclient.h
)

target_include_directories(ChatRoomTest PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../ChatServer
    ${CMAKE_CURRENT_SOURCE_DIR}/../ChatClient
)

target_link_libraries(ChatRoomTest PRIVATE
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Network
)
