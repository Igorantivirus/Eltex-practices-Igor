#pragma once

#include <stddef.h>
#include <stdint.h>

#include <netinet/in.h>

// Контрольная сумма Интернета (RFC 1071): дополнение до единицы суммы 16-битных слов.
// Для UDP считается по псевдозаголовку (IP-адреса, протокол, длина) + UDP-заголовок + данные.
uint16_t inetUdpChecksum(const struct in_addr source, const struct in_addr destination, const void *const udpSegment, const size_t length);
