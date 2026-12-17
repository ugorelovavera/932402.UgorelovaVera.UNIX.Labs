#!/usr/bin/env bash
set -euo pipefail


docker swarm init 2>/dev/null || echo "already initialized"

docker network create --driver overlay lab4net 2>/dev/null || echo "Network lab4net already exists"

docker build -t lab4-api ./api
docker build -t lab4-worker ./worker

docker service rm nginx api worker redis 2>/dev/null || true

docker service create --name redis \
  --network lab4net \
  --replicas 1 \
  redis:7-alpine

docker service create --name api \
  --network lab4net \
  --env REDIS_HOST=redis \
  --replicas 3 \
  lab4-api

docker service create --name worker \
  --network lab4net \
  --env REDIS_HOST=redis \
  --replicas 2 \
  lab4-worker

docker service create --name nginx \
  --network lab4net \
  --publish 8080:80 \
  --replicas 1 \
  --mount type=bind,src="$(pwd)/nginx/nginx.conf",dst=/etc/nginx/nginx.conf,readonly \
  nginx:1.27-alpine

echo "Deployed. Check: docker service ls"