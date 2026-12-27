#include <linux/netlink.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#define NETLINK_USER 31
#define USER_NL_MSG 0x10 // тип нашего сообщения в заголовке Netlink (>= NLMSG_MIN_TYPE)
#define MAX_PAYLOAD 1024 // максимальный размер payload

typedef enum
{
    MessageTypeSending = 'w', // Отправка текста
    MessageTypeRequest = 'r', // Запрос текста
    MessageTypeNotific = 'n', // Уведомление
    MessageTypeErrorms = 'e', // Ошибка
} MessageType;

// Утилитарные функции

static void printUsage(const char *const name)
{
    printf("Использование: %s <команда> [сообщение]\n", name);
    printf("  w <текст>  - отправить текст в ядро\n");
    printf("  r          - запросить текст из ядра\n");
    printf("  n <текст>  - отправить уведомление\n");
}

static bool isValidType(const char type)
{
    return type == MessageTypeSending || type == MessageTypeRequest || type == MessageTypeNotific;
}

static int openSocket(void)
{
    int sock = socket(PF_NETLINK, SOCK_RAW, NETLINK_USER);
    if (sock < 0)
    {
        perror("Ошибка создания сокета (модуль загружен?)");
        return -1;
    }

    struct sockaddr_nl srcAddr = {0};
    srcAddr.nl_family = AF_NETLINK;
    srcAddr.nl_pid = getpid();
    if (bind(sock, (struct sockaddr *)&srcAddr, sizeof(srcAddr)) < 0)
    {
        perror("Ошибка bind");
        close(sock);
        return -1;
    }

    // Чтобы не зависнуть, если ядро не ответит (например, буфер пуст)
    struct timeval timeout = {.tv_sec = 2, .tv_usec = 0};
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    return sock;
}

static bool sendMessage(const int sock, MessageType type, const char *const message)
{
    const size_t size = strlen(message);
    char         buffer[NLMSG_SPACE(MAX_PAYLOAD)] = {0};

    struct nlmsghdr *nlh = (struct nlmsghdr *)buffer;
    nlh->nlmsg_len = NLMSG_LENGTH(size + 2);
    nlh->nlmsg_type = USER_NL_MSG;
    nlh->nlmsg_pid = getpid();

    char *payload = NLMSG_DATA(nlh);
    payload[0] = (char)type;
    payload[1] = '|';
    memcpy(payload + 2, message, size);

    struct sockaddr_nl destAddr = {0};
    destAddr.nl_family = AF_NETLINK;
    destAddr.nl_pid = 0; // ядро

    if (sendto(sock, nlh, nlh->nlmsg_len, 0, (struct sockaddr *)&destAddr, sizeof(destAddr)) < 0)
    {
        perror("Ошибка отправки сообщения");
        return false;
    }
    return true;
}

static bool receiveMessage(const int sock)
{
    char          buffer[NLMSG_SPACE(MAX_PAYLOAD)] = {0};
    const ssize_t len = recv(sock, buffer, sizeof(buffer), 0);
    if (len < 0)
    {
        perror("Ответ не получен");
        return false;
    }

    struct nlmsghdr *nlh = (struct nlmsghdr *)buffer;
    if (!NLMSG_OK(nlh, (int)len))
    {
        fprintf(stderr, "Некорректный заголовок Netlink\n");
        return false;
    }

    const size_t      payloadLen = nlh->nlmsg_len - NLMSG_HDRLEN;
    const char *const payload = NLMSG_DATA(nlh);
    if (payloadLen < 2 || payload[1] != '|')
    {
        fprintf(stderr, "Неверный формат ответа\n");
        return false;
    }

    const int textLen = (int)(payloadLen - 2);
    if (payload[0] == MessageTypeErrorms)
    {
        fprintf(stderr, "Ошибка от ядра: %.*s\n", textLen, payload + 2);
        return false;
    }
    printf("Ответ ядра [%c]: %.*s\n", payload[0], textLen, payload + 2);
    return true;
}

// Основная программа

int main(int argc, char **argv)
{
    if (argc < 2 || argc > 3 || strlen(argv[1]) != 1 || !isValidType(argv[1][0]))
    {
        printUsage(argv[0]);
        return EXIT_FAILURE;
    }

    const MessageType type = (MessageType)argv[1][0];
    const char       *message = argc == 3 ? argv[2] : NULL;

    if (type == MessageTypeRequest)
    {
        if (message)
        {
            fprintf(stderr, "Команде r сообщение не нужно\n");
            return EXIT_FAILURE;
        }
        message = "?"; // ядро не принимает пустой payload
    }
    else if (!message || message[0] == '\0')
    {
        fprintf(stderr, "Для команды %c нужно сообщение\n", type);
        return EXIT_FAILURE;
    }
    if (strlen(message) > MAX_PAYLOAD - 2)
    {
        fprintf(stderr, "Сообщение длиннее %d байт\n", MAX_PAYLOAD - 2);
        return EXIT_FAILURE;
    }

    const int sock = openSocket();
    if (sock < 0)
        return EXIT_FAILURE;

    bool ok = sendMessage(sock, type, message);
    if (ok)
        printf("Отправлено: %c|%s\n", type, message);
    if (ok && type == MessageTypeRequest)
        ok = receiveMessage(sock);

    close(sock);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
