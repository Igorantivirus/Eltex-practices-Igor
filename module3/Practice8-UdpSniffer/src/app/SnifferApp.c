#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <app/SnifferApp.h>
#include <capture/CaptureSession.h>
#include <capture/Filter.h>
#include <capture/PacketSource.h>
#include <utils/StopSignal.h>
#include <utils/String.h>

// private:

typedef struct
{
    Filter        filter;
    bool          filterSet;
    const char   *interfaceName; // NULL - все интерфейсы
    const char   *pcapPath;      // не NULL - читать из файла вместо живого захвата
    const char   *outputPath;    // не NULL - сохранить отчёт в файл
    CaptureLimits limits;
} SnifferArgs;

static void printUsage(const char *const name)
{
    fprintf(stderr,
            "Использование: sudo %s [-f фильтр] [-i интерфейс] [-c число] [-t секунд] [-o файл]\n"
            "               %s -r файл.pcap [-f фильтр] [-o файл]\n"
            "  -f фильтр    chat | dns | all | port:N (без ключа - выбор из меню)\n"
            "  -i интерфейс захват только на этом интерфейсе (по умолчанию - на всех)\n"
            "  -c число     остановиться после N подошедших сегментов\n"
            "  -t секунд    остановиться через N секунд\n"
            "  -o файл      сохранить отчёт в файл\n"
            "  -r файл      разобрать файл .pcap (Wireshark: Save As -> pcap) вместо живого захвата\n",
            name, name);
}

static bool parseCount(const char *const text, unsigned *const out)
{
    char         *end = NULL;
    unsigned long value = strtoul(text, &end, 10);
    if (*text == '\0' || *end != '\0' || value == 0 || value > 1000000)
        return false;
    *out = (unsigned)value;
    return true;
}

static bool parseArgs(SnifferArgs *const args, int argc, char **argv)
{
    memset(args, 0, sizeof(*args));
    opterr = 0;
    int opt;
    while ((opt = getopt(argc, argv, ":f:i:c:t:o:r:")) != -1)
    {
        bool ok = true;
        switch (opt)
        {
        case 'f':
            ok = args->filterSet = flParse(&args->filter, optarg);
            if (!ok)
                fprintf(stderr, "Ошибка: неизвестный фильтр '%s'\n", optarg);
            break;
        case 'i':
            args->interfaceName = optarg;
            break;
        case 'c':
            ok = parseCount(optarg, &args->limits.maxSegments);
            if (!ok)
                fprintf(stderr, "Ошибка: -c ожидает положительное число\n");
            break;
        case 't':
            ok = parseCount(optarg, &args->limits.maxSeconds);
            if (!ok)
                fprintf(stderr, "Ошибка: -t ожидает положительное число секунд\n");
            break;
        case 'o':
            args->outputPath = optarg;
            break;
        case 'r':
            args->pcapPath = optarg;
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
    if (optind < argc)
    {
        fprintf(stderr, "Ошибка: лишний аргумент '%s'\n", argv[optind]);
        return false;
    }
    return true;
}

// Выбор фильтра пользователем, если он не задан ключом -f
static bool chooseFilter(Filter *const filter)
{
    printf("Выберите фильтр:\n"
           "  1 - сообщения чата из задания 6\n"
           "  2 - DNS (порт 53)\n"
           "  3 - произвольный UDP-порт\n"
           "  4 - все UDP-сегменты\n");
    String choice = sInputCCO("> ");
    bool   ok = true;
    if (sCompareChars(&choice, "1") == 0)
        flParse(filter, "chat");
    else if (sCompareChars(&choice, "2") == 0)
        flParse(filter, "dns");
    else if (sCompareChars(&choice, "4") == 0)
        flParse(filter, "all");
    else if (sCompareChars(&choice, "3") == 0)
    {
        String port = sInputCCO("Порт: ");
        String text = sInitFormat("port:%s", sCStr(&port));
        ok = flParse(filter, sCStr(&text));
        sFree(&text);
        sFree(&port);
    }
    else
        ok = false;
    sFree(&choice);
    if (!ok)
        fprintf(stderr, "Некорректный выбор\n");
    return ok;
}

static void saveReport(const CaptureSession *const session, const char *const path)
{
    FILE *file = fopen(path, "w");
    if (!file)
    {
        perror(path);
        return;
    }
    csPrintReport(session, file);
    fclose(file);
    printf("Отчёт сохранён в %s\n", path);
}

// public:

int snifferAppRun(int argc, char **argv)
{
    SnifferArgs args;
    if (!parseArgs(&args, argc, argv))
    {
        printUsage(argv[0]);
        return EXIT_FAILURE;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (!args.filterSet && !chooseFilter(&args.filter))
        return EXIT_FAILURE;

    PacketSource source = psInit();
    bool         opened = args.pcapPath ? psOpenPcap(&source, args.pcapPath) : psOpenLive(&source, args.interfaceName);
    if (!opened)
        return EXIT_FAILURE;

    ssInstallDefault(); // Ctrl+C завершает захват, но не программу: отчёт всё равно будет
    CaptureSession session = csInit(args.filter);
    csRun(&session, &source, &args.limits);
    psClose(&source);

    printf("\n");
    csPrintReport(&session, stdout);
    if (args.outputPath)
        saveReport(&session, args.outputPath);

    csFree(&session);
    return EXIT_SUCCESS;
}
