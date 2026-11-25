#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#include <numbers/IpcNames.h>
#include <numbers/Producer.h>
#include <utils/DynamicArray.h>
#include <utils/StopSignal.h>

// private:

#define RANDOM_MIN -1000
#define RANDOM_MAX 1000

static void sleepMs(const unsigned ms)
{
    struct timespec ts = {.tv_sec = ms / 1000, .tv_nsec = (long)(ms % 1000) * 1000000L};
    nanosleep(&ts, NULL); // прерывается сигналом - это и нужно
}

static void generateNumbers(DynamicArray *const out, const size_t count)
{
    daClear(out);
    for (size_t i = 0; i < count; ++i)
    {
        int32_t value = RANDOM_MIN + rand() % (RANDOM_MAX - RANDOM_MIN + 1);
        daPushBack(out, &value);
    }
}

// Добавляет один набор. false - место закончилось или семафор пропал.
static bool prAppendOne(Producer *const self, DynamicArray *const numbers)
{
    if (!semLock(&self->semaphore_))
        return false;

    size_t fits = blMaxFittingCount(&self->list_);
    size_t count = (size_t)(1 + rand() % self->config.maxCount);
    if (count > fits)
        count = fits; // остаток памяти добиваем укороченным набором
    if (count > 0)
    {
        generateNumbers(numbers, count);
        blAppend(&self->list_, numbers);
    }
    uint32_t number = blBlocksTotal(&self->list_);
    semUnlock(&self->semaphore_);

    if (count == 0)
        return false;
    printf("Производитель: набор #%u, чисел: %zu\n", number, count);
    return true;
}

// public:

Producer prInit(const ProducerConfig config)
{
    Producer res;
    res.config = config;
    res.memory_ = shmInit();
    res.semaphore_ = semInit();
    res.list_ = blInit(NULL, 0);
    return res;
}

bool prStart(Producer *const self)
{
    // Семафор создаётся ЗАНЯТЫМ (значение 0): пока память не размечена,
    // потребители, успевшие подключиться, будут ждать в semLock
    if (!semCreate(&self->semaphore_, IPC_SEM_NAME, 0))
    {
        if (errno == EEXIST)
            fprintf(stderr, "Производитель уже запущен (или остались объекты IPC от прошлого запуска:\n"
                            "  rm /dev/shm/sem.%s /dev/shm/%s)\n",
                    &IPC_SEM_NAME[1], &IPC_SHM_NAME[1]);
        else
            perror("sem_open");
        return false;
    }
    if (!shmCreate(&self->memory_, IPC_SHM_NAME, self->config.memorySize))
    {
        perror("shm_open/ftruncate/mmap");
        shmRemove(&self->memory_);
        semRemove(&self->semaphore_);
        return false;
    }
    self->list_ = blInit(shmBase(&self->memory_), shmSize(&self->memory_));
    blFormat(&self->list_);
    semUnlock(&self->semaphore_); // 0 -> 1: память готова

    srand((unsigned)time(NULL) ^ (unsigned)getpid());
    printf("Производитель: сегмент %zu байт создан (pid %d)\n", self->config.memorySize, (int)getpid());
    return true;
}

void prGenerate(Producer *const self)
{
    DynamicArray numbers = daInitType(int32_t, NULL);
    while (!ssIsRequested() && prAppendOne(self, &numbers))
        sleepMs(self->config.intervalMs);
    daFree(&numbers);

    if (semLock(&self->semaphore_))
    {
        blSetGenerationDone(&self->list_);
        semUnlock(&self->semaphore_);
    }
    printf("Производитель: генерация завершена, всего наборов: %u\n", blBlocksTotal(&self->list_));
}

void prWaitProcessed(Producer *const self)
{
    bool reported = false;
    while (!ssIsRequested())
    {
        if (!semLock(&self->semaphore_))
            return;
        // Обработка завершена, когда все наборы помечены И потребители сами
        // увидели это и вычеркнули себя из таблицы
        bool done = blIsAllProcessed(&self->list_) && blAliveConsumers(&self->list_) == 0;
        semUnlock(&self->semaphore_);

        if (done)
        {
            printf("Производитель: все наборы обработаны, потребители отключились\n");
            return;
        }
        if (!reported)
            printf("Производитель: обработка ещё не завершена, засыпаю и проверяю снова...\n");
        reported = true;
        sleepMs(self->config.intervalMs);
    }
}

void prStop(Producer *const self)
{
    if (ssIsRequested())
        printf("Производитель: получен сигнал, завершение\n");
    // В отличие от System V, после unlink семафор и память продолжают работать у тех,
    // кто их уже открыл, поэтому потребителей предупреждаем флагом в самой памяти
    if (semLock(&self->semaphore_))
    {
        blSetProducerExited(&self->list_);
        semUnlock(&self->semaphore_);
    }
    shmRemove(&self->memory_);
    semRemove(&self->semaphore_);
    printf("Производитель: разделяемая память и семафор удалены\n");
}
