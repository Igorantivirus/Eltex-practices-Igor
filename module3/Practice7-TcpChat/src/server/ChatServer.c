#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/epoll.h>
#include <unistd.h>

#include <protocol/Packet.h>
#include <server/ChatServer.h>
#include <server/ClientConnection.h>
#include <utils/StopSignal.h>

// private:

#define SERVER_MAX_EVENTS 64
#define SERVER_MAX_OUTPUT (32u * 1024 * 1024) // клиент, который не успевает читать, отключается

//  Учёт клиентов  //

static ClientConnection *csClientAt(const ChatServer *const self, const size_t index)
{
    return *(ClientConnection **)daGetAt(&self->clients_, index);
}

static long csFindByFd(const ChatServer *const self, const int fd)
{
    for (size_t i = 0; i < self->clients_.size; ++i)
        if (tsFd(&csClientAt(self, i)->socket) == fd)
            return (long)i;
    return -1;
}

static bool csIsNickTaken(const ChatServer *const self, const String *const nick)
{
    for (size_t i = 0; i < self->clients_.size; ++i)
        if (sCompare(&csClientAt(self, i)->nick, nick) == 0)
            return true;
    return false;
}

// Подписка на EPOLLOUT нужна, только пока есть неотправленные данные,
// иначе epoll будет непрерывно сообщать "можно писать"
static void csUpdateEvents(const ChatServer *const self, const ClientConnection *const client)
{
    struct epoll_event ev;
    memset(&ev, 0, sizeof(ev));
    ev.events = EPOLLIN | (bbIsEmpty(&client->output) ? 0 : EPOLLOUT);
    ev.data.fd = tsFd(&client->socket);
    epoll_ctl(self->epollFd_, EPOLL_CTL_MOD, ev.data.fd, &ev);
}

//  Отправка  //

static void csQueue(const ChatServer *const self, ClientConnection *const client, const Packet *const packet)
{
    if (client->output.size > SERVER_MAX_OUTPUT)
        return; // клиент будет отключён в csFlush
    pkEncode(packet, &client->output);
    csUpdateEvents(self, client);
}

// Всем зарегистрированным, кроме except
static void csBroadcast(const ChatServer *const self, const Packet *const packet, const ClientConnection *const except)
{
    for (size_t i = 0; i < self->clients_.size; ++i)
    {
        ClientConnection *client = csClientAt(self, i);
        if (client != except && ccIsRegistered(client) && !client->closing)
            csQueue(self, client, packet);
    }
}

static void csBroadcastInfo(const ChatServer *const self, const String *const text, const ClientConnection *const except)
{
    Packet info = pkInitText(PacketTypeInfo, NULL, sCStr(text));
    csBroadcast(self, &info, except);
    pkFree(&info);
    printf("Сервер: %s\n", sCStr(text));
}

static void csSendText(const ChatServer *const self, ClientConnection *const client, const PacketType type, const String *const text)
{
    Packet packet = pkInitText(type, NULL, sCStr(text));
    csQueue(self, client, &packet);
    pkFree(&packet);
}

//  Отключение  //

static void csDisconnect(ChatServer *const self, const size_t index)
{
    ClientConnection *client = csClientAt(self, index);
    epoll_ctl(self->epollFd_, EPOLL_CTL_DEL, tsFd(&client->socket), NULL);

    if (ccIsRegistered(client))
    {
        if (client->sendingFile) // получатели удалят недокачанный файл
        {
            Packet abort = pkInit(PacketTypeFileAbort, sCStr(&client->nick));
            csBroadcast(self, &abort, client);
            pkFree(&abort);
        }
        String text = sInitFormat("%s больше не в чате", sCStr(&client->nick));
        csBroadcastInfo(self, &text, client);
        sFree(&text);
    }
    else
        printf("Сервер: соединение %s закрыто\n", sCStr(&client->address));

    daRemove(&self->clients_, index); // ccDestroyVoid закроет сокет и освободит память
}

//  Обработка пакетов  //

