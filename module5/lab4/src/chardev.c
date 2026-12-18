#include <linux/cdev.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/irq.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/poll.h>

#include "String.h"

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Igorantivirus");
MODULE_DESCRIPTION("Обменивание данных через chardev");

#define SUCCESS 0
#define DEVICE_NAME "chardev"

typedef enum
{
    CharDevStateUnused = 0,
    CharDevStateUsed = 1,
} CharDevState;

static ssize_t deviceRead(struct file *, char __user *, size_t, loff_t *);
static ssize_t deviceWrite(struct file *, const char __user *, size_t, loff_t *);
static int     deviceOpen(struct inode *, struct file *);
static int     deviceRelease(struct inode *, struct file *);

static int major;

static atomic_t               already_open = ATOMIC_INIT(CharDevStateUnused); // Флаг использоания девайса
static String                 message;                                        // Сообщение для передачи
static struct class          *cls;                                            // class
static struct file_operations chardev_fops;                                   // Функции модуля

// Старт
static int deviceOpen(struct inode *inode, struct file *file)
{
    if (atomic_cmpxchg(&already_open, CharDevStateUnused, CharDevStateUsed) != CharDevStateUnused)
    {
        pr_alert("Устройство уже открыто.\n");
        return -EBUSY;
    }
    if (!try_module_get(THIS_MODULE))
    {
        pr_alert("Ошибка загрузки модуля.\n");
        atomic_set(&already_open, CharDevStateUnused);
        return -EFAULT;
    }
    pr_alert("Устройство открыто.\n");
    return SUCCESS;
}
// Завершение
static int deviceRelease(struct inode *inode, struct file *file)
{
    atomic_set(&already_open, CharDevStateUnused);
    module_put(THIS_MODULE);
    return SUCCESS;
}
// Чтение
static ssize_t deviceRead(struct file *filp, char __user *buffer, size_t length, loff_t *offset)
{
    if (!offset)
        return -EINVAL;
    if (*offset < 0 || *offset >= message.size)
        return 0; // EOF

    size_t  available = (size_t)message.size - (size_t)*offset;
    ssize_t bytes_to_read = min(length, available);

    if (!sCopyToUser(&message, buffer, bytes_to_read, *offset))
    {
        pr_debug("Не удалось скопировать в user space.\n");
        return -EFAULT;
    }
    *offset += bytes_to_read;
    return bytes_to_read;
}
// Запись
static ssize_t deviceWrite(struct file *filp, const char __user *buff, size_t len, loff_t *off)
{
    if (!off)
    {
        pr_alert("Сломанный offset point.\n");
        return -EINVAL;
    }
    if (*off < 0)
        return -EINVAL;
    if (*off == 0)
        sClear(&message);
    if (!sCopyFromUser(&message, buff, len, *off))
    {
        pr_debug("Не удалось скопировать из user space.\n");
        return -EFAULT;
    }
    *off += len;
    return len;
}
// Установка прав 0777
static char *chardevDevnode(const struct device *dev, umode_t *mode)
{
    if (mode)
        *mode = 0777;
    return NULL;
}
// Инициализация
static int __init chardevInit(void)
{
    chardev_fops.owner = THIS_MODULE;
    chardev_fops.read = deviceRead;
    chardev_fops.write = deviceWrite;
    chardev_fops.open = deviceOpen;
    chardev_fops.release = deviceRelease;
    chardev_fops.llseek = default_llseek;

    major = register_chrdev(0, DEVICE_NAME, &chardev_fops);
    if (major < 0)
    {
        pr_alert("Создание chardev упало с кодом: %d\n", major);
        return major;
    }
    pr_info("Зарегистрировано chardev с major числом %d.\n", major);
    cls = class_create(DEVICE_NAME);
    if (IS_ERR(cls))
    {
        unregister_chrdev(major, DEVICE_NAME);
        pr_alert("Не удалось создать класс.\n");
        return PTR_ERR(cls);
    }
    cls->devnode = chardevDevnode;
    device_create(cls, NULL, MKDEV(major, 0), NULL, DEVICE_NAME);
    message = sInit();
    pr_info("Устройство создано в /dev/%s\n", DEVICE_NAME);
    return SUCCESS;
}
// Деинициализация
static void __exit chardevExit(void)
{
    device_destroy(cls, MKDEV(major, 0));  // Унеччтожить >=]
    class_destroy(cls);                    // Почистить
    sFree(&message);                       // Почистить
    unregister_chrdev(major, DEVICE_NAME); // Удалить
}

module_init(chardevInit);
module_exit(chardevExit);