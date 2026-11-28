#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>

#include <chat/UdpChat.h>

#define DEFAULT_PORT 5000
#define DEFAULT_BROADCAST "255.255.255.255"

static void printUsage(const char *const name)
{
    fprintf(stderr,
            "Использование: %s -n ник [-p порт] [-b адрес]\n"
            "  -n ник     имя в чате\n"
            "  -p порт    UDP-порт чата (по умолчанию %d)\n"
            "  -b адрес   широковещательный адрес (по умолчанию %s;\n"
            "             для сети 192.168.1.0/24 можно указать 192.168.1.255)\n",
            name, DEFAULT_PORT, DEFAULT_BROADCAST);
}

static bool parseArgs(UdpChatConfig *const config, int argc, char **argv)
{
    *config = (UdpChatConfig){.port = DEFAULT_PORT, .broadcastIp = DEFAULT_BROADCAST, .nick = NULL};
    opterr = 0;
    int opt;
    while ((opt = getopt(argc, argv, ":n:p:b:")) != -1)
    {
        switch (opt)
        {
        case 'n':
            config->nick = optarg;
            break;
        case 'p':
        {
            char         *end = NULL;
            unsigned long port = strtoul(optarg, &end, 10);
            if (*optarg == '\0' || *end != '\0' || port == 0 || port > 65535)
            {
                fprintf(stderr, "Ошибка: некорректный порт '%s'\n", optarg);
                return false;
            }
            config->port = (uint16_t)port;
            break;
        }
        case 'b':
            config->broadcastIp = optarg;
            break;
        case ':':
            fprintf(stderr, "Ошибка: для ключа -%c нужно значение\n", optopt);
            return false;
        default:
            fprintf(stderr, "Ошибка: неизвестный ключ -%c\n", optopt);
            return false;
        }
    }
    if (!config->nick)
        fprintf(stderr, "Ошибка: не указан ник (-n)\n");
    else if (optind < argc)
        fprintf(stderr, "Ошибка: лишний аргумент '%s'\n", argv[optind]);
    else
        return true;
    return false;
}

int main(int argc, char **argv)
{
    UdpChatConfig config;
    if (!parseArgs(&config, argc, argv))
    {
        printUsage(argv[0]);
        return EXIT_FAILURE;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);

    UdpChat chat = ucInit();
    int     code = ucOpen(&chat, &config) ? ucRun(&chat) : EXIT_FAILURE;
    ucFree(&chat);
    return code;
}
