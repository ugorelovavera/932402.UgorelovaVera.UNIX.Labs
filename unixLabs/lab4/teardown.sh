#!/usr/bin/env bash
set -euo pipefail

docker service rm nginx api worker redis 2>/dev/null || true
docker swarm leave --force 2>/dev/null || true