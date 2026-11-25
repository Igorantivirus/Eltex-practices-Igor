#!/bin/bash
# Демонстрация/тестирование модели "Издатель-Брокер-Подписчик".
# Использование: ./test.sh [путь_к_программе]   (по умолчанию build/PubSubBroker)

BIN="$(realpath "${1:-build/PubSubBroker}")"
[ -x "$BIN" ] || { echo "Нет исполняемого файла $BIN - сначала соберите проект"; exit 1; }
LOG="$(mktemp -d)"
trap 'kill $(jobs -p) 2>/dev/null; rm -rf "$LOG"' EXIT

PASSED=0
FAILED=0
ok()   { echo "--> OK: $1"; PASSED=$((PASSED + 1)); }
fail() { echo "--> FAIL: $1"; FAILED=$((FAILED + 1)); }
expect_code() # expect_code <описание> <код> <команда...>
{
    local title="$1" expected="$2"; shift 2
    "$@" >/dev/null 2>"$LOG/err"
    local code=$?
    [ "$code" -eq "$expected" ] && ok "$title (код $code: $(head -1 "$LOG/err"))" || fail "$title (код $code)"
}
# Ключ очереди так же, как его считает ftok("/tmp", 'B')
read -r DEV INO < <(stat -c '%d %i' /tmp)
KEY=$(printf '0x%08x' $(( (0x42 << 24) | ((DEV & 0xff) << 16) | (INO & 0xffff) )))
queue_id() { ipcs -q | awk -v k="$KEY" '$1 == k {print $2}'; }
contains() { grep -qF -- "$2" "$1" && ok "$3" || fail "$3"; }

echo "=== Некорректные аргументы"
expect_code "без аргументов" 1 "$BIN"
expect_code "две роли" 1 "$BIN" -b -s news
expect_code "подписчик без тем" 1 "$BIN" -s
expect_code "-p без темы" 1 "$BIN" -p
expect_code "тема с запятой" 1 "$BIN" -s "a,b"
expect_code "неизвестный ключ" 1 "$BIN" -x
expect_code "плохой интервал" 1 "$BIN" -p news -a abc
expect_code "подписчик без брокера" 1 "$BIN" -s news
expect_code "издатель без брокера" 1 "$BIN" -p news

echo; echo "=== Основной сценарий"
"$BIN" -b -t 3 >"$LOG/broker" 2>&1 & BROKER=$!
sleep 0.5
expect_code "второй брокер не запускается" 1 "$BIN" -b

"$BIN" -s news sport >"$LOG/s1" 2>&1 & S1=$!
"$BIN" -s sport      >"$LOG/s2" 2>&1 & S2=$!
"$BIN" -s weather    >"$LOG/s3" 2>&1 & S3=$!
sleep 0.3
"$BIN" -p news -a 300 >"$LOG/p1" 2>&1 & P1=$!
printf 'гол!\nсчёт 2,1\n' | "$BIN" -p sport >"$LOG/p2" 2>&1
sleep 1

contains "$LOG/s1" "[news]"            "подписчик 1 получил news"
contains "$LOG/s1" "[sport]"           "подписчик 1 получил sport"
contains "$LOG/s2" "счёт 2,1"          "подписчик 2 получил sport (payload с запятой)"
grep -q "\[news\]" "$LOG/s2" && fail "подписчик 2 получил чужую тему" || ok "подписчик 2 не получил news"
grep -q "от" "$LOG/s3" && fail "подписчик 3 получил лишнее" || ok "подписчик 3 (weather) ничего не получил"

echo; echo "=== Подписчик убит без отписки (kill -9)"
kill -9 $S3; wait $S3 2>/dev/null
"$BIN" -s weather >"$LOG/s4" 2>&1 & S4=$!
sleep 0.3
echo "солнечно" | "$BIN" -p weather >/dev/null 2>&1
sleep 0.3
contains "$LOG/broker" "больше не существует" "брокер удалил подписки мёртвого процесса"
contains "$LOG/s4" "солнечно"              "новый подписчик weather получил сообщение"

echo; echo "=== Завершение брокера (SIGINT)"
kill -INT $BROKER
wait $BROKER; BCODE=$?
sleep 0.3
[ "$BCODE" -eq 0 ] && ok "брокер завершился с кодом 0" || fail "код брокера $BCODE"
for p in $S1 $S2 $S4 $P1; do
    kill -0 $p 2>/dev/null && fail "процесс $p не завершился" || ok "процесс $p завершился"
done
contains "$LOG/broker" "очередь освобождена" "все отписались до таймаута"
contains "$LOG/s1" "сигнал завершения" "подписчик получил SIGINT"
[ -n "$(queue_id)" ] && fail "очередь осталась" || ok "очередь удалена"

echo; echo "=== Очередь удалена извне (ipcrm)"
"$BIN" -b >"$LOG/broker2" 2>&1 & BROKER=$!
sleep 0.3
"$BIN" -s news >"$LOG/s5" 2>&1 & S5=$!
sleep 0.3
ipcrm -q "$(queue_id)"
sleep 0.3
kill -0 $S5 2>/dev/null && fail "подписчик не заметил удаление очереди" || ok "подписчик завершился: $(tail -1 "$LOG/s5")"
kill -0 $BROKER 2>/dev/null && fail "брокер не заметил удаление очереди" || ok "брокер завершился"

echo; echo "===== Лог брокера (основной сценарий)"; cat "$LOG/broker"
echo; echo "Итог: пройдено $PASSED, провалено $FAILED"
[ "$FAILED" -eq 0 ]
