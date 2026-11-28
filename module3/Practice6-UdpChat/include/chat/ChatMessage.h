#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <utils/String.h>

// Формат датаграммы (текст):  ELTEXCHAT|<тип>|<id отправителя>|<ник>|<текст>
// Префикс ELTEXCHAT нужен, чтобы отличать наши сообщения от чужих (его же ищет сниффер из задания 8).
#define CHAT_MAGIC "ELTEXCHAT"
#define CHAT_MAX_NICK 32

typedef enum
{
    ChatMessageTypeJoin, // участник появился в сети
    ChatMessageTypeText, // обычное сообщение
    ChatMessageTypeLeave // участник вышел
} ChatMessageType;

typedef struct
{
    ChatMessageType type;
    uint32_t        senderId; // случайный id экземпляра: по нему отбрасываем свои же датаграммы
    String          nick;
    String          text;
} ChatMessage;

ChatMessage cmInit(const ChatMessageType type, const uint32_t senderId, const char *const nick, const char *const text);
void        cmFree(ChatMessage *const self);

String cmFormat(const ChatMessage *const self);
bool   cmParse(ChatMessage *const self, const String *const data);

bool cmIsValidNick(const char *const nick);
