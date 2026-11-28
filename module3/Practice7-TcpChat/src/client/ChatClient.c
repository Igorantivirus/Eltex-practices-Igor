#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <client/ChatClient.h>
#include <protocol/Packet.h>
#include <utils/StopSignal.h>

// private:

#define POLL_KEYBOARD 0
#define POLL_SERVER 1

static bool clSendPacket(const ChatClient *const self, const Packet *const packet)
{
    ByteBuffer data = bbInit();
    bool       ok = pkEncode(packet, &data) && tsWriteAll(&self->socket_, &data);
    bbFree(&data);
    return ok;
}

// ----- Отправка файла ----- //

static bool clSendFileContent(const ChatClient *const self, const int fd, const uint64_t size)
{
    uint8_t  chunk[PACKET_FILE_CHUNK];
    uint64_t sent = 0;
    while (sent < size)
    {
        ssize_t got = read(fd, chunk, sizeof(chunk));
        if (got < 0 && errno == EINTR)
            continue;
        if (got <= 0)
            return false;
        Packet packet = pkInit(PacketTypeFileChunk, NULL);
        bbAppend(&packet.body, chunk, (size_t)got);
        bool ok = clSendPacket(self, &packet);
        pkFree(&packet);
        if (!ok)
            return false;
        sent += (uint64_t)got;
    }
    return true;
}

static void clSendFile(ChatClient *const self, const char *const path)
{
    int         fd = open(path, O_RDONLY);
    struct stat st;
    if (fd < 0 || fstat(fd, &st) != 0 || !S_ISREG(st.st_mode))
    {
        fprintf(stderr, "Не удалось открыть файл '%s'\n", path);
        if (fd >= 0)
            close(fd);
        return;
    }
    const char *slash = strrchr(path, '/');
    const char *name = slash ? slash + 1 : path;

    Packet start;
    pkInitFileStart(&start, name, (uint64_t)st.st_size);
    bool ok = clSendPacket(self, &start);
    pkFree(&start);

    if (ok)
    {
        // Файл не прочитался до конца - сообщаем получателям, чтобы удалили недокачанное
        bool   complete = clSendFileContent(self, fd, (uint64_t)st.st_size);
        Packet end = pkInit(complete ? PacketTypeFileEnd : PacketTypeFileAbort, NULL);
        ok = clSendPacket(self, &end);
        pkFree(&end);
        if (complete && ok)
            printf("*** Файл '%s' отправлен (%lld байт)\n", name, (long long)st.st_size);
    }
    close(fd);
    if (!ok)
    {
        fprintf(stderr, "Соединение с сервером потеряно\n");
        self->running_ = false;
    }
}

// ----- Клавиатура ----- //

static void clHandleLine(ChatClient *const self, const String *const line)
{
    if (sIsEmpty(line))
        return;
    if (sCompareChars(line, CLIENT_EXIT_COMMAND) == 0)
    {
        self->running_ = false;
        return;
    }
    const size_t prefix = strlen(CLIENT_FILE_COMMAND);
    if (line->size > prefix && strncmp(sCStr(line), CLIENT_FILE_COMMAND, prefix) == 0)
    {
        clSendFile(self, sCStr(line) + prefix);
        return;
    }
    if (line->size > PACKET_MAX_BODY)
    {
        fprintf(stderr, "Сообщение слишком длинное\n");
        return;
    }
    Packet packet = pkInitText(PacketTypeText, NULL, sCStr(line));
    if (!clSendPacket(self, &packet))
        self->running_ = false;
    pkFree(&packet);
}

static void clOnKeyboard(ChatClient *const self)
{
    char    chunk[4096];
    ssize_t got = read(STDIN_FILENO, chunk, sizeof(chunk));
    if (got < 0 && errno == EINTR)
        return;
    if (got <= 0) // Ctrl+D
    {
        self->running_ = false;
        return;
    }
    bbAppend(&self->keyboard_, chunk, (size_t)got);

    // Разбираем все полные строки; хвост без '\n' ждёт продолжения
    while (self->running_)
    {
        const uint8_t *data = bbData(&self->keyboard_);
        const uint8_t *newline = data ? memchr(data, '\n', self->keyboard_.size) : NULL;
        if (!newline)
            break;
        String line = sInitCharArrayN((const char *)data, (size_t)(newline - data));
        bbConsume(&self->keyboard_, (size_t)(newline - data) + 1);
        clHandleLine(self, &line);
        sFree(&line);
    }
}

