set -u
PORT="${1:-8080}"
BIN=./server
LOG=server.log
FAIL=0

pass() { echo "  [ OK ] $1"; }
fail() { echo "  [FAIL] $1"; FAIL=1; }

check_log() {
    if grep -qF -- "$2" "$LOG" 2>/dev/null; then
        pass "$1"
    else
        fail "$1 (в логе нет: '$2')"
    fi
}

[ -x "$BIN" ] || { echo "Нет $BIN — сначала make"; exit 1; }

echo "Запуск сервера на порту $PORT =="
: > "$LOG"
"$BIN" "$PORT" > "$LOG" 2>&1 &
PID=$!
sleep 0.4

if ! kill -0 "$PID" 2>/dev/null; then
    echo "Сервер упал. Лог:"; cat "$LOG"; exit 1
fi
echo "  PID=$PID"
check_log "сервер напечатал приветствие" "Сервер слушает порт $PORT"

echo "Проверка прослушивания"
if ss -tln 2>/dev/null | grep -q ":$PORT "; then
    pass "порт $PORT в состоянии прослушивания"
else
    fail "порт $PORT не слушается"
fi

echo "Первое подключение"
FIFO=$(mktemp -u)
mkfifo "$FIFO"
( exec 3<>"$FIFO"; nc 127.0.0.1 "$PORT" <&3 >/dev/null 2>&1 ) &
NC1=$!
sleep 0.3
check_log "первое соединение принято и оставлено" "оставлено открытым"

echo "Второе подключение"
timeout 2 nc 127.0.0.1 "$PORT" </dev/null >/dev/null 2>&1
NC2_RC=$?
if [ "$NC2_RC" -ne 124 ]; then
    pass "второе соединение закрыто сервером (nc завершился, rc=$NC2_RC)"
else
    fail "второе соединение НЕ закрыто"
fi
sleep 0.2
check_log "в логе зафиксировано отклонение" "отклонено и закрыто"
echo "Данные от пользователя"
printf 'hello\n' > "$FIFO"      # отправляем в stdin первого nc
sleep 0.3
check_log "получено 6 байт (hello\\n)" "Получено 6 байт"
echo "SIGHUP"
kill -HUP "$PID"
sleep 0.3
check_log "SIGHUP обработан" "Получен SIGHUP"
if kill -0 "$PID" 2>/dev/null; then
    pass "процесс жив после SIGHUP"
else
    fail "процесс завершился после SIGHUP"
fi
STATE=$(ps -o stat= -p "$PID" 2>/dev/null | tr -d ' ')
case "$STATE" in
    *Z*) fail "процесс в состоянии zombie" ;;
    S*|R*) pass "состояние процесса: $STATE" ;;
    "") fail "процесс не найден" ;;
    *)  fail "неожиданное состояние: $STATE" ;;
esac

echo "Данные после сигнала"
printf 'after-signal\n' > "$FIFO"  
sleep 0.3
check_log "получено 13 байт после SIGHUP" "Получено 13 байт"
echo "EOF"
exec 3>&- 2>/dev/null || true
kill "$NC1" 2>/dev/null || true
sleep 0.3
check_log "зафиксирован EOF" "Клиент закрыл соединение"
echo "Повторное подключение =="
timeout 1 nc 127.0.0.1 "$PORT" </dev/null >/dev/null 2>&1 || true
sleep 0.3
COUNT=$(grep -cF "оставлено открытым" "$LOG" || true)
if [ "$COUNT" -ge 2 ]; then
    pass "после EOF новое соединение снова оставлено (всего принято: $COUNT)"
else
    fail "после EOF новое соединение не было оставлено (всего: $COUNT)"
fi
echo "Остановка"
kill "$PID" 2>/dev/null || true
wait "$PID" 2>/dev/null || true
if kill -0 "$PID" 2>/dev/null; then
    fail "процесс не остановился"
    kill -9 "$PID" 2>/dev/null || true
else
    pass "процесс остановлен"
fi

rm -f "$FIFO"

echo
if [ "$FAIL" -eq 0 ]; then
    echo "Все проверки прошли"
    echo "Полный лог: $LOG"
    exit 0
else
    echo "Есть ошибки. Полный лог: $LOG"
    echo "server.log"
    cat "$LOG"
    exit 1
fi