cmake_minimum_required(VERSION 3.25)

project(PosixProducerConsumer VERSION 0.1.0 LANGUAGES C)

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
    src/utils/StopSignal.c

    src/ipc/Semaphore.c
    src/ipc/SharedMemory.c

    src/numbers/BlockList.c
    src/numbers/Producer.c
    src/numbers/Consumer.c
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
# sem_* / shm_* в glibc < 2.34 лежат в libpthread и librt
find_package(Threads REQUIRED)
target_link_libraries(${CORE_NAME} PUBLIC Threads::Threads rt)
set_target_properties(${CORE_NAME} PROPERTIES
    ${ALL_TARGETS_PROPERTIES}
)

# =================================================== #
# =================== ПРИЛОЖЕНИЕ ==================== #
# =================================================== #

set(EXECUTABLE_NAME ${PROJECT_NAME})

add_executable(${EXECUTABLE_NAME}
    src/main.c

    src/app/NumbersApp.c
)

target_link_libraries(${EXECUTABLE_NAME} PRIVATE
    ${CORE_NAME}
)
set_target_properties(${EXECUTABLE_NAME} PROPERTIES
    ${ALL_TARGETS_PROPERTIES}
)
