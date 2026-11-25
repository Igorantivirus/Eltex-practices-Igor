#!/bin/bash
# Проверка модели "Производитель-Потребители" (System V shm + семафор).
# Использование: ./test.sh [путь_к_программе]   (по умолчанию build/ProducerConsumer)

BIN="$(realpath "${1:-build/ProducerConsumer}")"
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
    timeout 10 "$@" >/dev/null 2>"$LOG/err"
    local code=$?
    [ "$code" -eq "$expected" ] && ok "$title (код $code: $(head -1 "$LOG/err"))" || fail "$title (код $code)"
}
# Ключ так же, как его считает ftok("/tmp", 'S')
read -r DEV INO < <(stat -c '%d %i' /tmp)
KEY=$(printf '0x%08x' $(( (0x53 << 24) | ((DEV & 0xff) << 16) | (INO & 0xffff) )))
ipc_left() { ipcs -m -s | awk -v k="$KEY" '$1 == k' | wc -l; }

echo "=== Некорректные аргументы"
expect_code "без аргументов" 1 "$BIN"
expect_code "две роли" 1 "$BIN" -p -c
expect_code "слишком маленькая память" 1 "$BIN" -p -m 4
expect_code "интервал 0" 1 "$BIN" -c -i 0
expect_code "неизвестный ключ" 1 "$BIN" -x
expect_code "лишний аргумент" 1 "$BIN" -p extra
expect_code "потребитель без производителя (ждёт 5 с)" 1 "$BIN" -c

echo; echo "=== Основной сценарий: 1 производитель, 3 потребителя"
"$BIN" -p -m 512 -i 100 >"$LOG/p" 2>&1 & P=$!
sleep 0.2
expect_code "второй производитель не запускается" 1 "$BIN" -p
"$BIN" -c -i 150 >"$LOG/c1" 2>&1 & C1=$!
"$BIN" -c -i 200 >"$LOG/c2" 2>&1 & C2=$!
"$BIN" -c -i 250 >"$LOG/c3" 2>&1 & C3=$!
wait $P $C1 $C2 $C3

TOTAL=$(grep -o "всего наборов: [0-9]*" "$LOG/p" | grep -o "[0-9]*$")
DONE=$(cat "$LOG"/c? | grep -c "min =")
UNIQUE=$(cat "$LOG"/c? | grep -o "набор #[0-9]*" | sort -u | wc -l)
[ -n "$TOTAL" ] && [ "$DONE" -eq "$TOTAL" ] && ok "обработано $DONE из $TOTAL наборов" || fail "обработано $DONE из $TOTAL"
[ "$UNIQUE" -eq "$DONE" ] && ok "каждый набор обработан ровно один раз" || fail "есть повторная обработка"
for c in c1 c2 c3; do
    grep -q "все наборы обработаны" "$LOG/$c" && ok "$c сам обнаружил окончание работы" || fail "$c завершился иначе"
    grep -q "min =" "$LOG/$c" && ok "$c обработал хотя бы один набор" || fail "$c ничего не обработал"
done
[ "$(ipc_left)" -eq 0 ] && ok "сегмент и семафор удалены" || fail "объекты IPC остались"

echo; echo "=== Производитель без потребителей прерывается Ctrl+C"
"$BIN" -p -m 256 -i 50 >"$LOG/p2" 2>&1 & P=$!
sleep 1
kill -INT $P; wait $P; CODE=$?
[ "$CODE" -eq 0 ] && ok "производитель корректно завершился по SIGINT" || fail "код $CODE"
[ "$(ipc_left)" -eq 0 ] && ok "после SIGINT объекты IPC удалены" || fail "объекты IPC остались"

echo; echo "=== Производитель удаляет IPC, пока потребитель работает"
"$BIN" -p -m 4096 -i 50 >"$LOG/p3" 2>&1 & P=$!
sleep 0.2
"$BIN" -c -i 2000 >"$LOG/c4" 2>&1 & C4=$!
sleep 0.5
kill -INT $P; wait $P
wait $C4; CODE=$?
grep -q "семафор удалён" "$LOG/c4" && ok "потребитель заметил удаление и завершился (код $CODE)" || fail "потребитель: $(tail -1 "$LOG/c4")"

echo; echo "=== Потребитель убит (kill -9) - остальные продолжают"
"$BIN" -p -m 512 -i 50 >"$LOG/p4" 2>&1 & P=$!
sleep 0.2
"$BIN" -c -i 100 >"$LOG/c5" 2>&1 & C5=$!
"$BIN" -c -i 100 >"$LOG/c6" 2>&1 & C6=$!
sleep 0.5
kill -9 $C5; wait $C5 2>/dev/null
timeout 20 bash -c "while kill -0 $P 2>/dev/null; do sleep 0.2; done"
kill -0 $P 2>/dev/null && fail "производитель завис" || ok "производитель дождался оставшегося потребителя"
[ "$(ipc_left)" -eq 0 ] && ok "объекты IPC удалены" || fail "объекты IPC остались"

echo; echo "===== Лог производителя (основной сценарий)"; cat "$LOG/p"
echo "===== Лог потребителя 1"; cat "$LOG/c1"
echo; echo "Итог: пройдено $PASSED, провалено $FAILED"
[ "$FAILED" -eq 0 ]
