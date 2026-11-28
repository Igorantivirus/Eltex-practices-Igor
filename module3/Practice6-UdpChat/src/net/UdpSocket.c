#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include <net/UdpSocket.h>

// public:

UdpSocket usInit()
{
    UdpSocket res;
    res.fd_ = -1;
    memset(&res.broadcast_, 0, sizeof(res.broadcast_));
    return res;
}

bool usOpenBroadcast(UdpSocket *const self, const uint16_t port, const char *const broadcastIp)
{
    self->broadcast_.sin_family = AF_INET;
    self->broadcast_.sin_port = htons(port);
    if (inet_pton(AF_INET, broadcastIp, &self->broadcast_.sin_addr) != 1)
    {
        fprintf(stderr, "Некорректный широковещательный адрес '%s'\n", broadcastIp);
        return false;
    }

    self->fd_ = socket(AF_INET, SOCK_DGRAM, 0);
    if (self->fd_ < 0)
    {
        perror("socket");
        return false;
    }
    const int on = 1;
    if (setsockopt(self->fd_, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)) != 0 ||
        setsockopt(self->fd_, SOL_SOCKET, SO_BROADCAST, &on, sizeof(on)) != 0)
    {
        perror("setsockopt");
        usClose(self);
        return false;
    }

    struct sockaddr_in local;
    memset(&local, 0, sizeof(local));
    local.sin_family = AF_INET;
    local.sin_port = htons(port);
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(self->fd_, (struct sockaddr *)&local, sizeof(local)) != 0)
    {
        perror("bind");
        usClose(self);
        return false;
    }
    return true;
}

UdpResult usSendBroadcast(const UdpSocket *const self, const String *const data)
{
    if (data->size > UDP_MAX_DATAGRAM)
        return UdpResultTooLong;
    ssize_t sent = sendto(self->fd_, sCStr(data), data->size, 0, (const struct sockaddr *)&self->broadcast_, sizeof(self->broadcast_));
    if (sent >= 0)
        return UdpResultOk;
    return errno == EINTR ? UdpResultInterrupted : UdpResultError;
}

UdpResult usReceive(const UdpSocket *const self, String *const data, struct sockaddr_in *const from)
{
    char      buffer[UDP_MAX_DATAGRAM];
    socklen_t fromLen = sizeof(*from);
    ssize_t   got = recvfrom(self->fd_, buffer, sizeof(buffer), 0, (struct sockaddr *)from, &fromLen);
    if (got < 0)
        return errno == EINTR ? UdpResultInterrupted : UdpResultError;
    *data = sInitCharArrayN(buffer, (size_t)got);
    return UdpResultOk;
}

void usClose(UdpSocket *const self)
{
    if (self->fd_ >= 0)
        close(self->fd_);
    self->fd_ = -1;
}
