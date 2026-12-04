#!/usr/bin/env bash
# Host-юніт-тести прошивки SmartParcel (Ubuntu/WSL/macOS, потрібен gcc).
#   bash test/run_tests.sh            — зібрати і виконати
#   CC=clang bash test/run_tests.sh    — інший компілятор
#
# Кожен тест-файл = окремий бінарник (Unity-стиль: свої setUp/tearDown/main).
set -e

cd "$(dirname "$0")/.."

CC="${CC:-gcc}"
CFLAGS="-O1 -g -Wall -Wextra -Werror -std=gnu11"
OUT="build-test"
mkdir -p "$OUT"

SRC="main/nmea.c main/bmp280.c main/imu.c main/telemetry.c"
TESTS="test_nmea test_bmp280 test_imu test_telemetry"

fail=0
for t in $TESTS; do
    echo "== compiling $t =="
    # -I main      : модулі прошивки
    # -I test      : test/stubs (заглушка esp_timer.h для config.h)
    # -I test/unity: Unity
    $CC $CFLAGS -I main -I test -I test/unity -I test/stubs \
        $SRC test/unity/unity.c "test/$t.c" \
        -lm -o "$OUT/$t"

    echo "== running $t =="
    if "./$OUT/$t" | tail -n 5; then :; else fail=1; fi
done

if [ "$fail" -ne 0 ]; then
    echo "== UNIT TESTS FAILED =="
    exit 1
fi
echo "== ALL UNIT TESTS PASSED =="