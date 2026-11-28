#include <getopt.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

#include <server/ChatServer.h>
#include <utils/StopSignal.h>

#define DEFAULT_PORT 5001

static bool parsePort(const char *const text, uint16_t *const port)
{
    char         *end = NULL;
    unsigned long value = strtoul(text, &end, 10);
    if (*text == '\0' || *end != '\0' || value == 0 || value > 65535)
        return false;
    *port = (uint16_t)value;
    return true;
}

int main(int argc, char **argv)
{
    uint16_t port = DEFAULT_PORT;
    opterr = 0;
    int opt;
    while ((opt = getopt(argc, argv, ":p:")) != -1)
    {
        if (opt != 'p' || !parsePort(optarg, &port))
        {
            fprintf(stderr, "Использование: %s [-p порт]   (по умолчанию %d)\n", argv[0], DEFAULT_PORT);
            return EXIT_FAILURE;
        }
    }
    if (optind < argc)
    {
        fprintf(stderr, "Ошибка: лишний аргумент '%s'\n", argv[optind]);
        return EXIT_FAILURE;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    ssInstallDefault();

    ChatServer server = csInit();
    int        code = EXIT_FAILURE;
    if (csStart(&server, port))
    {
        csRun(&server);
        code = EXIT_SUCCESS;
    }
    csFree(&server);
    return code;
}
