"""Exercise the real CLI, editor and Windows process transport without accounts or internet."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import subprocess
import sys
import threading

worker, editor = sys.argv[1:]
history = []
plan = {"summary": "Test copy", "steps": [
    {"operation": "duplicate_motion", "arguments": {"name": "인사 복사"}}]}


def encode(obj):
    return json.dumps(obj, ensure_ascii=False).encode("utf-8")


class LocalModel(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def reply(self, data, code=200):
        raw = data if isinstance(data, bytes) else encode(data)
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(raw)))
        if code == 302:
            self.send_header("Location", "/private")
        self.end_headers()
        try:
            self.wfile.write(raw)
        except (ConnectionResetError, ConnectionAbortedError, BrokenPipeError):
            pass  # An oversized response should be cut off.

    def do_GET(self):
        history.append((self.path, self.headers, None))
        self.reply({"data": [{"id": "fixture"}, {"id": "other:cloud"},
                              {}, {"id": "fixture"}, {"id": "bad name"}]})

    def do_POST(self):
        data = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        history.append((self.path, self.headers, data))
        if self.path != "/v1/chat/completions":
            return self.reply({}, 404)
        model = data["model"]
        if model in ("302", "429", "401"):
            return self.reply({"message": "private backend content"}, int(model))
        if model == "oversized":
            return self.reply(b"x" * (2 * 1024 * 1024 + 1))
        if model == "nested":
            return self.reply(b"[" * 64 + b"]" * 64)
        text = data["messages"][-1]["content"]
        response = "사용 안내입니다." if text == "도움말" else encode(plan).decode("utf-8")
        self.reply({"choices": [{"message": {"content": response}}]})


def invoke(mode, messages):
    raw = b"".join((msg if isinstance(msg, bytes) else encode(msg)) + b"\n" for msg in messages)
    run = subprocess.run([worker, mode], input=raw, capture_output=True, timeout=20)
    assert not run.stderr and run.returncode in (0, 1), run.returncode
    return run.returncode, [json.loads(line) for line in run.stdout.splitlines()]


def send(model="fixture", provider="ollama", task="agent.request", key="", success=True):
    msg = {"connection": {"provider": provider, "model": model, "port": server.server_port, "key": key},
           "request": {"format": "lunaflow." + task, "language": "ko", "scene": {},
                       "requestId": "id", "sessionId": "session", "prompt": "복제", "messageWithHistory": "도움말"}}
    code, (answer,) = invoke("--request", [msg])
    assert (code == 0) == success, answer
    assert answer["requestId"] == "id" and answer["sessionId"] == "session"
    assert answer["status"] == ("completed" if success else "failed"), answer
    assert "private backend" not in str(answer) and (not key or key not in str(answer))
    return answer


with ThreadingHTTPServer(("127.0.0.1", 0), LocalModel) as server:
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    try:
        assert send(model="", task="models")["models"] == ["fixture"]
        assert history[-1][0] == "/v1/models"
        assert send(provider="lmstudio", task="help.request")["message"] == "사용 안내입니다."
        assert send()["plan"]["steps"][0]["arguments"]["name"] == "인사 복사"
        for model, reason in (("302", "redirect"), ("429", "quota"), ("401", "access denied"),
                              ("oversized", "2 mb"), ("nested", "nesting")):
            assert reason in send(model=model, success=False)["message"].lower(), model
        count = len(history)
        send(model="bad:cloud", success=False)
        send(key="private-test-sentinel", success=False)
        assert len(history) == count
        subprocess.run([editor, str(server.server_port)], timeout=30, check=True)
        assert len(history) == count + 3
        body = history[-1][2]
        assert body["response_format"]["type"] == "json_schema" and body["temperature"] == 0
        instruction = body["messages"][-1]["content"]
        scene = json.loads(instruction.split("Scene data: ", 1)[1].splitlines()[0])
        assert instruction.endswith("Name the copy ShortWave.")
        assert len(scene["bones"]) == 19 and len(scene["clips"]) == 4
        for path, headers, body in history:
            assert path in ("/v1/models", "/v1/chat/completions")
            assert not headers.get("Authorization") and not headers.get("Cookie")
            if body:
                assert not body["stream"] and "vertices" not in str(body)
    finally:
        server.shutdown()
        thread.join(timeout=2)


def req(seq, method, **params):
    return {"jsonrpc": "2.0", "id": seq, "method": method, "params": params}


code, results = invoke("--mcp", [
    req(1, "initialize", protocolVersion="2025-11-25", capabilities={}, clientInfo={"name": "Test", "version": "1"}),
    {"jsonrpc": "2.0", "method": "notifications/initialized"},
    req(2, "tools/list"), req(3, "tools/call", name="lunaflow_reference", arguments={"topic": "unity"}),
    req(4, "tools/call", name="unknown", arguments={}), b"{bad", b"x" * 1048577, req(5, "ping")])
assert code == 0 and [r["id"] for r in results] == [1, 2, 3, 4, None, None, 5]
assert len(results[1]["result"]["tools"]) == 5
assert "Unity" in results[2]["result"]["content"][0]["text"]
assert "error" in results[3] and all(r["error"]["code"] == -32700 for r in results[4:6])
assert "result" in results[6]
print("PASS stdio MCP, loopback, limits, redaction, editor-to-worker edit and undo")