// ----- Сервер ----- //

static void clHandlePacket(ChatClient *const self, const Packet *const packet)
{
    String text = sInitEmpty();
    switch (packet->type)
    {
    case PacketTypeText:
        text = pkBodyText(packet);
        printf("[%s] %s\n", sCStr(&packet->sender), sCStr(&text));
        break;
    case PacketTypeInfo:
        text = pkBodyText(packet);
        printf("*** %s\n", sCStr(&text));
        break;
    case PacketTypeError:
        text = pkBodyText(packet);
        fprintf(stderr, "Ошибка сервера: %s\n", sCStr(&text));
        self->running_ = false;
        break;
    case PacketTypeFileStart:
    case PacketTypeFileChunk:
    case PacketTypeFileEnd:
    case PacketTypeFileAbort:
        frHandle(&self->files_, packet);
        break;
    default:
        break;
    }
    sFree(&text);
}

static void clOnServer(ChatClient *const self)
{
    TcpIoResult result = tsReadAvailable(&self->socket_, &self->fromServer_);
    if (result == TcpIoClosed || result == TcpIoError)
    {
        printf("*** Сервер закрыл соединение\n");
        self->running_ = false;
        return;
    }
    while (self->running_)
    {
        Packet             packet;
        PacketDecodeResult decode = pkDecode(&packet, &self->fromServer_);
        if (decode == PacketDecodeNeedMore)
            break;
        if (decode == PacketDecodeInvalid)
        {
            fprintf(stderr, "Некорректные данные от сервера\n");
            self->running_ = false;
            break;
        }
        clHandlePacket(self, &packet);
        pkFree(&packet);
    }
}

// public:

ChatClient clInit()
{
    ChatClient res;
    res.socket_ = tsInit();
    res.nick_ = sInitEmpty();
    res.fromServer_ = bbInit();
    res.keyboard_ = bbInit();
    res.files_ = frInit(".");
    res.running_ = false;
    return res;
}

bool clConnect(ChatClient *const self, const ChatClientConfig *const config)
{
    if (!config->nick || strlen(config->nick) == 0 || strlen(config->nick) > PACKET_MAX_NICK)
    {
        fprintf(stderr, "Ник должен быть от 1 до %d байт\n", PACKET_MAX_NICK);
        return false;
    }
    struct stat st;
    if (stat(config->downloadDir, &st) != 0 || !S_ISDIR(st.st_mode))
    {
        fprintf(stderr, "Папка для загрузок '%s' не существует\n", config->downloadDir);
        return false;
    }
    frFree(&self->files_);
    self->files_ = frInit(config->downloadDir);

    if (!tsConnect(&self->socket_, config->host, config->port))
        return false;
    self->nick_ = sInitCharArray(config->nick);

    Packet hello = pkInitText(PacketTypeHello, NULL, config->nick);
    bool   ok = clSendPacket(self, &hello);
    pkFree(&hello);
    return ok;
}

void clRun(ChatClient *const self)
{
    printf("Подключено как '%s'. Сообщения - просто текстом, %sпуть - отправить файл, %s - выход\n",
           sCStr(&self->nick_), CLIENT_FILE_COMMAND, CLIENT_EXIT_COMMAND);

    struct pollfd fds[2];
    fds[POLL_KEYBOARD] = (struct pollfd){.fd = STDIN_FILENO, .events = POLLIN};
    fds[POLL_SERVER] = (struct pollfd){.fd = tsFd(&self->socket_), .events = POLLIN};

    self->running_ = true;
    while (self->running_ && !ssIsRequested())
    {
        if (poll(fds, 2, -1) < 0)
        {
            if (errno == EINTR)
                continue; // Ctrl+C - проверим флаг
            perror("poll");
            break;
        }
        // Сначала сервер: сообщения не должны "застревать", пока пользователь печатает
        if (fds[POLL_SERVER].revents & (POLLIN | POLLHUP | POLLERR))
            clOnServer(self);
        if (self->running_ && fds[POLL_KEYBOARD].revents & (POLLIN | POLLHUP))
            clOnKeyboard(self);
    }
    printf("Отключение от сервера\n");
}

void clFree(ChatClient *const self)
{
    tsClose(&self->socket_);
    sFree(&self->nick_);
    bbFree(&self->fromServer_);
    bbFree(&self->keyboard_);
    frFree(&self->files_);
}
