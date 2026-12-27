"""Small, project-bound UE 5.9 MCP client for unattended checks. Python 3.11+."""
import json
import os
import http.client
from pathlib import Path
import tomllib
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "Saved" / "AgentChecks"
EDITOR = "EditorToolset.EditorAppToolset"
PYTHON = "editor_toolset.toolsets.python_scripting.PythonScriptingTools"
SKILLS = "ToolsetRegistry.AgentSkillToolset"
TESTS = "AutomationTestToolset.AutomationTestToolset"


class Unreal:
    def __init__(self):
        config = tomllib.loads((ROOT / ".codex/config.toml").read_text("utf-8"))
        self.url = urlsplit(config["mcp_servers"]["unreal-mcp"]["url"])
        if self.url.scheme != "http" or self.url.hostname != "127.0.0.1":
            raise ValueError("Local Unreal MCP expected")
        if port := os.environ.get("GGJ_MCP_PORT"):
            self.url = self.url._replace(netloc=f"127.0.0.1:{int(port)}")
        self.headers = {"Content-Type": "application/json", "Accept": "application/json, text/event-stream"}
        self.serial = 0
        hello = self.rpc("initialize", {
            "protocolVersion": "2025-06-18", "capabilities": {},
            "clientInfo": {"name": "GGJ2027-checks", "version": "1.0"}
        }, timeout=15)
        self.instance = hello["_meta"]["com.epicgames.unrealengine/instance"]
        project = self.instance.get("projectFile")
        if not project or Path(project).resolve() != ROOT / "GGJ2027.uproject":
            raise RuntimeError(f"Wrong UE project on port {self.url.port}: {project}")
        self.headers["MCP-Protocol-Version"] = hello["protocolVersion"]
        self.rpc("notifications/initialized", {}, notify=True)

    def rpc(self, method, params, *, timeout=120, notify=False):
        req = {"jsonrpc": "2.0", "method": method, "params": params}
        if not notify:
            self.serial += 1
            req["id"] = self.serial
        conn = http.client.HTTPConnection(self.url.hostname, self.url.port, timeout=timeout)
        try:
            conn.request("POST", self.url.path, json.dumps(req), self.headers)
            response = conn.getresponse()
            session = response.getheader("Mcp-Session-Id")
            if session:
                self.headers["Mcp-Session-Id"] = session
            raw = response.read().decode("utf-8-sig")
            if response.status >= 400:
                raise RuntimeError(f"HTTP {response.status}: {raw[:500]}")
            if notify:
                return
            if raw.startswith(("event:", "data:")):
                raw = next(line[5:] for line in reversed(raw.splitlines()) if line.startswith("data:"))
            result = json.loads(raw)
            if "error" in result or result.get("id") != self.serial:
                raise RuntimeError(str(result)[:800])
            return result["result"]
        finally:
            conn.close()

    def meta(self, name, **args):
        result = self.rpc("tools/call", {"name": name, "arguments": args})
        if result.get("isError"):
            raise RuntimeError(str(result.get("content"))[:1200])
        return result["content"]

    def call(self, group, name, /, **kwargs):
        return self.meta("call_tool", toolset_name=group, tool_name=name, arguments=kwargs)


def value(parts):
    raw = next(part["text"] for part in parts if part["type"] == "text")
    try:
        return json.loads(raw)
    except json.JSONDecodeError:
        return raw


if __name__ == "__main__":
    client = Unreal()
    print(client.instance["projectFile"], client.instance["engineVersion"])
    print(client.url.port, "MCP tools:", len(client.rpc("tools/list", {})["tools"]))
