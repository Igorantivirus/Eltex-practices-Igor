#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/kobject.h>
#include <linux/module.h>
#include <linux/printk.h>
#include <linux/string.h>
#include <linux/sysfs.h>

#include "Blacklist.h"
#include "KobjectAppdata.h"
#include "NetFilter.h"

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Igorantivirus");
MODULE_DESCRIPTION("Kernel модуль фильтрации исходящих IPv4-пакетов по чёрному списку через sysfs.");

// Константы

#define SYS_MODULE_NAME "ipfilter"
#define SYS_LIST_FILE "blacklist"
#define SYS_ADD_FILE "add"
#define SYS_DEL_FILE "del"
#define PERMISSIONS 0777

// Параметры модуля

static KobjectAppdata  kobjData;
static IpBlacklist     blacklist;
static NetFilterDriver nfDriver;

// Вспомогательная очистка входной строки от пробелов и переноса строки
static void copyTrimmedInput(char *const dst, const size_t dst_size, const char *const src, const size_t count)
{
    size_t start = 0;
    size_t len = 0;

    while (start < count && (src[start] == ' ' || src[start] == '\t' || src[start] == '\n' || src[start] == '\r'))
        ++start;

    len = count - start;
    if (len >= dst_size)
        len = dst_size - 1;

    memcpy(dst, src + start, len);
    dst[len] = '\0';

    while (len > 0 && (dst[len - 1] == ' ' || dst[len - 1] == '\t' || dst[len - 1] == '\n' || dst[len - 1] == '\r'))
        dst[--len] = '\0';
}

// Добавление IP в чёрный список
static ssize_t handleAddIp(const char *const str, const size_t count)
{
    __be32 ip = 0;
    int    err = 0;

    if (!blParseIp(str, &ip))
    {
        pr_alert("ipfilter: неверный формат IP-адреса: '%s'\n", str);
        return -EINVAL;
    }

    err = blAdd(&blacklist, ip);
    if (err == -EEXIST)
    {
        pr_info("ipfilter: адрес %pI4 уже находится в чёрном списке.\n", &ip);
        return count;
    }
    if (err < 0)
    {
        pr_alert("ipfilter: ошибка добавления адреса %pI4: %d\n", &ip, err);
        return err;
    }

    pr_info("ipfilter: адрес %pI4 добавлен в чёрный список.\n", &ip);
    return count;
}

// Удаление IP из чёрного списка
static ssize_t handleRemoveIp(const char *const str, const size_t count)
{
    __be32 ip = 0;
    int    err = 0;

    if (!blParseIp(str, &ip))
    {
        pr_alert("ipfilter: неверный формат IP-адреса: '%s'\n", str);
        return -EINVAL;
    }

    err = blRemove(&blacklist, ip);
    if (err == -ENOENT)
    {
        pr_info("ipfilter: адрес %pI4 не найден в чёрном списке.\n", &ip);
        return -ENOENT;
    }
    if (err < 0)
    {
        pr_alert("ipfilter: ошибка удаления адреса %pI4: %d\n", &ip, err);
        return err;
    }

    pr_info("ipfilter: адрес %pI4 удалён из чёрного списка.\n", &ip);
    return count;
}

// Вывод текущего чёрного списка (cat /sys/kernel/ipfilter/blacklist)
static ssize_t showBlacklist(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
    return blFormatList(&blacklist, buf);
}

// Универсальная запись в /sys/kernel/ipfilter/blacklist (+IP, -IP, clear, add IP, del IP)
static ssize_t storeBlacklist(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)
{
    char input[64];

    copyTrimmedInput(input, sizeof(input), buf, count);
    if (input[0] == '\0')
        return count;

    if (strcmp(input, "clear") == 0)
    {
        blClear(&blacklist);
        pr_info("ipfilter: чёрный список очищен.\n");
        return count;
    }

    if (input[0] == '+')
        return handleAddIp(input + 1, count);
    if (input[0] == '-')
        return handleRemoveIp(input + 1, count);
    if (strncmp(input, "add ", 4) == 0)
        return handleAddIp(input + 4, count);
    if (strncmp(input, "del ", 4) == 0)
        return handleRemoveIp(input + 4, count);

    return handleAddIp(input, count);
}

// Запись в /sys/kernel/ipfilter/add
static ssize_t storeAddIp(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)
{
    char input[64];

    copyTrimmedInput(input, sizeof(input), buf, count);
    if (input[0] == '\0')
        return count;

    return handleAddIp(input, count);
}

// Запись в /sys/kernel/ipfilter/del
static ssize_t storeDelIp(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)
{
    char input[64];

    copyTrimmedInput(input, sizeof(input), buf, count);
    if (input[0] == '\0')
        return count;

    if (strcmp(input, "clear") == 0)
    {
        blClear(&blacklist);
        pr_info("ipfilter: чёрный список очищен.\n");
        return count;
    }

    return handleRemoveIp(input, count);
}

// Инициализация
static int __init ipfilterInit(void)
{
    int error = 0;

    blInit(&blacklist);

    error = koInit(
        &kobjData,
        SYS_MODULE_NAME,
        SYS_LIST_FILE,
        SYS_ADD_FILE,
        SYS_DEL_FILE,
        PERMISSIONS,
        showBlacklist,
        storeBlacklist,
        storeAddIp,
        storeDelIp);
    if (error != 0)
    {
        pr_alert("ipfilter: не удалось создать интерфейс в /sys/kernel/%s, код: %d\n", SYS_MODULE_NAME, error);
        blFree(&blacklist);
        return error;
    }

    error = nfDriverInit(&nfDriver, &blacklist);
    if (error != 0)
    {
        pr_alert("ipfilter: не удалось зарегистрировать хук Netfilter, код: %d\n", error);
        koFree(&kobjData);
        blFree(&blacklist);
        return error;
    }

    pr_info("ipfilter: модуль загружен. Управление: /sys/kernel/%s/\n", SYS_MODULE_NAME);
    return 0;
}

// Деинициализация
static void __exit ipfilterExit(void)
{
    nfDriverFree(&nfDriver);
    koFree(&kobjData);
    blFree(&blacklist);
    pr_info("ipfilter: модуль выгружен.\n");
}

module_init(ipfilterInit);
module_exit(ipfilterExit);