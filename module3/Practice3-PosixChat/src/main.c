#include <stdio.h>
#include <stdlib.h>

#include <chat/Chat.h>

int main(int argc, char **argv)
{
    if (argc != 2)
    {
        fprintf(stderr, "Использование: %s имя_очереди\n"
                        "Первый запуск создаёт очереди /<имя>_1 и /<имя>_2, второй - подключается к ним.\n",
                argv[0]);
        return EXIT_FAILURE;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);

    Chat chat = chatInit();
    int  code = chatOpen(&chat, argv[1]) ? chatRun(&chat) : EXIT_FAILURE;
    chatFree(&chat);
    return code;
}
