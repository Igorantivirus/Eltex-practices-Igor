#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <copy/FileReceiver.h>
#include <copy/Message.h>
#include <utils/String.h>

// private:

static bool writeAll(const int fd, const uint8_t *data, size_t size)
{
    while (size > 0)
    {
        ssize_t written = write(fd, data, size);
        if (written < 0 && errno == EINTR)
            continue;
        if (written < 0)
            return false;
        data += written;
        size -= (size_t)written;
    }
    return true;
}

typedef enum
{
    ReceiveResultOk,
    ReceiveResultFileError,
    ReceiveResultChannelError
} ReceiveResult;

// Получает блоки файла. Даже если запись на диск не удалась, данные из канала
// всё равно вычитываются, чтобы не сломать протокол.
static ReceiveResult frReceiveContent(const FileReceiver *const self, const int fd, const uint64_t size)
{
    bool     diskOk = fd >= 0;
    uint64_t received = 0;
    Message  msg;

    while (received < size)
    {
        if (!msgReceive(&msg, self->channel_))
            return ReceiveResultChannelError;
        if (msgType(&msg) == MessageTypeAbort)
            return ReceiveResultFileError;
        if (msgType(&msg) != MessageTypeData || received + msgSize(&msg) > size)
            return ReceiveResultChannelError;

        if (diskOk && !writeAll(fd, msgData(&msg), msgSize(&msg)))
        {
            perror("Потомок: запись в файл");
            diskOk = false;
        }
        received += msgSize(&msg);
    }
    return diskOk ? ReceiveResultOk : ReceiveResultFileError;
}

static ReceiveResult frReceiveFile(FileReceiver *const self, const Message *const info)
{
    String   fileName = sInitEmpty();
    uint64_t size = 0;
    if (!msgParseFileInfo(info, &fileName, &size))
        return ReceiveResultChannelError;

    String copyName = sInitFormat("%s%s", sCStr(&fileName), FILE_RECEIVER_SUFFIX);
    int    fd = open(sCStr(&copyName), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0)
        fprintf(stderr, "Потомок: не удалось создать '%s': %s\n", sCStr(&copyName), strerror(errno));

    ReceiveResult result = frReceiveContent(self, fd, size);
    if (fd >= 0)
        close(fd);

    if (result == ReceiveResultOk)
        printf("Потомок: создан '%s' (%llu байт)\n", sCStr(&copyName), (unsigned long long)size);
    else if (fd >= 0)
        unlink(sCStr(&copyName)); // недокачанную копию не оставляем

    sFree(&copyName);
    sFree(&fileName);
    return result;
}

// public:

FileReceiver frInit(const Channel *const channel)
{
    FileReceiver res;
    res.channel_ = channel;
    res.filesReceived = res.filesFailed = 0;
    return res;
}

bool frRun(FileReceiver *const self)
{
    Message msg;
    while (true)
    {
        Message ready = msgInit(MessageTypeReady);
        if (!msgSend(&ready, self->channel_) || !msgReceive(&msg, self->channel_))
            return false;

        switch (msgType(&msg))
        {
        case MessageTypeFinish:
            return true;
        case MessageTypeFileInfo:
        {
            ReceiveResult result = frReceiveFile(self, &msg);
            if (result == ReceiveResultChannelError)
                return false;
            if (result == ReceiveResultOk)
                ++self->filesReceived;
            else
                ++self->filesFailed;
            break;
        }
        default:
            fprintf(stderr, "Потомок: неожиданное сообщение %s\n", msgTypeName(msgType(&msg)));
            return false;
        }
    }
}
