#!/bin/bash
# Проверка UDP-чата: три клиента на одной машине, ввод подаётся через FIFO.
# Использование: ./test.sh [путь_к_программе] [широковещательный_адрес]
# Вручную: в нескольких терминалах  build/UdpChat -n Имя

BIN="$(realpath "${1:-build/UdpChat}")"
BCAST="${2:-255.255.255.255}"
[ -x "$BIN" ] || { echo "Нет исполняемого файла $BIN - сначала соберите проект"; exit 1; }
DIR="$(mktemp -d)"
trap 'exec 3>&- 4>&- 5>&-; kill $(jobs -p) 2>/dev/null; rm -rf "$DIR"' EXIT
cd "$DIR" || exit 1
PORT=$((20000 + RANDOM % 20000))

PASSED=0
FAILED=0
ok()       { echo "--> OK: $1"; PASSED=$((PASSED + 1)); }
fail()     { echo "--> FAIL: $1"; FAILED=$((FAILED + 1)); }
contains() { grep -qF -- "$2" "$1" && ok "$3" || fail "$3"; }
absent()   { grep -qF -- "$2" "$1" && fail "$3" || ok "$3"; }
expect_code() { local t="$1" e="$2"; shift 2; "$@" </dev/null >/dev/null 2>&1; local c=$?; [ $c -eq $e ] && ok "$t (код $c)" || fail "$t (код $c)"; }

echo "=== Некорректные аргументы"
expect_code "без ника" 1 "$BIN"
expect_code "ник с '|'" 1 "$BIN" -n "a|b" -p $PORT
expect_code "плохой порт" 1 "$BIN" -n A -p 70000
expect_code "плохой адрес" 1 "$BIN" -n A -p $PORT -b 300.1.1.1
expect_code "неизвестный ключ" 1 "$BIN" -x

echo; echo "=== Три клиента (порт $PORT, адрес $BCAST)"
mkfifo inA inB inC
"$BIN" -n Alice -p $PORT -b "$BCAST" >A.log 2>&1 <inA & PA=$!; exec 3>inA; sleep 0.3
"$BIN" -n Bob   -p $PORT -b "$BCAST" >B.log 2>&1 <inB & PB=$!; exec 4>inB; sleep 0.3
"$BIN" -n Carol -p $PORT -b "$BCAST" >C.log 2>&1 <inC & PC=$!; exec 5>inC; sleep 0.3

contains A.log "участник: Bob"   "Alice увидела подключение Bob"
contains A.log "участник: Carol" "Alice увидела подключение Carol"
contains B.log "участник: Carol" "Bob увидел подключение Carol"

echo "привет всем | с разделителем" >&3; sleep 0.3
echo "я Bob" >&4; sleep 0.3
contains B.log "[Alice] привет всем | с разделителем" "Bob получил сообщение Alice"
contains C.log "[Alice] привет всем | с разделителем" "Carol получила сообщение Alice"
contains A.log "[Bob] я Bob" "Alice получила сообщение Bob"
absent   A.log "[Alice]" "Alice не видит собственные сообщения"

echo "/exit" >&4; sleep 0.3
contains A.log "Bob больше не в сети" "Alice узнала о выходе Bob"
contains C.log "Bob больше не в сети" "Carol узнала о выходе Bob"
kill -0 $PB 2>/dev/null && fail "Bob не завершился" || ok "Bob завершился по /exit"

kill -INT $PC; sleep 0.3
contains A.log "Carol больше не в сети" "Alice узнала о выходе Carol (Ctrl+C)"
kill -0 $PC 2>/dev/null && fail "Carol не завершилась" || ok "Carol завершилась по SIGINT"

echo "чужая датаграмма" > /dev/udp/127.0.0.1/$PORT 2>/dev/null; sleep 0.2
absent A.log "чужая датаграмма" "посторонние датаграммы игнорируются"

exec 3>&-; sleep 0.3   # Ctrl+D у Alice
kill -0 $PA 2>/dev/null && fail "Alice не завершилась" || ok "Alice завершилась по Ctrl+D"

echo; echo "===== Лог Alice"; cat A.log
echo; echo "Итог: пройдено $PASSED, провалено $FAILED"
[ "$FAILED" -eq 0 ]
