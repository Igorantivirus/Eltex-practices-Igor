#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <client/FileReceiver.h>
#include <net/TcpSocket.h>
#include <utils/ByteBuffer.h>
#include <utils/String.h>

#define CLIENT_EXIT_COMMAND "/exit"
#define CLIENT_FILE_COMMAND "/file "

typedef struct
{
    const char *host;
    uint16_t    port;
    const char *nick;
    const char *downloadDir;
} ChatClientConfig;

// Клиент TCP-чата. Мультиплексирование - poll: одновременно ждём
// строку с клавиатуры (fd 0) и данные от сервера (сокет).
typedef struct
{
    TcpSocket    socket_;
    String       nick_;
    ByteBuffer   fromServer_; // принятые, но ещё не разобранные байты
    ByteBuffer   keyboard_;   // введённые, но ещё не завершённые '\n' символы
    FileReceiver files_;
    bool         running_;
} ChatClient;

ChatClient clInit();
bool       clConnect(ChatClient *const self, const ChatClientConfig *const config);
void       clRun(ChatClient *const self);
void       clFree(ChatClient *const self);
