#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <chat/ChatMessage.h>

// private:

static const char *const TYPE_NAMES[] = {
    [ChatMessageTypeJoin] = "JOIN",
    [ChatMessageTypeText] = "TEXT",
    [ChatMessageTypeLeave] = "LEAVE",
};
#define TYPE_COUNT (sizeof(TYPE_NAMES) / sizeof(TYPE_NAMES[0]))

// Возвращает начало следующего поля (после '|') или NULL
static const char *nextField(const char *const begin, const char *const end, size_t *const length)
{
    const char *sep = memchr(begin, '|', (size_t)(end - begin));
    if (!sep)
        return NULL;
    *length = (size_t)(sep - begin);
    return sep + 1;
}

static bool fieldEquals(const char *const field, const size_t length, const char *const value)
{
    return strlen(value) == length && memcmp(field, value, length) == 0;
}

// public:

ChatMessage cmInit(const ChatMessageType type, const uint32_t senderId, const char *const nick, const char *const text)
{
    ChatMessage res;
    res.type = type;
    res.senderId = senderId;
    res.nick = sInitCharArray(nick);
    res.text = sInitCharArray(text);
    return res;
}

void cmFree(ChatMessage *const self)
{
    sFree(&self->nick);
    sFree(&self->text);
}

String cmFormat(const ChatMessage *const self)
{
    return sInitFormat("%s|%s|%u|%s|%s", CHAT_MAGIC, TYPE_NAMES[self->type], (unsigned)self->senderId,
                       sCStr(&self->nick), sCStr(&self->text));
}

bool cmParse(ChatMessage *const self, const String *const data)
{
    *self = cmInit(ChatMessageTypeText, 0, NULL, NULL);
    const char *ptr = sCStr(data);
    const char *end = ptr + data->size;
    size_t      length = 0;

    // магия
    const char *next = nextField(ptr, end, &length);
    if (!next || !fieldEquals(ptr, length, CHAT_MAGIC))
        return false;
    // тип
    ptr = next;
    if (!(next = nextField(ptr, end, &length)))
        return false;
    bool typeFound = false;
    for (size_t i = 0; i < TYPE_COUNT && !typeFound; ++i)
        if (fieldEquals(ptr, length, TYPE_NAMES[i]))
        {
            self->type = (ChatMessageType)i;
            typeFound = true;
        }
    if (!typeFound)
        return false;
    // id
    ptr = next;
    if (!(next = nextField(ptr, end, &length)) || length == 0 || length > 10)
        return false;
    char idText[11] = {0};
    memcpy(idText, ptr, length);
    char *idEnd = NULL;
    self->senderId = (uint32_t)strtoul(idText, &idEnd, 10);
    if (*idEnd != '\0')
        return false;
    // ник
    ptr = next;
    if (!(next = nextField(ptr, end, &length)) || length == 0)
        return false;
    self->nick = sInitCharArrayN(ptr, length);
    // текст - всё оставшееся (может содержать '|')
    self->text = sInitCharArrayN(next, (size_t)(end - next));
    return true;
}

bool cmIsValidNick(const char *const nick)
{
    size_t length = nick ? strlen(nick) : 0;
    return length > 0 && length <= CHAT_MAX_NICK && strchr(nick, '|') == NULL;
}
