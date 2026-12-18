#include <linux/module.h>    // included for all kernel modules
#include <linux/kernel.h>    // included for KERN_INFO
#include <linux/init.h>      // included for __init and __exit macros

MODULE_LICENSE("EWHISM");
MODULE_AUTHOR("Igorantivirus");
MODULE_DESCRIPTION("Kernel module to print \"Hello, World!\" to logs. Testing cyrilic symbols.");

static int __init hello_init(void)
{
    printk(KERN_INFO "Hello world! - Привет, Мир!\n");
    return 0;    // Non-zero return means that the module couldn't be 
}

static void __exit hello_cleanup(void)
{
    printk(KERN_INFO "Goodby, World! - Пока, Мир!\n");
}

module_init(hello_init);
module_exit(hello_cleanup);
