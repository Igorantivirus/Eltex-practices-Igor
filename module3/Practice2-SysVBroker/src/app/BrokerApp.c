#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>

#include <app/BrokerApp.h>
#include <broker/Broker.h>
#include <broker/Publisher.h>
#include <broker/Subscriber.h>
#include <utils/StopSignal.h>

// private:

#define DEFAULT_SHUTDOWN_TIMEOUT 5

typedef struct
{
    AppMode     mode;
    const char *topic;      // для издателя
    unsigned    intervalMs; // -a
    unsigned    timeoutSec; // -t
    int         firstTopic; // индекс первой темы подписчика в argv
} AppArgs;

static void printUsage(const char *const name)
{
    fprintf(stderr,
            "Использование:\n"
            "  %s -b [-t сек]          брокер (t - таймаут ожидания при завершении, по умолчанию %d)\n"
            "  %s -p тема [-a мс]      издатель (без -a сообщения читаются из stdin,\n"
            "                          с -a генерируются автоматически каждые мс миллисекунд)\n"
            "  %s -s тема1 [тема2...]  подписчик\n",
            name, DEFAULT_SHUTDOWN_TIMEOUT, name, name);
}

static bool parseUnsigned(const char *const text, unsigned *const out)
{
    char         *end = NULL;
    unsigned long value = strtoul(text, &end, 10);
    if (*text == '\0' || *end != '\0' || value == 0 || value > 1000000)
        return false;
    *out = (unsigned)value;
    return true;
}

static bool setMode(AppArgs *const args, const AppMode mode)
{
    if (args->mode != AppModeNone)
    {
        fprintf(stderr, "Ошибка: можно указать только одну роль (-b, -p или -s)\n");
        return false;
    }
    args->mode = mode;
    return true;
}

static bool parseArgs(AppArgs *const args, int argc, char **argv)
{
    *args = (AppArgs){.mode = AppModeNone, .timeoutSec = DEFAULT_SHUTDOWN_TIMEOUT};
    opterr = 0;
    int opt;
    while ((opt = getopt(argc, argv, ":bp:sa:t:")) != -1)
    {
        bool ok = true;
        switch (opt)
        {
        case 'b':
            ok = setMode(args, AppModeBroker);
            break;
        case 'p':
            ok = setMode(args, AppModePublisher);
            args->topic = optarg;
            break;
        case 's':
            ok = setMode(args, AppModeSubscriber);
            break;
        case 'a':
            ok = parseUnsigned(optarg, &args->intervalMs);
            if (!ok)
                fprintf(stderr, "Ошибка: -a ожидает положительное число миллисекунд\n");
            break;
        case 't':
            ok = parseUnsigned(optarg, &args->timeoutSec);
            if (!ok)
                fprintf(stderr, "Ошибка: -t ожидает положительное число секунд\n");
            break;
        case ':':
            fprintf(stderr, "Ошибка: для ключа -%c нужно значение\n", optopt);
            ok = false;
            break;
        default:
            fprintf(stderr, "Ошибка: неизвестный ключ -%c\n", optopt);
            ok = false;
        }
        if (!ok)
            return false;
    }
    args->firstTopic = optind;

    if (args->mode == AppModeNone)
        fprintf(stderr, "Ошибка: не указана роль процесса\n");
    else if (args->mode == AppModeSubscriber && optind >= argc)
        fprintf(stderr, "Ошибка: подписчику нужна хотя бы одна тема\n");
    else if (args->mode != AppModeSubscriber && optind < argc)
        fprintf(stderr, "Ошибка: лишние аргументы, начиная с '%s'\n", argv[optind]);
    else
        return true;
    return false;
}

// ----- Роли ----- //

static int runBroker(const AppArgs *const args)
{
    Broker broker = brInit(args->timeoutSec);
    int    code = EXIT_FAILURE;
    if (brStart(&broker))
    {
        brRun(&broker);
        brShutdown(&broker);
        code = EXIT_SUCCESS;
    }
    brFree(&broker);
    return code;
}

static int runPublisher(const AppArgs *const args)
{
    Publisher publisher = pubInit(args->intervalMs);
    int       code = EXIT_FAILURE;
    if (pubSetTopic(&publisher, args->topic) && pubStart(&publisher))
    {
        pubRun(&publisher);
        pubStop(&publisher);
        code = EXIT_SUCCESS;
    }
    pubFree(&publisher);
    return code;
}

static int runSubscriber(const AppArgs *const args, int argc, char **argv)
{
    Subscriber subscriber = subInit();
    bool       ok = true;
    for (int i = args->firstTopic; i < argc && ok; ++i)
        ok = subAddTopic(&subscriber, argv[i]);

    if (ok && (ok = subStart(&subscriber)))
    {
        subRun(&subscriber);
        subStop(&subscriber);
    }
    subFree(&subscriber);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}

// public:

int brokerAppRun(int argc, char **argv)
{
    AppArgs args;
    if (!parseArgs(&args, argc, argv))
    {
        printUsage(argv[0]);
        return EXIT_FAILURE;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    ssInstallDefault();

    switch (args.mode)
    {
    case AppModeBroker:
        return runBroker(&args);
    case AppModePublisher:
        return runPublisher(&args);
    case AppModeSubscriber:
        return runSubscriber(&args, argc, argv);
    case AppModeNone:
        break;
    }
    return EXIT_FAILURE;
}
