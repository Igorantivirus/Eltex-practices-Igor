#include <linux/fs.h>
#include <linux/init.h>
#include <linux/kobject.h>
#include <linux/kstrtox.h>
#include <linux/module.h>
#include <linux/printk.h>
#include <linux/string.h>
#include <linux/sysfs.h>
#include <linux/vt_kern.h>

#include <linux/console_struct.h>

#include "Driver.h"
#include "KobjectAppdata.h"
#include "Timer.h"

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Igorantivirus");
MODULE_DESCRIPTION("Kernel модуль для управления светодиодами на клавиатуре.");

// Константы

#define SYS_MODULE_NAME "sysled"
#define SYS_FILE_NAME "led"
#define PERMISSIONS 0777

#define BLINK_DELAY HZ / 5

// Параметры модуля

typedef struct
{
    int  mask;
    int  status;
    bool isOn;
} ModuleData;

static KobjectAppdata kobjData;
static ModuleData     moduleData = {.mask = 0xFF, .isOn = false};
static Timer          timer;
static Driver         driver;

// Редактирование маски для интерпретации led как побитового суммирования
static void editMask(void)
{
    int bit1 = (moduleData.mask >> 1) & 1;
    int bit2 = (moduleData.mask >> 2) & 1;
    moduleData.mask &= ~0x6;
    moduleData.mask |= (bit1 << 2) | (bit2 << 1);
}
// Запуск таймера мигания
static void timerFunction(struct timer_list *ptr)
{
    if (moduleData.status == moduleData.mask)
        moduleData.status = RESTORE_LEDS;
    else
        moduleData.status = moduleData.mask;
    driverSetLeds(&driver, moduleData.status);
    timerStart(&timer, BLINK_DELAY);

}
// Отобразить текущее состояние модуля
static ssize_t showSysValue(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
    if (!moduleData.isOn)
        return sprintf(buf, "OFF\n");
    else
        return sprintf(buf, "%d\n", moduleData.mask);
}
// Прочитать значение настройки модуля
static ssize_t readSysValue(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)
{
    if (kstrtoint(buf, 10, &moduleData.mask) != 0 || moduleData.mask < 0 || moduleData.mask > 7)
    {
        pr_debug("Invalid input: %s. Expected an integer or 'OFF'.\n", buf);
        moduleData.isOn = false;
        timerStop(&timer);
        driverRestoreLeds(&driver);
        return count;
    }
    editMask();
    moduleData.isOn = true;
    moduleData.status = moduleData.mask;
    driverReloadLeds(&driver);
    driverSetLeds(&driver, moduleData.status);
    timerStart(&timer, BLINK_DELAY);
    return count;
}

// Инициализация
static int __init sys_init(void)
{
    int error = 0;
    if ((error = koInit(&kobjData, SYS_MODULE_NAME, SYS_FILE_NAME, PERMISSIONS, showSysValue, readSysValue)) != 0)
    {
        pr_debug("failed to create the foo file in /sys/kernel/%s Error code: %d\n", SYS_MODULE_NAME, error);
        return -ENOMEM;
    }
    if (!vc_cons[fg_console].d)
    {
        pr_debug("No active console found. Module cannot function without an active console.\n");
        koFree(&kobjData);
        return -ENODEV;
    }
    driverInit(&driver);
    timerInit(&timer, timerFunction);
    pr_debug("Module initialized successfully \n");
    return 0;
}
// Деинициализация
static void __exit sys_exit(void)
{
    pr_debug("Module un initialized successfully \n");
    koFree(&kobjData);
    driverRestoreLeds(&driver);
    timerStop(&timer);
}

module_init(sys_init);
module_exit(sys_exit);