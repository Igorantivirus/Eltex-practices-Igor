#include <stdlib.h>
#include <string.h>

#include <broker/Command.h>

// private:

static const char *const COMMAND_NAMES[] = {
    [CommandTypeSend] = "send",
    [CommandTypeSubscribe] = "subscribe",
    [CommandTypeUnsubscribe] = "unsubscribe",
    [CommandTypePublish] = "publish",
    [CommandTypeUnpublish] = "unpublish",
};
#define COMMAND_COUNT (sizeof(COMMAND_NAMES) / sizeof(COMMAND_NAMES[0]))

// Находит следующую запятую, начиная с from. Возвращает индекс или size.
static size_t findComma(const String *const text, const size_t from)
{
    size_t i = from;
    while (i < text->size && text->str[i] != ',')
        ++i;
    return i;
}

static bool parseType(const char *const begin, const size_t len, CommandType *const type)
{
    for (size_t i = 0; i < COMMAND_COUNT; ++i)
        if (strlen(COMMAND_NAMES[i]) == len && memcmp(COMMAND_NAMES[i], begin, len) == 0)
        {
            *type = (CommandType)i;
            return true;
        }
    return false;
}

static bool parsePid(const char *const begin, const size_t len, pid_t *const pid)
{
    if (len == 0 || len > 10)
        return false;
    long value = 0;
    for (size_t i = 0; i < len; ++i)
    {
        if (begin[i] < '0' || begin[i] > '9')
            return false;
        value = value * 10 + (begin[i] - '0');
    }
    if (value <= 1) // pid == 1 совпал бы с "приоритетом" брокера
        return false;
    *pid = (pid_t)value;
    return true;
}

// public:

Command cmdInit(const CommandType type, const pid_t pid, const char *const topic, const char *const payload)
{
    Command res;
    res.type = type;
    res.pid = pid;
    res.topic = sInitCharArray(topic);
    res.payload = sInitCharArray(payload);
    return res;
}

void cmdFree(Command *const self)
{
    if (!self)
        return;
    sFree(&self->topic);
    sFree(&self->payload);
}

bool cmdParse(Command *const self, const String *const text)
{
    *self = cmdInit(CommandTypeSend, 0, NULL, NULL);
    if (!text || text->size == 0)
        return false;

    size_t typeEnd = findComma(text, 0);
    size_t pidEnd = findComma(text, typeEnd + 1);
    if (pidEnd >= text->size)
        return false;
    if (!parseType(text->str, typeEnd, &self->type) ||
        !parsePid(text->str + typeEnd + 1, pidEnd - typeEnd - 1, &self->pid))
        return false;

    // У send после темы идёт payload (может содержать запятые), у остальных тема - до конца
    size_t topicBegin = pidEnd + 1;
    size_t topicEnd = self->type == CommandTypeSend ? findComma(text, topicBegin) : text->size;
    if (topicEnd == topicBegin)
        return false;
    self->topic = sInitCharArrayN(text->str + topicBegin, topicEnd - topicBegin);
    if (!cmdIsValidTopic(sCStr(&self->topic)))
    {
        cmdFree(self);
        return false;
    }
    if (self->type == CommandTypeSend && topicEnd < text->size)
        self->payload = sInitCharArrayN(text->str + topicEnd + 1, text->size - topicEnd - 1);
    return true;
}

String cmdFormat(const Command *const self)
{
    if (self->type == CommandTypeSend)
        return sInitFormat("%s,%d,%s,%s", COMMAND_NAMES[self->type], (int)self->pid, sCStr(&self->topic), sCStr(&self->payload));
    return sInitFormat("%s,%d,%s", COMMAND_NAMES[self->type], (int)self->pid, sCStr(&self->topic));
}

const char *cmdTypeName(const CommandType type)
{
    return (size_t)type < COMMAND_COUNT ? COMMAND_NAMES[type] : "unknown";
}

bool cmdIsValidTopic(const char *const topic)
{
    return topic && topic[0] != '\0' && strchr(topic, ',') == NULL && strchr(topic, '\n') == NULL;
}
