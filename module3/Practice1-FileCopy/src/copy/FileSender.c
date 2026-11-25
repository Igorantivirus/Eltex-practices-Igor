#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <copy/FileSender.h>
#include <copy/Message.h>

// private:

static bool fsWaitReady(const FileSender *const self)
{
    Message msg;
    if (!msgReceive(&msg, self->channel_))
    {
        fprintf(stderr, "Родитель: канал закрыт, потомок не ответил\n");
        return false;
    }
    if (msgType(&msg) != MessageTypeReady)
    {
        fprintf(stderr, "Родитель: ожидалось READY, пришло %s\n", msgTypeName(msgType(&msg)));
        return false;
    }
    return true;
}

static int openSourceFile(const char *const path, uint64_t *const size)
{
    int fd = open(path, O_RDONLY);
    if (fd < 0)
    {
        fprintf(stderr, "Ошибка: файл '%s' не удалось открыть: %s\n", path, strerror(errno));
        return -1;
    }
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode))
    {
        fprintf(stderr, "Ошибка: '%s' не является обычным файлом\n", path);
        close(fd);
        return -1;
    }
    *size = (uint64_t)st.st_size;
    return fd;
}

// Передаёт содержимое блоками. Возвращает false, если сломался канал.
static SendResult fsSendContent(const FileSender *const self, const int fd, const char *const path, const uint64_t size)
{
    uint8_t  buffer[MESSAGE_MAX_PAYLOAD];
    uint64_t sent = 0;
    Message  msg;

    while (sent < size)
    {
        uint64_t left = size - sent;
        size_t   want = left < self->blockSize ? (size_t)left : self->blockSize;
        ssize_t  got = read(fd, buffer, want);
        if (got < 0 && errno == EINTR)
            continue;
        if (got <= 0) // ошибка чтения или файл укоротился во время передачи
        {
            fprintf(stderr, "Ошибка чтения '%s' (передано %llu из %llu байт)\n", path, (unsigned long long)sent, (unsigned long long)size);
            msg = msgInit(MessageTypeAbort);
            return msgSend(&msg, self->channel_) ? SendResultFileError : SendResultChannelError;
        }
        msgInitData(&msg, buffer, (uint32_t)got);
        if (!msgSend(&msg, self->channel_))
            return SendResultChannelError;
        sent += (uint64_t)got;
    }
    return SendResultOk;
}

// public:

FileSender fsInit(const Channel *const channel, const uint32_t blockSize)
{
    FileSender res;
    res.channel_ = channel;
    res.blockSize = blockSize == 0 || blockSize > MESSAGE_MAX_PAYLOAD ? MESSAGE_MAX_PAYLOAD : blockSize;
    return res;
}

SendResult fsSendFile(const FileSender *const self, const char *const path)
{
    uint64_t size = 0;
    int      fd = openSourceFile(path, &size); // сначала файл: READY тратим только на реальную передачу
    if (fd < 0)
        return SendResultFileError;

    Message msg;
    if (!msgInitFileInfo(&msg, path, size))
    {
        fprintf(stderr, "Ошибка: слишком длинное имя файла '%s'\n", path);
        close(fd);
        return SendResultFileError;
    }

    SendResult result = SendResultChannelError;
    if (fsWaitReady(self) && msgSend(&msg, self->channel_))
        result = fsSendContent(self, fd, path, size);
    close(fd);

    if (result == SendResultOk)
        printf("Родитель: '%s' отправлен (%llu байт)\n", path, (unsigned long long)size);
    return result;
}

bool fsFinish(const FileSender *const self)
{
    Message msg = msgInit(MessageTypeFinish);
    return fsWaitReady(self) && msgSend(&msg, self->channel_);
}
