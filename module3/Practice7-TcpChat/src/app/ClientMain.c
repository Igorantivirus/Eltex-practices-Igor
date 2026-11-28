#include <getopt.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

#include <client/ChatClient.h>
#include <utils/StopSignal.h>

#define DEFAULT_HOST "127.0.0.1"
#define DEFAULT_PORT 5001

static void printUsage(const char *const name)
{
    fprintf(stderr,
            "Использование: %s -n ник [-a адрес] [-p порт] [-d папка]\n"
            "  -n ник     имя в чате\n"
            "  -a адрес   адрес сервера (по умолчанию %s)\n"
            "  -p порт    порт сервера (по умолчанию %d)\n"
            "  -d папка   куда сохранять полученные файлы (по умолчанию текущая)\n",
            name, DEFAULT_HOST, DEFAULT_PORT);
}

static bool parseArgs(ChatClientConfig *const config, int argc, char **argv)
{
    *config = (ChatClientConfig){.host = DEFAULT_HOST, .port = DEFAULT_PORT, .nick = NULL, .downloadDir = "."};
    opterr = 0;
    int opt;
    while ((opt = getopt(argc, argv, ":n:a:p:d:")) != -1)
    {
        switch (opt)
        {
        case 'n':
            config->nick = optarg;
            break;
        case 'a':
            config->host = optarg;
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
        case 'd':
            config->downloadDir = optarg;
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
    ChatClientConfig config;
    if (!parseArgs(&config, argc, argv))
    {
        printUsage(argv[0]);
        return EXIT_FAILURE;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    ssInstallDefault();

    ChatClient client = clInit();
    int        code = EXIT_FAILURE;
    if (clConnect(&client, &config))
    {
        clRun(&client);
        code = EXIT_SUCCESS;
    }
    clFree(&client);
    return code;
}
