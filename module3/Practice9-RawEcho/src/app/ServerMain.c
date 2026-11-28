#include <stdio.h>
#include <stdlib.h>

#include <getopt.h>

#include <echo/EchoProtocol.h>
#include <server/EchoServer.h>
#include <utils/NumberParse.h>
#include <utils/StopSignal.h>

int main(int argc, char **argv)
{
    unsigned long port = ECHO_DEFAULT_PORT;
    opterr = 0;
    int opt;
    while ((opt = getopt(argc, argv, ":p:")) != -1)
    {
        if (opt != 'p' || !parseUnsigned(optarg, 1, 65535, &port))
        {
            fprintf(stderr, "Использование: sudo %s [-p порт]   (по умолчанию %d)\n", argv[0], ECHO_DEFAULT_PORT);
            return EXIT_FAILURE;
        }
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    ssInstallDefault();

    EchoServer server = esInit();
    int        code = EXIT_FAILURE;
    if (esOpen(&server, (uint16_t)port))
    {
        esRun(&server);
        code = EXIT_SUCCESS;
    }
    esFree(&server);
    return code;
}
