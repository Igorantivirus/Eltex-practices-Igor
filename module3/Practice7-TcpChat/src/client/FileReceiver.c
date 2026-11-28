#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <client/FileReceiver.h>

// private:

static void incomingFileFree(void *ptr)
{
    IncomingFile *file = ptr;
    if (file->fd >= 0)
    {
        close(file->fd);
        unlink(sCStr(&file->path)); // файл не докачан
    }
    sFree(&file->sender);
    sFree(&file->path);
}

static long frFind(const FileReceiver *const self, const String *const sender)
{
    for (size_t i = 0; i < self->files_.size; ++i)
        if (sCompare(&((IncomingFile *)daGetAt(&self->files_, i))->sender, sender) == 0)
            return (long)i;
    return -1;
}

// Из присланного имени берём только последнюю компоненту пути: файл не должен
// попасть за пределы папки загрузок (защита от "../../.bashrc")
static String safeBaseName(const String *const name)
{
    const char *str = sCStr(name);
    const char *slash = strrchr(str, '/');
    const char *base = slash ? slash + 1 : str;
    if (base[0] == '\0' || strcmp(base, ".") == 0 || strcmp(base, "..") == 0)
        base = "file";
    return sInitCharArray(base);
}

static void frStart(FileReceiver *const self, const Packet *const packet)
{
    String   name = sInitEmpty();
    uint64_t size = 0;
    if (!pkParseFileStart(packet, &name, &size))
        return;

    long old = frFind(self, &packet->sender);
    if (old >= 0) // предыдущий файл от этого участника так и не завершился
        daRemove(&self->files_, (size_t)old);

    String       base = safeBaseName(&name);
    IncomingFile file = {
        .sender = sInitString(&packet->sender),
        .path = sInitFormat("%s/%s_%s", sCStr(&self->directory_), sCStr(&packet->sender), sCStr(&base)),
        .fd = -1,
        .expected = size,
        .received = 0,
    };
    file.fd = open(sCStr(&file.path), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (file.fd < 0)
        fprintf(stderr, "Не удалось создать '%s': %s\n", sCStr(&file.path), strerror(errno));
    else
        printf("*** %s отправляет файл '%s' (%llu байт)\n", sCStr(&packet->sender), sCStr(&base), (unsigned long long)size);
    daPushBack(&self->files_, &file); // даже при ошибке: чтобы молча пропустить куски

    sFree(&base);
    sFree(&name);
}

static void frChunk(FileReceiver *const self, IncomingFile *const file, const Packet *const packet)
{
    (void)self;
    if (file->fd < 0)
        return;
    size_t         left = packet->body.size;
    const uint8_t *data = bbData(&packet->body);
    while (left > 0)
    {
        ssize_t written = write(file->fd, data, left);
        if (written < 0 && errno == EINTR)
            continue;
        if (written < 0)
        {
            perror("Запись файла");
            close(file->fd);
            unlink(sCStr(&file->path));
            file->fd = -1;
            return;
        }
        data += written;
        left -= (size_t)written;
    }
    file->received += packet->body.size;
}

static void frEnd(FileReceiver *const self, const size_t index)
{
    IncomingFile *file = daGetAt(&self->files_, index);
    if (file->fd >= 0)
    {
        close(file->fd);
        file->fd = -1; // теперь incomingFileFree файл не удалит
        if (file->received == file->expected)
            printf("*** Файл от %s сохранён: %s (%llu байт)\n", sCStr(&file->sender), sCStr(&file->path), (unsigned long long)file->received);
        else
            printf("*** Файл от %s повреждён: получено %llu из %llu байт\n", sCStr(&file->sender),
                   (unsigned long long)file->received, (unsigned long long)file->expected);
    }
    daRemove(&self->files_, index);
}

// public:

FileReceiver frInit(const char *const directory)
{
    FileReceiver res;
    res.directory_ = sInitCharArray(directory);
    res.files_ = daInitType(IncomingFile, incomingFileFree);
    return res;
}

void frFree(FileReceiver *const self)
{
    daFree(&self->files_);
    sFree(&self->directory_);
}

void frHandle(FileReceiver *const self, const Packet *const packet)
{
    if (packet->type == PacketTypeFileStart)
    {
        frStart(self, packet);
        return;
    }
    long index = frFind(self, &packet->sender);
    if (index < 0)
        return;
    switch (packet->type)
    {
    case PacketTypeFileChunk:
        frChunk(self, daGetAt(&self->files_, (size_t)index), packet);
        break;
    case PacketTypeFileEnd:
        frEnd(self, (size_t)index);
        break;
    case PacketTypeFileAbort:
        printf("*** Передача файла от %s прервана\n", sCStr(&packet->sender));
        daRemove(&self->files_, (size_t)index); // incomingFileFree удалит недокачанный файл
        break;
    default:
        break;
    }
}
