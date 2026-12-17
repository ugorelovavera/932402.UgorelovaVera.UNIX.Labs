import os
import socket
import uuid
import json
import redis
from fastapi import FastAPI
from pydantic import BaseModel

app = FastAPI()
r = redis.Redis(
    host=os.getenv("REDIS_HOST", "redis"),
    port=6379,
    decode_responses=True,
)

HOSTNAME = socket.gethostname()

class Job(BaseModel):
    n: int

@app.post("/jobs", status_code=202)
def create_job(job: Job):
    job_id = str(uuid.uuid4())
    r.rpush("jobs", json.dumps({"id": job_id, "n": job.n}))
    print(f"[{HOSTNAME}] job {job_id} n={job.n}", flush=True)
    return {"job_id": job_id}

@app.get("/jobs/{job_id}")
def get_job(job_id: str):
    result = r.get(f"result:{job_id}")
    if result is None:
        return {"job_id": job_id, "status": "pending"}
    return {"job_id": job_id, "status": "done", "result": json.loads(result)}

@app.get("/health")
def health():
    return {"ok": True}