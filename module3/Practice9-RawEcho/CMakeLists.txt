cmake_minimum_required(VERSION 3.25)

project(RawEcho VERSION 0.1.0 LANGUAGES C)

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
    src/utils/StopSignal.c
    src/utils/NumberParse.c

    src/net/InetChecksum.c
    src/net/UdpDatagram.c
    src/net/RawUdpSocket.c

    src/echo/ClientKey.c
    src/echo/ClientTable.c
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

add_executable(EchoServer
    src/app/ServerMain.c

    src/server/EchoServer.c
)
target_link_libraries(EchoServer PRIVATE
    ${CORE_NAME}
)
set_target_properties(EchoServer PROPERTIES
    ${ALL_TARGETS_PROPERTIES}
)

# =================================================== #
# ===================== КЛИЕНТ ====================== #
# =================================================== #

add_executable(EchoClient
    src/app/ClientMain.c

    src/client/EchoClient.c
)
target_link_libraries(EchoClient PRIVATE
    ${CORE_NAME}
)
set_target_properties(EchoClient PROPERTIES
    ${ALL_TARGETS_PROPERTIES}
)
