#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/proc_fs.h>
#include <linux/sched.h>
#include <linux/slab.h>
#include <linux/uaccess.h>

#include "String.h"

// Модуль
MODULE_LICENSE("EWHISM");
MODULE_AUTHOR("Igorantivirus");
#define PROC_NAME "procmod"
//

static String message;
static int    countToSend;

// Чтение и запросы

static ssize_t read_proc(struct file *filp, char *buf, size_t count, loff_t *offp)
{
    if (count > countToSend)
        count = countToSend;
    countToSend = countToSend - count;
    if (!sCopyToUser(&message, buf, count))
        return -EFAULT;
    return count;
}

static ssize_t write_proc(struct file *filp, const char *buf, size_t count, loff_t *offp)
{
    if (!sCopyFromUser(&message, buf, count))
        return -EFAULT;
    countToSend = message.size;
    return count;
}

static const struct proc_ops proc_fops = {
    .proc_read = read_proc,
    .proc_write = write_proc,
};

// Выделение и очистка памятии //

static void create_new_proc_entry(void)
{
    proc_create(PROC_NAME, 0, NULL, &proc_fops);
    message = sInit();
    countToSend = 0;
}
static void remove_new_proc_entry(void)
{
    remove_proc_entry(PROC_NAME, NULL);
    sFree(&message);
}

// Функции инициализации и очистки модуля //

static int proc_init(void)
{
    create_new_proc_entry();
    return 0;
}

static void proc_cleanup(void)
{
    remove_new_proc_entry();
}

module_init(proc_init);
module_exit(proc_cleanup);