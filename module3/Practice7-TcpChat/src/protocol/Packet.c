#include <string.h>

#include <protocol/Packet.h>

// public:

Packet pkInit(const PacketType type, const char *const sender)
{
    Packet res;
    res.type = type;
    res.sender = sInitCharArray(sender);
    res.body = bbInit();
    return res;
}

Packet pkInitText(const PacketType type, const char *const sender, const char *const text)
{
    Packet res = pkInit(type, sender);
    if (text)
        bbAppend(&res.body, text, strlen(text));
    return res;
}

void pkFree(Packet *const self)
{
    sFree(&self->sender);
    bbFree(&self->body);
}

bool pkEncode(const Packet *const self, ByteBuffer *const out)
{
    if (self->sender.size > PACKET_MAX_NICK || self->body.size > PACKET_MAX_BODY)
        return false;
    return bbAppendU8(out, (uint8_t)self->type) &&
           bbAppendU16(out, (uint16_t)self->sender.size) &&
           bbAppendU32(out, (uint32_t)self->body.size) &&
           bbAppend(out, sCStr(&self->sender), self->sender.size) &&
           bbAppend(out, bbData(&self->body), self->body.size);
}

PacketDecodeResult pkDecode(Packet *const self, ByteBuffer *const in)
{
    if (in->size < PACKET_HEADER_SIZE)
        return PacketDecodeNeedMore;

    const uint8_t  type = bbData(in)[0];
    const uint16_t nickLength = bbPeekU16(in, 1);
    const uint32_t bodyLength = bbPeekU32(in, 3);
    if (type < PacketTypeHello || type > PacketTypeError || nickLength > PACKET_MAX_NICK || bodyLength > PACKET_MAX_BODY)
        return PacketDecodeInvalid;

    const size_t total = PACKET_HEADER_SIZE + nickLength + bodyLength;
    if (in->size < total)
        return PacketDecodeNeedMore;

    *self = pkInit((PacketType)type, NULL);
    self->sender = sInitCharArrayN((const char *)bbData(in) + PACKET_HEADER_SIZE, nickLength);
    bbAppend(&self->body, bbData(in) + PACKET_HEADER_SIZE + nickLength, bodyLength);
    bbConsume(in, total);
    return PacketDecodeOk;
}

String pkBodyText(const Packet *const self)
{
    return sInitCharArrayN((const char *)bbData(&self->body), self->body.size);
}

bool pkInitFileStart(Packet *const self, const char *const fileName, const uint64_t fileSize)
{
    *self = pkInit(PacketTypeFileStart, NULL);
    return bbAppendU64(&self->body, fileSize) && bbAppend(&self->body, fileName, strlen(fileName));
}

bool pkParseFileStart(const Packet *const self, String *const fileName, uint64_t *const fileSize)
{
    if (self->type != PacketTypeFileStart || self->body.size <= sizeof(uint64_t))
        return false;
    *fileSize = bbPeekU64(&self->body, 0);
    *fileName = sInitCharArrayN((const char *)bbData(&self->body) + sizeof(uint64_t), self->body.size - sizeof(uint64_t));
    return true;
}

const char *pkTypeName(const PacketType type)
{
    switch (type)
    {
    case PacketTypeHello:
        return "HELLO";
    case PacketTypeText:
        return "TEXT";
    case PacketTypeFileStart:
        return "FILE_START";
    case PacketTypeFileChunk:
        return "FILE_CHUNK";
    case PacketTypeFileEnd:
        return "FILE_END";
    case PacketTypeFileAbort:
        return "FILE_ABORT";
    case PacketTypeInfo:
        return "INFO";
    case PacketTypeError:
        return "ERROR";
    }
    return "UNKNOWN";
}
