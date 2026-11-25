#include <string.h>

#include <copy/Message.h>

Message msgInit(const MessageType type)
{
    Message res;
    res.header.type = (uint32_t)type;
    res.header.size = 0;
    return res;
}

bool msgInitFileInfo(Message *const self, const char *const fileName, const uint64_t fileSize)
{
    if (!self || !fileName)
        return false;
    const size_t nameLength = strlen(fileName);
    if (nameLength == 0 || sizeof(FileInfoHeader) + nameLength > MESSAGE_MAX_PAYLOAD)
        return false;

    *self = msgInit(MessageTypeFileInfo);
    FileInfoHeader info = {.fileSize = fileSize, .nameLength = (uint32_t)nameLength};
    memcpy(self->payload, &info, sizeof(info));
    memcpy(self->payload + sizeof(info), fileName, nameLength);
    self->header.size = (uint32_t)(sizeof(info) + nameLength);
    return true;
}

bool msgInitData(Message *const self, const void *const data, const uint32_t size)
{
    if (!self || !data || size > MESSAGE_MAX_PAYLOAD)
        return false;
    *self = msgInit(MessageTypeData);
    memcpy(self->payload, data, size);
    self->header.size = size;
    return true;
}

bool msgSend(const Message *const self, const Channel *const channel)
{
    if (!self)
        return false;
    // Заголовок и данные отправляем одним write: сообщение уходит целиком
    return chWrite(channel, self, sizeof(self->header) + self->header.size);
}

bool msgReceive(Message *const self, const Channel *const channel)
{
    if (!self || !chRead(channel, &self->header, sizeof(self->header)))
        return false;
    if (self->header.size > MESSAGE_MAX_PAYLOAD)
        return false; // мусор в канале
    return self->header.size == 0 || chRead(channel, self->payload, self->header.size);
}

MessageType msgType(const Message *const self)
{
    return (MessageType)self->header.type;
}

uint32_t msgSize(const Message *const self)
{
    return self->header.size;
}

const uint8_t *msgData(const Message *const self)
{
    return self->payload;
}

bool msgParseFileInfo(const Message *const self, String *const fileName, uint64_t *const fileSize)
{
    if (!self || msgType(self) != MessageTypeFileInfo || self->header.size < sizeof(FileInfoHeader))
        return false;
    FileInfoHeader info;
    memcpy(&info, self->payload, sizeof(info));
    if (sizeof(info) + info.nameLength != self->header.size || info.nameLength == 0)
        return false;
    *fileSize = info.fileSize;
    *fileName = sInitCharArrayN((const char *)self->payload + sizeof(info), info.nameLength);
    return true;
}

const char *msgTypeName(const MessageType type)
{
    switch (type)
    {
    case MessageTypeReady:
        return "READY";
    case MessageTypeFileInfo:
        return "FILE_INFO";
    case MessageTypeData:
        return "DATA";
    case MessageTypeAbort:
        return "ABORT";
    case MessageTypeFinish:
        return "FINISH";
    }
    return "UNKNOWN";
}