static void csHandleHello(ChatServer *const self, ClientConnection *const client, const Packet *const packet)
{
    String nick = pkBodyText(packet);
    String error = sInitEmpty();
    if (nick.size == 0 || nick.size > PACKET_MAX_NICK)
        error = sInitFormat("Ник должен быть от 1 до %d байт", PACKET_MAX_NICK);
    else if (csIsNickTaken(self, &nick))
        error = sInitFormat("Ник '%s' уже занят", sCStr(&nick));

    if (!sIsEmpty(&error))
    {
        csSendText(self, client, PacketTypeError, &error);
        client->closing = true;
        sFree(&error);
        sFree(&nick);
        return;
    }

    // Приветствие и список тех, кто уже в чате
    String welcome = sInitFormat("Добро пожаловать, %s! В чате:", sCStr(&nick));
    size_t online = 0;
    for (size_t i = 0; i < self->clients_.size; ++i)
    {
        const ClientConnection *other = csClientAt(self, i);
        if (other != client && ccIsRegistered(other))
        {
            sAppendChars(&welcome, online++ == 0 ? " " : ", ");
            sAppendChars(&welcome, sCStr(&other->nick));
        }
    }
    if (online == 0)
        sAppendChars(&welcome, " пока никого");
    csSendText(self, client, PacketTypeInfo, &welcome);
    sFree(&welcome);

    client->nick = nick; // владение строкой переходит клиенту
    String text = sInitFormat("%s теперь в чате (%s)", sCStr(&client->nick), sCStr(&client->address));
    csBroadcastInfo(self, &text, client);
    sFree(&text);
}

// Текст и части файлов: подставляем ник отправителя и рассылаем остальным
static void csForward(const ChatServer *const self, ClientConnection *const client, Packet *const packet)
{
    if (packet->type == PacketTypeFileStart)
    {
        String   name = sInitEmpty();
        uint64_t size = 0;
        if (pkParseFileStart(packet, &name, &size))
            printf("Сервер: %s отправляет файл '%s' (%llu байт)\n", sCStr(&client->nick), sCStr(&name), (unsigned long long)size);
        sFree(&name);
        client->sendingFile = true;
    }
    else if (packet->type == PacketTypeFileEnd)
        client->sendingFile = false;

    sFree(&packet->sender);
    packet->sender = sInitString(&client->nick);
    csBroadcast(self, packet, client);
}

// false - клиента нужно отключить
static bool csHandlePacket(ChatServer *const self, ClientConnection *const client, Packet *const packet)
{
    if (!ccIsRegistered(client))
    {
        if (packet->type != PacketTypeHello)
            return false; // до представления ничего другого не принимаем
        csHandleHello(self, client, packet);
        return true;
    }
    switch (packet->type)
    {
    case PacketTypeText:
    case PacketTypeFileStart:
    case PacketTypeFileChunk:
    case PacketTypeFileEnd:
    case PacketTypeFileAbort:
        csForward(self, client, packet);
        return true;
    default:
        return false; // клиент не может слать Hello повторно, Info и Error
    }
}

// false - клиента нужно отключить
static bool csOnReadable(ChatServer *const self, ClientConnection *const client)
{
    TcpIoResult result = tsReadAvailable(&client->socket, &client->input);
    if (result == TcpIoClosed || result == TcpIoError)
        return false;

    while (!client->closing)
    {
        Packet             packet;
        PacketDecodeResult decode = pkDecode(&packet, &client->input);
        if (decode == PacketDecodeNeedMore)
            break;
        if (decode == PacketDecodeInvalid)
        {
            printf("Сервер: некорректные данные от %s\n", ccName(client));
            return false;
        }
        bool ok = csHandlePacket(self, client, &packet);
        pkFree(&packet);
        if (!ok)
            return false;
    }
    return true;
}

// false - клиента нужно отключить
static bool csFlush(ChatServer *const self, ClientConnection *const client)
{
    if (client->output.size > SERVER_MAX_OUTPUT)
    {
        printf("Сервер: %s не успевает принимать данные\n", ccName(client));
        return false;
    }
    TcpIoResult result = tsWriteSome(&client->socket, &client->output);
    if (result == TcpIoError)
        return false;
    csUpdateEvents(self, client);
    return !(client->closing && bbIsEmpty(&client->output)); // после Error - закрыть, когда всё ушло
}

