#!/bin/bash
# Тестирование FileCopy при разных параметрах запуска.
# Использование: ./test.sh [путь_к_программе]   (по умолчанию build/FileCopy)

BIN="$(realpath "${1:-build/FileCopy}")"
[ -x "$BIN" ] || { echo "Нет исполняемого файла $BIN - сначала соберите проект"; exit 1; }

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
cd "$WORK" || exit 1

PASSED=0
FAILED=0

check() # check <описание> <ожидаемый_код> <команда...>
{
    local title="$1" expected="$2"
    shift 2
    echo "=== $title"
    echo "\$ $*"
    "$@"
    local code=$?
    if [ "$code" -eq "$expected" ]; then
        echo "--> OK (код $code)"; PASSED=$((PASSED + 1))
    else
        echo "--> FAIL (код $code, ожидался $expected)"; FAILED=$((FAILED + 1))
    fi
    echo
}

same() # same <файл> - копия совпадает с оригиналом
{
    if cmp -s "$1" "$1.copy"; then
        echo "--> $1.copy совпадает с оригиналом"; PASSED=$((PASSED + 1))
    else
        echo "--> FAIL: $1.copy отличается или отсутствует"; FAILED=$((FAILED + 1))
    fi
    rm -f "$1.copy"
}

# Тестовые данные
echo "Привет, это небольшой текстовый файл" > small.txt
: > empty.txt
head -c 1000000 /dev/urandom > random.bin
mkdir -p "dir with spaces"
seq 1 5000 > "dir with spaces/numbers file.txt"

check "Без аргументов" 1 "$BIN"
check "Справка -h" 0 "$BIN" -h
check "Неизвестный ключ" 1 "$BIN" -x small.txt
check "Ключ -p без значения" 1 "$BIN" small.txt -p
check "Некорректный размер блока" 1 "$BIN" -b 0 small.txt
check "Некорректный размер блока (не число)" 1 "$BIN" -b abc small.txt
check "Только -p, без файлов" 1 "$BIN" -p chan

check "Неименованный канал, один файл" 0 "$BIN" small.txt
same small.txt

check "Неименованный канал, несколько файлов (в т.ч. пустой и бинарный)" 0 \
    "$BIN" small.txt empty.txt random.bin "dir with spaces/numbers file.txt"
same small.txt; same empty.txt; same random.bin; same "dir with spaces/numbers file.txt"

check "Несуществующий файл среди существующих (код 1, остальные копируются)" 1 \
    "$BIN" small.txt no_such_file.txt random.bin
same small.txt; same random.bin

check "Только несуществующие файлы" 1 "$BIN" nope1 nope2
check "Каталог вместо файла" 1 "$BIN" "dir with spaces"

check "Именованный канал -p" 0 "$BIN" -p "$WORK/mychan" small.txt random.bin
same small.txt; same random.bin
if [ -e "$WORK/mychan_down" ] || [ -e "$WORK/mychan_up" ]; then
    echo "--> FAIL: FIFO не удалены"; FAILED=$((FAILED + 1))
else
    echo "--> FIFO удалены после работы"; PASSED=$((PASSED + 1))
fi
echo

check "Именованный канал, блок 1 байт" 0 "$BIN" -p "$WORK/ch2" -b 1 small.txt
same small.txt

check "Блок 4096 байт" 0 "$BIN" -b 4096 random.bin
same random.bin

check "-p в несуществующем каталоге" 1 "$BIN" -p /no/such/dir/chan small.txt

echo "Итог: пройдено $PASSED, провалено $FAILED"
[ "$FAILED" -eq 0 ]
