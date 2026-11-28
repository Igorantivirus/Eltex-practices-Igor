#!/bin/bash
# Проверка TCP-чата: сервер + три клиента, ввод клиентов подаётся через FIFO.
# Использование: ./test.sh [папка_с_программами]   (по умолчанию build)
# Вручную:  build/ChatServer   и в других терминалах   build/ChatClient -n Имя

BINDIR="$(realpath "${1:-build}")"
SERVER="$BINDIR/ChatServer"; CLIENT="$BINDIR/ChatClient"
[ -x "$SERVER" ] && [ -x "$CLIENT" ] || { echo "Нет программ в $BINDIR - сначала соберите проект"; exit 1; }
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
alive()    { kill -0 "$1" 2>/dev/null; }
expect_code() { local t="$1" e="$2"; shift 2; timeout 5 "$@" </dev/null >/dev/null 2>&1; local c=$?; [ $c -eq $e ] && ok "$t (код $c)" || fail "$t (код $c)"; }

echo "=== Некорректные аргументы"
expect_code "клиент без ника" 1 "$CLIENT"
expect_code "клиент: плохой порт" 1 "$CLIENT" -n A -p 0
expect_code "клиент: нет папки загрузок" 1 "$CLIENT" -n A -d /no/such/dir
expect_code "клиент: сервер не запущен" 1 "$CLIENT" -n A -p $PORT
expect_code "сервер: плохой порт" 1 "$SERVER" -p abc

echo; echo "=== Сервер и три клиента (порт $PORT)"
"$SERVER" -p $PORT >server.log 2>&1 & PS=$!
sleep 0.3
mkdir dA dB dC
mkfifo inA inB inC
"$CLIENT" -n Alice -p $PORT -d dA >A.log 2>&1 <inA & PA=$!; exec 3>inA; sleep 0.2
"$CLIENT" -n Bob   -p $PORT -d dB >B.log 2>&1 <inB & PB=$!; exec 4>inB; sleep 0.2
"$CLIENT" -n Carol -p $PORT -d dC >C.log 2>&1 <inC & PC=$!; exec 5>inC; sleep 0.3

contains A.log "Bob теперь в чате" "Alice видит подключение Bob"
contains C.log "В чате: Alice, Bob" "Carol получила список участников"
# stdin держим открытым секунду, иначе клиент выйдет по EOF раньше ответа сервера
(sleep 1 | "$CLIENT" -n Bob -p $PORT >dup.log 2>&1)
contains dup.log "уже занят" "повторный ник отклоняется"

echo "привет всем" >&3; sleep 0.3
contains B.log "[Alice] привет всем" "Bob получил сообщение Alice"
contains C.log "[Alice] привет всем" "Carol получила сообщение Alice"
absent   A.log "[Alice]" "Alice не получает собственное сообщение"

echo; echo "=== Передача файлов"
head -c 3000000 /dev/urandom > big.bin
printf 'маленький\nтекстовый файл\n' > "small file.txt"
echo "/file $DIR/big.bin" >&3
echo "/file $DIR/small file.txt" >&4
sleep 2
cmp -s big.bin dB/Alice_big.bin && ok "Bob получил big.bin (3 МБ) без искажений" || fail "big.bin у Bob"
cmp -s big.bin dC/Alice_big.bin && ok "Carol получила big.bin без искажений" || fail "big.bin у Carol"
cmp -s "small file.txt" "dA/Bob_small file.txt" && ok "Alice получила файл Bob (имя с пробелом)" || fail "small file у Alice"
[ ! -e dA/Alice_big.bin ] && ok "отправитель не получает свой файл обратно" || fail "Alice получила свой файл"
echo "/file /no/such/file" >&5; sleep 0.2
contains C.log "Не удалось открыть" "несуществующий файл - сообщение об ошибке"
alive $PC && ok "клиент продолжает работу после ошибки" || fail "Carol упала"

echo; echo "=== Отключения"
echo "/exit" >&4; sleep 0.3
contains A.log "Bob больше не в чате" "Alice узнала о выходе Bob (/exit)"
alive $PB && fail "Bob не завершился" || ok "Bob завершился"
kill -INT $PC; sleep 0.3
contains A.log "Carol больше не в чате" "Alice узнала о выходе Carol (Ctrl+C)"
alive $PC && fail "Carol не завершилась" || ok "Carol завершилась"
printf '\x99garbage' > /dev/tcp/127.0.0.1/$PORT 2>/dev/null; sleep 0.2
alive $PS && ok "сервер пережил мусорное соединение" || fail "сервер упал"

kill -INT $PS; sleep 0.3
contains A.log "Сервер завершает работу" "клиент получил уведомление о завершении сервера"
alive $PA && fail "Alice не завершилась после закрытия сервера" || ok "Alice завершилась вслед за сервером"
alive $PS && fail "сервер не завершился" || ok "сервер завершился по SIGINT"

echo; echo "===== Лог сервера"; cat server.log
echo "===== Лог Alice"; cat A.log
echo; echo "Итог: пройдено $PASSED, провалено $FAILED"
[ "$FAILED" -eq 0 ]
