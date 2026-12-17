import os, json, signal, time
import redis

r = redis.Redis(host=os.getenv("REDIS_HOST", "redis"), port=6379, decode_responses=True)

running = True
def handle_sigterm(signo, frame):
    global running
    running = False

signal.signal(signal.SIGTERM, handle_sigterm)

print("processor started", flush=True)
while running:
    item = r.blpop("jobs", timeout=1)  
    if item is None:
        continue
    task = json.loads(item[1])
    n = task["n"]
    time.sleep(2)                       
    r.set(f"result:{task['id']}", json.dumps({"square": n * n}))
    print(f"done {task['id']}: {n}^2={n*n}", flush=True)