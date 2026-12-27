#include <linux/module.h>
#include <linux/netlink.h>
#include <linux/skbuff.h>
#include <net/net_namespace.h>
#include <net/sock.h>

#include "String.h"

#define NETLINK_USER 31
#define USER_NL_MSG 0x10 // тип нашего сообщения в заголовке Netlink (>= NLMSG_MIN_TYPE)

struct sock *nl_sk = NULL;
String       message;

typedef enum
{
    MessageTypeSending = 'w', // Отправка текста
    MessageTypeRequest = 'r', // Запрос текста
    MessageTypeNotific = 'n', // Уведомление
    MessageTypeErrorms = 'e', // Ошибка
} MessageType;

// Утилитарные функции

static struct sk_buff *makeMessage(MessageType type, const char *const message, const size_t sizeNullable)
{
    if (!message && sizeNullable == 0)
    {
        printk(KERN_ERR "Пустое сообщение\n");
        return NULL;
    }
    const size_t    size = sizeNullable == 0 ? strlen(message) : sizeNullable;
    struct sk_buff *result = nlmsg_new(size + 2, GFP_ATOMIC);
    if (!result)
    {
        printk(KERN_ERR "Ошибка выделения памяти под ответ\n");
        return NULL;
    }
    NETLINK_CB(result).dst_group = 0;
    struct nlmsghdr *nlh = nlmsg_put(result, 0, 0, USER_NL_MSG, size + 2, 0);
    if (!nlh)
    {
        printk(KERN_ERR "Ошибка создания заголовка\n");
        nlmsg_free(result);
        return NULL;
    }
    char *payload = nlmsg_data(nlh);
    payload[0] = (char)type;
    payload[1] = '|';
    memcpy(payload + 2, message, size);
    return result;
}

static bool sendMessage(MessageType type, const char *const message, const size_t sizeNullable, u32 pid)
{
    struct sk_buff *sk = makeMessage(type, message, sizeNullable);
    if (!sk)
    {
        printk(KERN_ERR "Ошибка создания заголовка отправки\n");
        return false;
    }
    int res = nlmsg_unicast(nl_sk, sk, pid);
    if (res < 0)
    {
        printk(KERN_ERR "Ошибка отправки сообщения: %d\n", res);
        return false;
    }
    return true;
}

static bool isValidMessage(const char *const msg, const size_t size)
{
    return msg && size > 2 && (msg[0] == MessageTypeNotific || msg[0] == MessageTypeSending || msg[0] == MessageTypeRequest) && msg[1] == '|';
}

// Функции ядра

static void hello_nl_recv_msg(struct sk_buff *skb)
{
    if (skb->len < sizeof(struct nlmsghdr))
    {
        printk(KERN_WARNING "Сообщение короче заголовка Netlink\n");
        return;
    }
    struct nlmsghdr *nlh = nlmsg_hdr(skb);
    if (!NLMSG_OK(nlh, skb->len))
    {
        printk(KERN_WARNING "Некорректный заголовок Netlink\n");
        return;
    }

    const u32   payload_len = nlh->nlmsg_len - NLMSG_HDRLEN;
    const char *payload = nlmsg_data(nlh);
    const u32   pid = nlh->nlmsg_pid;

    if (!isValidMessage(payload, payload_len))
    {
        (void)sendMessage(MessageTypeErrorms, "Неверный формат сообщения", 0, pid);
        return;
    }

    const char symbol = payload[0];
    if (symbol == MessageTypeSending)
        sCopyFrom(&message, payload + 2, payload_len - 2);
    else if (symbol == MessageTypeRequest)
    {
        if (message.size == 0)
            (void)sendMessage(MessageTypeErrorms, "Буфер пуст", 0, pid);
        else
            (void)sendMessage(MessageTypeSending, message.data, message.size, pid);
    }
}

static struct netlink_kernel_cfg cfg = {
    .groups = 0,
    .input = hello_nl_recv_msg};

static int __init hello_init(void)
{
    printk(KERN_INFO "Вход: %s\n", __FUNCTION__);
    nl_sk = netlink_kernel_create(&init_net, NETLINK_USER, &cfg);
    if (!nl_sk)
    {
        printk(KERN_ALERT "Ошибка создания сокета.\n");
        return -ENOMEM;
    }
    message = sInit();
    return 0;
}

static void __exit hello_exit(void)
{
    printk(KERN_INFO "exiting hello module\n");
    if (nl_sk)
        netlink_kernel_release(nl_sk);
    sFree(&message);
}

module_init(hello_init);
module_exit(hello_exit);

MODULE_LICENSE("GPL");