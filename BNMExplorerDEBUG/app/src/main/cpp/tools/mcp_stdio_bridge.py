# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                 ./mcp_stdio_bridge.py
#        Forward MCP stdio messages to port 4192

import json
import os
import sys
import urllib.error
import urllib.request


def post_message(url, payload, session_id):
    data = json.dumps(payload).encode("utf-8")
    headers = {"Content-Type": "application/json", "Accept": "application/json, text/event-stream"}
    if session_id:
        headers["Mcp-Session-Id"] = session_id
    request = urllib.request.Request(url, data=data, headers=headers, method="POST")
    with urllib.request.urlopen(request, timeout=180) as response:
        new_session = response.headers.get("Mcp-Session-Id") or session_id
        body = response.read().decode("utf-8", errors="replace")
        return response.status, body, new_session


def error_reply(message_id, text):
    return {"jsonrpc": "2.0", "id": message_id, "error": {"code": -32000, "message": text}}


def write_out(value):
    sys.stdout.write(json.dumps(value, ensure_ascii=False) + "\n")
    sys.stdout.flush()


def request_ids(payload):
    items = payload if isinstance(payload, list) else [payload]
    return [item.get("id") for item in items if isinstance(item, dict) and "method" in item and item.get("id") is not None]


def main():
    url = sys.argv[1] if len(sys.argv) > 1 else os.environ.get("BNM_MCP_URL", "http://127.0.0.1:4192/mcp")
    session_id = None
    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        try:
            payload = json.loads(line)
        except json.JSONDecodeError:
            write_out(error_reply(None, "invalid json from client"))
            continue
        try:
            status, body, session_id = post_message(url, payload, session_id)
        except urllib.error.HTTPError as error:
            body = error.read().decode("utf-8", errors="replace")
            for message_id in request_ids(payload):
                write_out(error_reply(message_id, "http %d from device: %s" % (error.code, body[:300])))
            continue
        except Exception as error:
            for message_id in request_ids(payload):
                write_out(error_reply(message_id, "cannot reach %s: %s" % (url, error)))
            continue
        if status == 202 or not body.strip():
            continue
        try:
            reply = json.loads(body)
        except json.JSONDecodeError:
            for message_id in request_ids(payload):
                write_out(error_reply(message_id, "device returned non-json reply"))
            continue
        if isinstance(reply, list):
            for item in reply:
                write_out(item)
        else:
            write_out(reply)


if __name__ == "__main__":
    main()