static void csAcceptAll(ChatServer *const self)
{
    TcpSocket socket;
    String    address = sInitEmpty();
    while (tsAccept(&self->listener_, &socket, &address))
    {
        ClientConnection *client = ccCreate(socket, &address);
        sFree(&address);
        if (!client || !tsSetNonBlocking(&client->socket))
        {
            ccDestroy(client);
            continue;
        }
        struct epoll_event ev;
        memset(&ev, 0, sizeof(ev));
        ev.events = EPOLLIN;
        ev.data.fd = tsFd(&client->socket);
        if (epoll_ctl(self->epollFd_, EPOLL_CTL_ADD, ev.data.fd, &ev) != 0)
        {
            ccDestroy(client);
            continue;
        }
        daPushBack(&self->clients_, &client);
        printf("Сервер: новое соединение %s\n", sCStr(&client->address));
    }
}

static void csHandleEvent(ChatServer *const self, const struct epoll_event *const ev)
{
    if (ev->data.fd == tsFd(&self->listener_))
    {
        csAcceptAll(self);
        return;
    }
    long index = csFindByFd(self, ev->data.fd);
    if (index < 0)
        return; // клиента уже отключили при обработке предыдущего события
    ClientConnection *client = csClientAt(self, (size_t)index);

    bool alive = !(ev->events & EPOLLERR);
    if (alive && (ev->events & (EPOLLIN | EPOLLHUP)))
        alive = csOnReadable(self, client);
    if (alive && (ev->events & EPOLLOUT || !bbIsEmpty(&client->output)))
        alive = csFlush(self, client);
    if (!alive)
        csDisconnect(self, (size_t)index);
}

// При завершении - предупредить всех и попытаться дослать остатки
static void csShutdown(ChatServer *const self)
{
    String text = sInitCharArray("Сервер завершает работу");
    csBroadcastInfo(self, &text, NULL);
    sFree(&text);
    for (size_t i = 0; i < self->clients_.size; ++i)
        tsWriteSome(&csClientAt(self, i)->socket, &csClientAt(self, i)->output);
}

// public:

ChatServer csInit()
{
    ChatServer res;
    res.listener_ = tsInit();
    res.epollFd_ = -1;
    res.clients_ = daInitType(ClientConnection *, ccDestroyVoid);
    return res;
}

bool csStart(ChatServer *const self, const uint16_t port)
{
    if (!tsListen(&self->listener_, port) || !tsSetNonBlocking(&self->listener_))
        return false;
    self->epollFd_ = epoll_create1(0);
    if (self->epollFd_ < 0)
    {
        perror("epoll_create1");
        return false;
    }
    struct epoll_event ev;
    memset(&ev, 0, sizeof(ev));
    ev.events = EPOLLIN;
    ev.data.fd = tsFd(&self->listener_);
    if (epoll_ctl(self->epollFd_, EPOLL_CTL_ADD, ev.data.fd, &ev) != 0)
    {
        perror("epoll_ctl");
        return false;
    }
    printf("Сервер: слушаю порт %u (pid %d)\n", port, (int)getpid());
    return true;
}

void csRun(ChatServer *const self)
{
    struct epoll_event events[SERVER_MAX_EVENTS];
    while (!ssIsRequested())
    {
        int count = epoll_wait(self->epollFd_, events, SERVER_MAX_EVENTS, -1);
        if (count < 0)
        {
            if (errno == EINTR)
                continue; // сигнал - проверим флаг завершения
            perror("epoll_wait");
            break;
        }
        for (int i = 0; i < count; ++i)
            csHandleEvent(self, &events[i]);
    }
    csShutdown(self);
}

void csFree(ChatServer *const self)
{
    daFree(&self->clients_);
    tsClose(&self->listener_);
    if (self->epollFd_ >= 0)
        close(self->epollFd_);
    self->epollFd_ = -1;
}
