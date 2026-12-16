# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""ローカル側: vast インスタンス上の制御サーバ（ctl_server.py）を onstart で起動させ、HTTP で操作する。
SSH 鍵は使わない（制御サーバのポートだけを vast の env "-p" で公開し、トークンで保護する。
vLLM はインスタンス内の 127.0.0.1 だけで待ち受け、外からは制御サーバの /v1/ 中継経由でだけ使える）。"""
from __future__ import annotations

import ast
import base64
import gzip
import re
import time
from pathlib import Path

CTL_SERVER = Path(__file__).with_name("ctl_server.py")
CTL_PORT = 8001
VLLM_PORT = 8000


class ServeFailed(RuntimeError):
    pass


def ctl_source() -> str:
    """埋め込む制御サーバのコード（コメントと docstring を除いて onstart を小さくする）。テストもこれを動かす。"""
    tree = ast.parse(CTL_SERVER.read_text(encoding="utf-8"))
    for node in ast.walk(tree):
        body = getattr(node, "body", None)
        if isinstance(body, list) and body and isinstance(body[0], ast.Expr) and isinstance(
                getattr(body[0], "value", None), ast.Constant) and isinstance(body[0].value.value, str):
            node.body = body[1:] or [ast.Pass()]
    return minify(ast.unparse(tree) + "\n")


def minify(src: str) -> str:
    """字下げを 4 → 1 文字に（vast の onstart 欄の長さ制限のため）。構文木が変わるなら例外（黙って戻さない）。"""
    small = "\n".join(re.sub(r"^(?:    )+", lambda m: " " * (len(m.group(0)) // 4), ln) for ln in src.splitlines()) + "\n"
    if ast.dump(ast.parse(small)) != ast.dump(ast.parse(src)):
        raise RuntimeError("minify changed the AST of the control server source; fix ctl_server.py")
    return small


def onstart_script(token: str, models: list[str]) -> str:
    """制御サーバを gzip+base64 で埋め込み、バックグラウンドで起動する onstart。"""
    b64 = base64.b64encode(gzip.compress(ctl_source().encode(), mtime=0)).decode()
    return (
        f"export KEIHAN_TOKEN={token} KEIHAN_MODELS={','.join(models)} "
        f"KEIHAN_CTL_PORT={CTL_PORT} KEIHAN_VLLM_PORT={VLLM_PORT}\n"
        f"mkdir -p /keihan && echo {b64} | base64 -d | gunzip > /keihan/ctl.py\n"
        "nohup python3 /keihan/ctl.py > /keihan/ctl.log 2>&1 &\n"
    )


ONSTART_MAX = 4000  # vast の onstart 欄の上限（これ以上は作成前に止める）


def create_opts(token: str, models: list[str], *, disk: int = 260) -> dict:
    """vast.session(create_opts=...) に渡す作成オプション。onstart が長すぎれば作成を頼む前に ValueError。"""
    onstart = onstart_script(token, models)
    if len(onstart) >= ONSTART_MAX:
        raise ValueError(f"onstart is {len(onstart)} chars (limit {ONSTART_MAX}); shrink ctl_server.py")
    return {
        "env": {f"-p {CTL_PORT}:{CTL_PORT}": "1"},
        "onstart": onstart,
        "disk": disk,
        "runtype": "ssh_direc ssh_proxy",
    }


class Remote:
    def __init__(self, ctl_url: str, vllm_url: str, token: str, *, deadline_at: float | None):
        self.ctl_url, self.vllm_url, self.token, self.deadline_at = ctl_url.rstrip("/"), vllm_url, token, deadline_at

    def _h(self):
        return {"Authorization": f"Bearer {self.token}"}

    def _timeout(self, now=time.time) -> float:
        if self.deadline_at is None:
            return 30.0
        return max(0.1, min(30.0, self.deadline_at - now()))

    def status(self) -> dict:
        import requests

        r = requests.get(self.ctl_url + "/status", headers=self._h(), timeout=self._timeout())
        r.raise_for_status()
        return r.json()

    def serve(self, model: str, args: list[str]) -> None:
        import requests

        r = requests.post(self.ctl_url + "/serve", json={"model": model, "args": list(args)}, headers=self._h(),
                          timeout=self._timeout())
        r.raise_for_status()

    def wait_ready(self, model: str, *, poll: float = 10.0, max_wait: float | None = None, sleep=time.sleep,
                   now=time.time, on_status=None) -> dict:
        """model が ready になるまで待つ。起動失敗は ServeFailed（ログ末尾付き）、期限超過は BudgetExceeded。"""
        from ..vast import BudgetExceeded

        last: dict = {}
        give_up = None if max_wait is None else now() + max_wait
        while True:
            if self.deadline_at is not None and now() >= self.deadline_at:
                raise BudgetExceeded(f"deadline reached while waiting for {model}: {last.get('phase')}")
            if give_up is not None and now() >= give_up:
                raise TimeoutError(f"{model} not ready after {max_wait}s: {last.get('phase')} {last.get('downloads')}")
            try:
                last = self.status()
            except Exception as e:  # 制御サーバがまだ起動していない等
                last = {"phase": f"unreachable: {e!r}"[:200]}
            if on_status is not None:
                on_status(last)
            if last.get("model") == model:
                if last.get("phase") == "ready":
                    return last
                if last.get("phase") == "failed":
                    tail = "\n".join(last.get("log_tail") or [])
                    msg = f"vLLM failed for {model} (rc={last.get('rc')}):\n{tail}"
                    raise ServeFailed(msg.replace(self.token, "***") if self.token else msg)
            sleep(poll)

    def wait_up(self, *, poll: float = 10.0, max_wait: float | None = None, sleep=time.sleep, now=time.time) -> dict:
        """制御サーバが応答するまで待つ。"""
        from ..vast import BudgetExceeded

        err = None
        give_up = None if max_wait is None else now() + max_wait
        while True:
            if self.deadline_at is not None and now() >= self.deadline_at:
                raise BudgetExceeded(f"deadline reached while waiting for the control server: {err!r}")
            if give_up is not None and now() >= give_up:
                raise TimeoutError(f"control server not up after {max_wait}s: {err!r}")
            try:
                return self.status()
            except Exception as e:
                err = e
            sleep(poll)

    def wait_preflight(self, *, poll: float = 10.0, max_wait: float | None = None, sleep=time.sleep,
                       now=time.time) -> dict:
        """制御サーバの起動時チェック（壊れた codec の無効化と vLLM の import）を待つ。失敗は ServeFailed。"""
        from ..vast import BudgetExceeded

        give_up = None if max_wait is None else now() + max_wait
        last: dict = {}
        while True:
            if self.deadline_at is not None and now() >= self.deadline_at:
                raise BudgetExceeded("deadline reached during preflight")
            if give_up is not None and now() >= give_up:
                raise TimeoutError(f"preflight not finished after {max_wait}s: {last.get('preflight')}")
            try:
                last = self.status()
            except Exception as e:
                last = {"preflight": f"unreachable: {e!r}"[:200]}
            pf = last.get("preflight") or ""
            if pf == "ok":
                return last
            if pf.startswith("error"):
                raise ServeFailed(f"preflight failed (fixes={last.get('fixes')}): {pf}")
            sleep(poll)
