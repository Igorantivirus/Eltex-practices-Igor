#!/bin/bash
# Проверка сниффера на сгенерированном pcap-файле (живой захват требует root).
# Использование: ./test.sh [путь_к_программе]   (по умолчанию build/UdpSniffer)
# Живой захват вручную:  sudo build/UdpSniffer -f chat -o report.txt

BIN="$(realpath "${1:-build/UdpSniffer}")"
GEN="$(dirname "$(realpath "$0")")/tests/make_test_pcap.py"
[ -x "$BIN" ] || { echo "Нет исполняемого файла $BIN - сначала соберите проект"; exit 1; }
DIR="$(mktemp -d)"
trap 'rm -rf "$DIR"' EXIT
cd "$DIR" || exit 1
python3 "$GEN" test.pcap && python3 "$GEN" test_be.pcap big || { echo "Нужен python3"; exit 1; }

PASSED=0
FAILED=0
ok()       { echo "--> OK: $1"; PASSED=$((PASSED + 1)); }
fail()     { echo "--> FAIL: $1"; FAILED=$((FAILED + 1)); }
contains() { grep -qF -- "$2" "$1" && ok "$3" || fail "$3"; }
absent()   { grep -qF -- "$2" "$1" && fail "$3" || ok "$3"; }
matched()  { grep -o "подошло под фильтр: [0-9]*" "$1" | grep -o "[0-9]*$"; }
expect_matched() # expect_matched <фильтр> <ожидаемое число>
{
    "$BIN" -r test.pcap -f "$1" >"out_$1.txt" 2>&1
    local n; n=$(matched "out_$1.txt")
    [ "$n" = "$2" ] && ok "фильтр $1: $n сегмент(ов)" || fail "фильтр $1: $n вместо $2"
}
expect_code() { local t="$1" e="$2"; shift 2; "$@" </dev/null >/dev/null 2>&1; local c=$?; [ $c -eq $e ] && ok "$t (код $c)" || fail "$t (код $c)"; }

echo "=== Некорректные аргументы"
expect_code "неизвестный фильтр" 1 "$BIN" -f smtp -r test.pcap
expect_code "плохой порт в фильтре" 1 "$BIN" -f port:99999 -r test.pcap
expect_code "плохое число -c" 1 "$BIN" -c 0 -f all -r test.pcap
expect_code "нет файла" 1 "$BIN" -r /no/such.pcap -f all
expect_code "не pcap" 1 "$BIN" -r "$GEN" -f all
expect_code "неверный выбор в меню" 1 "$BIN" -r test.pcap

echo; echo "=== Фильтры (в файле 9 кадров, UDP среди них 6)"
expect_matched all 6
expect_matched chat 2
expect_matched dns 2
expect_matched port:9999 1
contains out_all.txt "кадров получено: 9, из них UDP: 6" "TCP, ARP и фрагмент не считаются UDP"

echo; echo "=== Содержимое отчёта"
contains out_chat.txt "02:00:00:00:00:0a -> ff:ff:ff:ff:ff:ff" "MAC-адреса"
contains out_chat.txt "192.168.1.10 -> 255.255.255.255" "IP-адреса"
contains out_chat.txt "порт 5000 -> порт 5000" "UDP-порты"
contains out_chat.txt "Время с начала захвата: 1.250000" "время от начала захвата"
contains out_chat.txt "Чат: TEXT|222|Bob|привет" "кадр с VLAN-тегом разобран"
contains out_dns.txt "DNS запрос id=0x1234: example.com" "имя из DNS-запроса"
contains out_dns.txt "DNS ответ" "DNS-ответ распознан"
contains out_all.txt '"hi"' "дополнение короткого кадра нулями не попало в данные"
absent   out_dns.txt "Чат:" "DNS-фильтр не пропускает чат"

echo; echo "=== Прочее"
"$BIN" -r test_be.pcap -f all >be.txt 2>&1
[ "$(matched be.txt)" = 6 ] && ok "pcap с обратным порядком байтов" || fail "big-endian pcap"
printf '2\n' | "$BIN" -r test.pcap >menu.txt 2>&1
contains menu.txt "Фильтр: DNS" "выбор фильтра из меню"
printf '3\n9999\n' | "$BIN" -r test.pcap >menu2.txt 2>&1
contains menu2.txt "Фильтр: UDP-порт 9999" "меню: произвольный порт"
"$BIN" -r test.pcap -f all -c 2 >limit.txt 2>&1
[ "$(matched limit.txt)" = 2 ] && ok "ограничение -c 2" || fail "ограничение -c"
"$BIN" -r test.pcap -f chat -o report.txt >/dev/null 2>&1
contains report.txt "Сегмент 2 (кадр №6)" "отчёт сохранён в файл"
if [ "$(id -u)" -ne 0 ]; then
    "$BIN" -f all -t 1 >live.txt 2>&1
    contains live.txt "Нужны права root" "живой захват без прав - понятное сообщение"
fi

echo; echo "===== Отчёт (фильтр chat)"; cat out_chat.txt
echo; echo "Итог: пройдено $PASSED, провалено $FAILED"
[ "$FAILED" -eq 0 ]
