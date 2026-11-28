#include <stdio.h>
#include <stdlib.h>

#include <getopt.h>
#include <unistd.h>

#include <client/EchoClient.h>
#include <echo/EchoProtocol.h>
#include <utils/NumberParse.h>
#include <utils/StopSignal.h>

#define DEFAULT_SERVER_IP "127.0.0.1"
#define DEFAULT_TIMEOUT_MS 2000

static void printUsage(const char *const name)
{
    fprintf(stderr,
            "Использование: sudo %s [-a адрес] [-p порт] [-l свой_порт] [-t мс]\n"
            "  -a адрес      адрес сервера (по умолчанию %s)\n"
            "  -p порт       порт сервера (по умолчанию %d)\n"
            "  -l свой_порт  свой UDP-порт (по умолчанию выбирается по pid)\n"
            "  -t мс         сколько ждать ответ (по умолчанию %d)\n",
            name, DEFAULT_SERVER_IP, ECHO_DEFAULT_PORT, DEFAULT_TIMEOUT_MS);
}

static bool parseArgs(EchoClientConfig *const config, int argc, char **argv)
{
    *config = (EchoClientConfig){
        .serverIp = DEFAULT_SERVER_IP,
        .serverPort = ECHO_DEFAULT_PORT,
        .localPort = (uint16_t)(40000 + getpid() % 20000),
        .replyTimeoutMs = DEFAULT_TIMEOUT_MS,
    };
    unsigned long value = 0;
    opterr = 0;
    int opt;
    while ((opt = getopt(argc, argv, ":a:p:l:t:")) != -1)
    {
        switch (opt)
        {
        case 'a':
            config->serverIp = optarg;
            break;
        case 'p':
        case 'l':
            if (!parseUnsigned(optarg, 1, 65535, &value))
            {
                fprintf(stderr, "Ошибка: некорректный порт '%s'\n", optarg);
                return false;
            }
            *(opt == 'p' ? &config->serverPort : &config->localPort) = (uint16_t)value;
            break;
        case 't':
            if (!parseUnsigned(optarg, 1, 60000, &value))
            {
                fprintf(stderr, "Ошибка: таймаут должен быть от 1 до 60000 мс\n");
                return false;
            }
            config->replyTimeoutMs = (int)value;
            break;
        case ':':
            fprintf(stderr, "Ошибка: для ключа -%c нужно значение\n", optopt);
            return false;
        default:
            fprintf(stderr, "Ошибка: неизвестный ключ -%c\n", optopt);
            return false;
        }
    }
    if (optind < argc)
    {
        fprintf(stderr, "Ошибка: лишний аргумент '%s'\n", argv[optind]);
        return false;
    }
    return true;
}

int main(int argc, char **argv)
{
    EchoClientConfig config;
    if (!parseArgs(&config, argc, argv))
    {
        printUsage(argv[0]);
        return EXIT_FAILURE;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    ssInstallDefault(); // Ctrl+C прерывает ввод, после чего клиент штатно отправляет сообщение о закрытии

    EchoClient client = ecInit();
    int        code = EXIT_FAILURE;
    if (ecOpen(&client, &config))
    {
        ecRun(&client);
        ecClose(&client);
        code = EXIT_SUCCESS;
    }
    ecFree(&client);
    return code;
}
