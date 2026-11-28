cmake_minimum_required(VERSION 3.25)

project(TcpChat VERSION 0.1.0 LANGUAGES C)

# Применяется ко всем нашим целям.
set(ALL_TARGETS_PROPERTIES
    C_STANDARD 23
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
)

# =================================================== #
# ================== Ядро проекта =================== #
# =================================================== #

set(CORE_NAME "${PROJECT_NAME}_core")

add_library(${CORE_NAME} STATIC
    src/utils/String.c
    src/utils/DynamicArray.c
    src/utils/ByteBuffer.c
    src/utils/StopSignal.c

    src/net/TcpSocket.c

    src/protocol/Packet.c
)

target_include_directories(${CORE_NAME} PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
# Строгий C23 (без GNU-расширений) прячет POSIX-функции - открываем их явно
target_compile_definitions(${CORE_NAME} PUBLIC
    _DEFAULT_SOURCE
    _XOPEN_SOURCE=700
)
target_compile_options(${CORE_NAME} PUBLIC -Wall -Wextra)
set_target_properties(${CORE_NAME} PROPERTIES
    ${ALL_TARGETS_PROPERTIES}
)

# =================================================== #
# ===================== СЕРВЕР ====================== #
# =================================================== #

add_executable(ChatServer
    src/app/ServerMain.c

    src/server/ClientConnection.c
    src/server/ChatServer.c
)
target_link_libraries(ChatServer PRIVATE
    ${CORE_NAME}
)
set_target_properties(ChatServer PROPERTIES
    ${ALL_TARGETS_PROPERTIES}
)

# =================================================== #
# ===================== КЛИЕНТ ====================== #
# =================================================== #

add_executable(ChatClient
    src/app/ClientMain.c

    src/client/FileReceiver.c
    src/client/ChatClient.c
)
target_link_libraries(ChatClient PRIVATE
    ${CORE_NAME}
)
set_target_properties(ChatClient PROPERTIES
    ${ALL_TARGETS_PROPERTIES}
)
