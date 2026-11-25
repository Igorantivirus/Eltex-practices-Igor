#include <stdio.h>
#include <stdlib.h>

#include <app/CopyApp.h>

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0); // строки родителя и потомка не перемешиваются блоками

    CopyConfig      config = ccInit();
    ArgsParseResult parse = ccParse(&config, argc, argv);

    int code = EXIT_FAILURE;
    switch (parse)
    {
    case ArgsParseResultOk:
        code = copyAppRun(&config);
        break;
    case ArgsParseResultHelp:
        ccPrintUsage(argv[0]);
        code = EXIT_SUCCESS;
        break;
    case ArgsParseResultNoFiles:
        fprintf(stderr, "Ошибка: не указано ни одного файла\n");
        ccPrintUsage(argv[0]);
        break;
    case ArgsParseResultInvalidArg:
        ccPrintUsage(argv[0]);
        break;
    }

    ccFree(&config);
    return code;
}
