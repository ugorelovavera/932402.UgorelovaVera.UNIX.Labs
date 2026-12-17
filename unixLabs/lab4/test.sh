#!/usr/bin/env bash
set -euo pipefail

BASE="http://localhost:8080"

echo "1. Проверка, что сервис жив"
curl -sf "$BASE/health" > /dev/null && echo "OK: /health отвечает"

echo
echo "2. Создание задачи n=7"
RESP=$(curl -s -X POST "$BASE/jobs" \
  -H 'Content-Type: application/json' \
  -d '{"n": 7}')
echo "Ответ: $RESP"

JOB=$(echo "$RESP" | python3 -c 'import sys,json; print(json.load(sys.stdin)["job_id"])')
echo "job_id: $JOB"

echo
echo "3. Ожидание обработки (до 10 сек)"
for i in $(seq 1 10); do
  STATUS=$(curl -s "$BASE/jobs/$JOB")
  echo "  попытка $i: $STATUS"
  if echo "$STATUS" | grep -q '"status":"done"'; then
    echo "OK: задача обработана"
    break
  fi
  sleep 1
done

echo
echo "4. Проверка результата"
RESULT=$(curl -s "$BASE/jobs/$JOB")
echo "$RESULT" | python3 -c '
import sys, json
d = json.load(sys.stdin)
assert d["status"] == "done", "status not done"
assert d["result"]["square"] == 49, "square != 49"
print("OK: square = 49")
'

echo
echo "5. Балансировка 9 задач"
for i in $(seq 1 9); do
  curl -s -X POST "$BASE/jobs" \
    -H 'Content-Type: application/json' \
    -d "{\"n\": $i}" > /dev/null
done
sleep 1
echo "Уникальные hostname в логах api:"
docker service logs api --tail 50 2>/dev/null | grep -o '\[[^]]*\]' | sort -u | head -10

echo
echo "6. Масштабирование worker"
docker service ls --filter name=worker --format '{{.Replicas}}'

echo
echo "Все проверки пройдены."