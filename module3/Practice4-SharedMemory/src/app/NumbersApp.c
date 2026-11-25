#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>

#include <app/NumbersApp.h>
#include <numbers/BlockList.h>
#include <numbers/Consumer.h>
#include <numbers/Producer.h>
#include <utils/StopSignal.h>

// private:

typedef enum
{
    AppModeNone,
    AppModeProducer,
    AppModeConsumer
} AppMode;

typedef struct
{
    AppMode        mode;
    ProducerConfig producer;
    ConsumerConfig consumer;
} AppArgs;

static void printUsage(const char *const name)
{
    fprintf(stderr,
            "Использование:\n"
            "  %s -p [-m байт] [-i мс] [-n макс_чисел]   производитель\n"
            "      -m размер разделяемой памяти (по умолчанию 1024)\n"
            "      -i период генерации (по умолчанию 300 мс)\n"
            "      -n максимум чисел в наборе (по умолчанию 10)\n"
            "  %s -c [-i мс]                             потребитель (можно запускать несколько)\n"
            "      -i пауза после обработки набора (по умолчанию 500 мс)\n",
            name, name);
}

static bool parseUnsigned(const char *const text, const unsigned long min, const unsigned long max, unsigned long *const out)
{
    char         *end = NULL;
    unsigned long value = strtoul(text, &end, 10);
    if (*text == '\0' || *end != '\0' || value < min || value > max)
        return false;
    *out = value;
    return true;
}

static bool parseArgs(AppArgs *const args, int argc, char **argv)
{
    *args = (AppArgs){
        .mode = AppModeNone,
        .producer = {.memorySize = 1024, .intervalMs = 300, .maxCount = 10},
        .consumer = {.intervalMs = 500, .waitStartSec = 5},
    };
    unsigned long interval = 0, memory = 0, count = 0;
    bool          intervalSet = false;

    opterr = 0;
    int opt;
    while ((opt = getopt(argc, argv, ":pcm:i:n:")) != -1)
    {
        bool ok = true;
        switch (opt)
        {
        case 'p':
        case 'c':
            ok = args->mode == AppModeNone;
            if (!ok)
                fprintf(stderr, "Ошибка: укажите только одну роль (-p или -c)\n");
            args->mode = opt == 'p' ? AppModeProducer : AppModeConsumer;
            break;
        case 'm':
            ok = parseUnsigned(optarg, sizeof(BlockListHeader) + sizeof(ShmBlock) + sizeof(int32_t), 64ul * 1024 * 1024, &memory);
            if (ok)
                args->producer.memorySize = memory;
            else
                fprintf(stderr, "Ошибка: некорректный размер памяти '%s'\n", optarg);
            break;
        case 'i':
            ok = intervalSet = parseUnsigned(optarg, 1, 60000, &interval);
            if (!ok)
                fprintf(stderr, "Ошибка: интервал должен быть от 1 до 60000 мс\n");
            break;
        case 'n':
            ok = parseUnsigned(optarg, 1, 100000, &count);
            if (ok)
                args->producer.maxCount = (unsigned)count;
            else
                fprintf(stderr, "Ошибка: некорректное количество чисел '%s'\n", optarg);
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
    if (intervalSet)
        args->producer.intervalMs = args->consumer.intervalMs = (unsigned)interval;

    if (args->mode == AppModeNone)
        fprintf(stderr, "Ошибка: не указана роль процесса\n");
    else if (optind < argc)
        fprintf(stderr, "Ошибка: лишний аргумент '%s'\n", argv[optind]);
    else
        return true;
    return false;
}

static int runProducer(const ProducerConfig *const config)
{
    Producer producer = prInit(*config);
    if (!prStart(&producer))
        return EXIT_FAILURE;
    prGenerate(&producer);
    prWaitProcessed(&producer);
    prStop(&producer);
    return EXIT_SUCCESS;
}

static int runConsumer(const ConsumerConfig *const config)
{
    Consumer consumer = cnInit(*config);
    if (!cnStart(&consumer))
        return EXIT_FAILURE;
    cnRun(&consumer);
    cnStop(&consumer);
    return EXIT_SUCCESS;
}

// public:

int numbersAppRun(int argc, char **argv)
{
    AppArgs args;
    if (!parseArgs(&args, argc, argv))
    {
        printUsage(argv[0]);
        return EXIT_FAILURE;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    ssInstallDefault();
    return args.mode == AppModeProducer ? runProducer(&args.producer) : runConsumer(&args.consumer);
}
