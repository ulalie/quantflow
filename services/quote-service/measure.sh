#!/bin/bash
# Задание 5 (ЛР9, вариант 12): трафик сервера при передаче 1000 котировок.
# Запуск: bash measure.sh   (сервер qsrv на образе 1.1 уже должен работать)
# Счётчик tx_bytes читается внутри контейнера сервера до и после каждого вызова.

CLIENT=${CLIENT:-"docker run --rm --network grpcnet quote-service:1.1 quote-client --target qsrv:50062"}
ARGS="--symbol LIMA --seed 1444 --base 14000 --step 6 --interval 250 --sma 6 --rsi 7 --count 1000"
TX_CMD=${TX_CMD:-"docker exec qsrv sh -c 'cat /sys/class/net/eth0/statistics/tx_bytes'"}

tx() { eval "$TX_CMD"; }

measure() {
  label=$1; shift
  v=()
  for i in 1 2 3; do
    before=$(tx)
    $CLIENT $ARGS "$@" > /dev/null
    sleep 1                       # дать дойти последним пакетам (трейлеры, FIN)
    after=$(tx)
    v+=($((after - before)))
  done
  avg=$(( (v[0] + v[1] + v[2]) / 3 ))
  awk -v l="$label" -v a="${v[0]}" -v b="${v[1]}" -v c="${v[2]}" -v m="$avg" \
    'BEGIN { printf "| %-22s | %7d | %7d | %7d | %7d | %6.1f |\n", l, a, b, c, m, m / 1000 }'
}

echo "| Способ                 | Замер 1 | Замер 2 | Замер 3 | Среднее | Б/кот. |"
echo "|------------------------|---------|---------|---------|---------|--------|"
measure "поток по одному"        --only stream
measure "пакеты по 1"            --only batches --batch 1
measure "пакеты по 10"           --only batches --batch 10
measure "пакеты по 50 (вариант)" --only batches --batch 50
measure "пакеты по 100"          --only batches --batch 100
measure "пакеты по 1000"         --only batches --batch 1000
