#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include <net/TcpSocket.h>

// private:

#define TCP_READ_CHUNK 65536

// public:

TcpSocket tsInit()
{
    return tsFromFd(-1);
}

TcpSocket tsFromFd(const int fd)
{
    TcpSocket res;
    res.fd_ = fd;
    return res;
}

bool tsListen(TcpSocket *const self, const uint16_t port)
{
    self->fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (self->fd_ < 0)
    {
        perror("socket");
        return false;
    }
    const int on = 1;
    setsockopt(self->fd_, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)); // быстрый перезапуск сервера

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(self->fd_, (struct sockaddr *)&addr, sizeof(addr)) != 0 || listen(self->fd_, SOMAXCONN) != 0)
    {
        perror("bind/listen");
        tsClose(self);
        return false;
    }
    return true;
}

bool tsAccept(const TcpSocket *const self, TcpSocket *const client, String *const address)
{
    struct sockaddr_in addr;
    socklen_t          len = sizeof(addr);
    int                fd = accept(self->fd_, (struct sockaddr *)&addr, &len);
    if (fd < 0)
        return false;
    char ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &addr.sin_addr, ip, sizeof(ip));
    *address = sInitFormat("%s:%u", ip, ntohs(addr.sin_port));
    *client = tsFromFd(fd);
    return true;
}

bool tsConnect(TcpSocket *const self, const char *const host, const uint16_t port)
{
    struct addrinfo hints, *list = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    char service[8];
    snprintf(service, sizeof(service), "%u", port);
    int err = getaddrinfo(host, service, &hints, &list);
    if (err != 0)
    {
        fprintf(stderr, "Не удалось найти адрес '%s': %s\n", host, gai_strerror(err));
        return false;
    }
    for (struct addrinfo *it = list; it && self->fd_ < 0; it = it->ai_next)
    {
        self->fd_ = socket(it->ai_family, it->ai_socktype, it->ai_protocol);
        if (self->fd_ >= 0 && connect(self->fd_, it->ai_addr, it->ai_addrlen) != 0)
            tsClose(self);
    }
    freeaddrinfo(list);
    if (self->fd_ < 0)
        fprintf(stderr, "Не удалось подключиться к %s:%u: %s\n", host, port, strerror(errno));
    return self->fd_ >= 0;
}

bool tsSetNonBlocking(const TcpSocket *const self)
{
    int flags = fcntl(self->fd_, F_GETFL, 0);
    return flags >= 0 && fcntl(self->fd_, F_SETFL, flags | O_NONBLOCK) == 0;
}

int tsFd(const TcpSocket *const self)
{
    return self->fd_;
}

TcpIoResult tsReadAvailable(const TcpSocket *const self, ByteBuffer *const buffer)
{
    uint8_t chunk[TCP_READ_CHUNK];
    bool    gotSomething = false;
    while (true)
    {
        ssize_t got = read(self->fd_, chunk, sizeof(chunk));
        if (got > 0)
        {
            bbAppend(buffer, chunk, (size_t)got);
            gotSomething = true;
            if ((size_t)got < sizeof(chunk))
                return TcpIoOk; // всё доступное прочитано
            continue;
        }
        if (got == 0)
            return gotSomething ? TcpIoOk : TcpIoClosed; // о закрытии узнаем при следующем вызове
        if (errno == EINTR)
            continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK)
            return gotSomething ? TcpIoOk : TcpIoWouldBlock;
        return TcpIoError;
    }
}

TcpIoResult tsWriteSome(const TcpSocket *const self, ByteBuffer *const buffer)
{
    while (!bbIsEmpty(buffer))
    {
        ssize_t sent = send(self->fd_, bbData(buffer), buffer->size, MSG_NOSIGNAL);
        if (sent > 0)
        {
            bbConsume(buffer, (size_t)sent);
            continue;
        }
        if (sent < 0 && errno == EINTR)
            continue;
        if (sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
            return TcpIoWouldBlock;
        return TcpIoError;
    }
    return TcpIoOk;
}

bool tsWriteAll(const TcpSocket *const self, const ByteBuffer *const buffer)
{
    size_t done = 0;
    while (done < buffer->size)
    {
        ssize_t sent = send(self->fd_, bbData(buffer) + done, buffer->size - done, MSG_NOSIGNAL);
        if (sent < 0 && errno == EINTR)
            continue;
        if (sent <= 0)
            return false;
        done += (size_t)sent;
    }
    return true;
}

void tsClose(TcpSocket *const self)
{
    if (self->fd_ >= 0)
        close(self->fd_);
    self->fd_ = -1;
}
