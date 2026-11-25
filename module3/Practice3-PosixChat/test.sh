#!/bin/bash
# Автоматическая проверка p2p-чата: два экземпляра, ввод подаётся через FIFO.
# Использование: ./test.sh [путь_к_программе]   (по умолчанию build/PosixChat)
# Вручную: в двух терминалах запустить  build/PosixChat room

BIN="$(realpath "${1:-build/PosixChat}")"
[ -x "$BIN" ] || { echo "Нет исполняемого файла $BIN - сначала соберите проект"; exit 1; }
DIR="$(mktemp -d)"
trap 'exec 3>&- 4>&-; kill $(jobs -p) 2>/dev/null; rm -rf "$DIR"' EXIT
cd "$DIR" || exit 1
ROOM="chat_test_$$"

PASSED=0
FAILED=0
ok()       { echo "--> OK: $1"; PASSED=$((PASSED + 1)); }
fail()     { echo "--> FAIL: $1"; FAILED=$((FAILED + 1)); }
contains() { grep -qF -- "$2" "$1" && ok "$3" || fail "$3"; }
alive()    { kill -0 "$1" 2>/dev/null; }

start_pair() # запускает A (создатель) и B (подключившийся), ввод - через fd 3 и 4
{
    rm -f inA inB; mkfifo inA inB
    "$BIN" "$ROOM" >A.log 2>&1 <inA & PA=$!
    exec 3>inA
    sleep 0.3
    "$BIN" "$ROOM" >B.log 2>&1 <inB & PB=$!
    exec 4>inB
    sleep 0.3
}

echo "=== Некорректные аргументы"
"$BIN" >/dev/null 2>&1;            [ $? -eq 1 ] && ok "без аргументов -> код 1" || fail "без аргументов"
"$BIN" a b >/dev/null 2>&1;        [ $? -eq 1 ] && ok "два аргумента -> код 1" || fail "два аргумента"
"$BIN" "a/b" </dev/null >/dev/null 2>&1; [ $? -eq 1 ] && ok "имя со '/' -> код 1" || fail "имя со '/'"

echo; echo "=== Сценарий 1: обмен сообщениями, подключившийся выходит по /exit"
start_pair
contains A.log "очереди созданы" "A создал очереди"
contains B.log "подключение к существующим" "B подключился к существующим"
echo "привет от A" >&3; sleep 0.2
echo "привет от B, с запятой" >&4; sleep 0.2
echo "/exit" >&4; sleep 0.5
contains B.log "<< привет от A" "B получил сообщение A"
contains A.log "<< привет от B, с запятой" "A получил сообщение B"
contains A.log "Собеседник завершил работу" "A узнал о выходе B"
alive $PB && fail "B не завершился" || ok "B завершился"
alive $PA && fail "A не завершился" || ok "A завершился вслед за собеседником"
exec 3>&- 4>&-

echo; echo "=== Сценарий 2: создатель получает SIGINT"
start_pair
echo "сообщение" >&4; sleep 0.2
kill -INT $PA; sleep 0.5
contains A.log "очереди удалены" "A удалил очереди"
contains B.log "Собеседник завершил работу" "B получил уведомление о завершении A"
alive $PA && fail "A не завершился" || ok "A завершился по SIGINT"
alive $PB && fail "B не завершился" || ok "B завершился"
exec 3>&- 4>&-

echo; echo "=== Сценарий 3: подключившийся получает SIGINT, создатель выходит по Ctrl+D"
start_pair
kill -INT $PB; sleep 0.4
contains A.log "Собеседник завершил работу" "A получил уведомление о завершении B"
exec 3>&- 4>&-   # EOF на входе A = Ctrl+D
sleep 0.4
alive $PA && fail "A не завершился" || ok "A завершился"

echo; echo "=== Очереди удалены: новый запуск снова создаёт их"
"$BIN" "$ROOM" </dev/null >C.log 2>&1
contains C.log "очереди созданы" "после завершения создателя очередей не осталось"

echo; echo "===== Лог A (сценарий 3)"; cat A.log
echo; echo "Итог: пройдено $PASSED, провалено $FAILED"
[ "$FAILED" -eq 0 ]
