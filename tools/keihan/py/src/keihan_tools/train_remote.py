# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""E2: vast.ai の CPU 向けインスタンスで京阪モデルを学習する（手元ではビルドと評価だけ）。

- インスタンスの起動・破棄・費用の台帳は同じパッケージの `keihan_tools.vast`（C1 の session API）に任せる。
- インスタンスでは onstart で制御サーバ（train_ctl.py）を起動し、HTTP（トークン必須）でファイルを送り、
  学習の job.sh を実行し、結果を受け取る（SSH 鍵は使わない）。GPU は使わない（CPU だけの貸し出しが無いので
  GPU 付きの機体を CPU の性能とメモリで選ぶ）。
- 費用: E2 の上限（既定 US$8、台帳の E2 開始以降の合計 + 今回の見積もり）と、vast.py の全体の上限（US$20）。
"""
from __future__ import annotations

import argparse
import base64
import gzip
import hashlib
import json
import os
import re
import secrets
import shlex
import sys
import time
import urllib.error
import urllib.request
from dataclasses import dataclass
from pathlib import Path

from keihan_tools import vast

CTL_PORT = 8001
ONSTART_MAX = 4000
E2_SINCE = 1797346800.0  # 2026-12-16 00:00 JST（E2 の開始。これ以降の台帳の行を E2 の支出とみなす）
E2_CAP = 8.0
IMAGE = "ubuntu:24.04"  # バイナリは glibc 2.38 以上が要る（手元の WSL Ubuntu 24.04 でビルド）
# 単一スレッド性能の高い世代（Zen 3 以降の EPYC / Ryzen / Threadripper、Intel 12 世代以降の Core、新しい Xeon）
FAST_CPU = re.compile(
    r"EPYC 7[0-9A-Z]{2}3|EPYC 9[0-9A-Z]{2}[45]|Ryzen \d+ (PRO )?[5-9]\d\d\d|Threadripper PRO [5-9]\d\d\dWX|"
    r"Threadripper [5-9]\d\d\dX|1[2-5]th Gen Core|Core.*Ultra|Xeon.*w[579]-|Xeon.*(Platinum|Gold) [68]4\d\d")


class DeadlineReached(RuntimeError):
    pass


# ---------------------------------------------------------------- 費用・機体の選択
def phase_check(ledger: Path, *, since_ts: float, cap: float, max_price: float, est_hours: float,
                phase: str = "E2") -> float:
    """台帳の since_ts 以降の支出 + 見積もり（max_price * est_hours）が cap を超えるなら止める。支出を返す。"""
    spent = 0.0
    p = Path(ledger)
    if p.exists():
        for ln in p.read_text(encoding="utf-8").splitlines():
            if ln.strip():
                d = json.loads(ln)
                if float(d.get("ts", 0)) >= since_ts:
                    spent += float(d["cost"])
    if spent + max_price * est_hours > cap:
        raise RuntimeError(f"{phase} の上限を超える: 支出 {spent:.3f} + 見積もり {max_price * est_hours:.3f} > {cap}")
    return spent


def _effective(o: dict, disk_gb: float) -> float:
    return float(o["dph_total"]) + float(o.get("storage_cost") or 0) * disk_gb / (30 * 24)


def rank_offers(offers: list[dict], *, min_cores: float, min_ram_mb: float, disk_gb: float,
                max_dph: float) -> list[dict]:
    out = []
    for o in offers:
        if not FAST_CPU.search(o.get("cpu_name") or ""):
            continue
        if float(o.get("cpu_cores_effective") or 0) < min_cores or float(o.get("cpu_ram") or 0) < min_ram_mb:
            continue
        o = dict(o, effective_dph=_effective(o, disk_gb))
        if o["effective_dph"] <= max_dph:
            out.append(o)
    return sorted(out, key=lambda o: o["effective_dph"])


class CpuOfferClient:
    """vast.VastClient の find_offer だけを CPU 向けの選び方に差し替える（他はそのまま委譲）。"""

    def __init__(self, client, *, min_cores: float, min_ram_mb: float, log=print):
        self._c, self.min_cores, self.min_ram_mb, self.log = client, min_cores, min_ram_mb, log
        self.chosen: dict | None = None

    def __getattr__(self, name):
        return getattr(self._c, name)

    def find_offer(self, gpu, max_price: float, extra: dict | None = None, disk_gb: float | None = None) -> dict:
        q = {"num_gpus": {"gte": 1}, "gpu_name": {"neq": "N/A"}, "rentable": {"eq": True}, "verified": {"eq": True},
             "type": "on-demand", "cpu_cores_effective": {"gte": self.min_cores},
             "cpu_ram": {"gte": self.min_ram_mb}, "reliability2": {"gte": 0.98}, "inet_up": {"gte": 200},
             "inet_down": {"gte": 200}, "dph_total": {"lte": max_price}, "order": [["dph_total", "asc"]],
             "limit": 256}
        if extra:
            q.update(extra)
        offers = self._c._req("POST", "/bundles/", json=q).get("offers", [])
        ranked = rank_offers(offers, min_cores=self.min_cores, min_ram_mb=self.min_ram_mb,
                             disk_gb=float(disk_gb or 0), max_dph=max_price)
        if not ranked:
            raise RuntimeError(f"no CPU offer <= {max_price}/h with {self.min_cores} cores / {self.min_ram_mb} MB")
        o = ranked[0]
        self.chosen = {k: o.get(k) for k in ("id", "cpu_name", "cpu_cores_effective", "cpu_ram", "cpu_ghz",
                                              "gpu_name", "dph_total", "effective_dph", "geolocation",
                                              "inet_up", "inet_down")}
        self.log(f"offer: {json.dumps(self.chosen, ensure_ascii=False)}")
        return o


# ---------------------------------------------------------------- 制御サーバ
def onstart_script(token: str) -> str:
    src = (Path(__file__).with_name("train_ctl.py")).read_text(encoding="utf-8")
    b64 = base64.b64encode(gzip.compress(src.encode(), mtime=0)).decode()
    s = (f"export KEIHAN_TOKEN={token} KEIHAN_CTL_PORT={CTL_PORT} KEIHAN_WORK=/keihan/w\n"
         f"mkdir -p /keihan/w && echo {b64} | base64 -d | gunzip > /keihan/ctl.py\n"
         "(command -v python3 >/dev/null && command -v /usr/bin/time >/dev/null) || "
         "(apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq python3 time >/dev/null 2>&1)\n"
         "nohup python3 /keihan/ctl.py > /keihan/ctl.log 2>&1 &\n")
    if len(s) >= ONSTART_MAX:
        raise ValueError(f"onstart is {len(s)} chars (limit {ONSTART_MAX})")
    return s


def create_opts(token: str, disk_gb: int) -> dict:
    return {"env": {f"-p {CTL_PORT}:{CTL_PORT}": "1"}, "onstart": onstart_script(token), "disk": disk_gb,
            "runtype": "ssh_direc ssh_proxy"}


class TrainRemote:
    def __init__(self, url: str, token: str, *, deadline_at: float | None):
        self.url, self.token, self.deadline_at = url.rstrip("/"), token, deadline_at

    def _check_deadline(self):
        if self.deadline_at is not None and time.time() >= self.deadline_at:
            raise DeadlineReached("session deadline reached")

    def _timeout(self, cap: float = 600.0) -> float:
        if self.deadline_at is None:
            return cap
        return max(1.0, min(cap, self.deadline_at - time.time()))

    def _open(self, path: str, *, method: str = "GET", data=None, headers: dict | None = None, cap: float = 600.0):
        self._check_deadline()
        h = {"Authorization": f"Bearer {self.token}", **(headers or {})}
        req = urllib.request.Request(self.url + path, data=data, method=method, headers=h)
        return urllib.request.urlopen(req, timeout=self._timeout(cap))

    def status(self) -> dict:
        with self._open("/status", cap=60) as r:
            return json.load(r)

    def wait_up(self, *, poll: float = 10.0, max_wait: float = 1200.0) -> dict:
        give_up = time.time() + max_wait
        last = None
        while True:
            self._check_deadline()
            try:
                return self.status()
            except (OSError, urllib.error.URLError) as e:  # 起動中
                last = e
            if time.time() >= give_up:
                raise TimeoutError(f"control server not up after {max_wait}s: {last!r}")
            time.sleep(poll)

    def put(self, src: Path, name: str) -> None:
        size = os.path.getsize(src)
        with open(src, "rb") as f:
            with self._open(f"/files/{name}", method="PUT", data=f, cap=3600,
                            headers={"Content-Length": str(size), "Content-Type": "application/octet-stream"}) as r:
                res = json.load(r)
        if res.get("size") != size:
            raise RuntimeError(f"upload of {name}: size {res.get('size')} != {size}")

    def get(self, name: str, dst: Path, *, sha256: str | None = None) -> None:
        h = hashlib.sha256()
        tmp = Path(str(dst) + ".part")
        with self._open(f"/files/{name}", cap=3600) as r, open(tmp, "wb") as f:
            while True:
                b = r.read(1 << 20)
                if not b:
                    break
                h.update(b)
                f.write(b)
        if sha256 is not None and h.hexdigest() != sha256:
            tmp.unlink()
            raise RuntimeError(f"download of {name}: sha256 {h.hexdigest()} != {sha256}")
        os.replace(tmp, dst)

    def run(self, script: str) -> None:
        body = json.dumps({"script": script}).encode()
        with self._open("/run", method="POST", data=body, cap=60, headers={"Content-Type": "application/json"}):
            pass

    def wait_done(self, *, poll: float = 30.0, max_wait: float | None = None, log=None) -> dict:
        give_up = None if max_wait is None else time.time() + max_wait
        while True:
            self._check_deadline()
            try:
                st = self.status()
            except (OSError, urllib.error.URLError) as e:
                st = {"phase": "unknown", "error": repr(e)}
            if st.get("phase") == "done":
                return st
            if log:
                log(st)
            if give_up is not None and time.time() >= give_up:
                raise TimeoutError(f"job not done after {max_wait}s")
            time.sleep(poll)


# ---------------------------------------------------------------- 学習の設定と job.sh
@dataclass(frozen=True)
class TrainConfig:
    name: str
    training_data: str
    r: float = 1.0
    c: float = 0.01
    dictionary: str = "dic_keihan.ltsv"
    test_data: str = "dev.mcorpus"


def job_script(cfgs: list[TrainConfig], *, threads: int) -> str:
    """インスタンスの作業ディレクトリで実行する bash。bundle.tar.gz（バイナリ・libc++・資源）と data.tar.gz を
    展開し、設定ごとに mecari_train_main を並列に動かし、out_<name>.tar.gz と outputs.sha256 を書く。"""
    # W = 作業ディレクトリ（結果を書く）、D = data の展開先（学習データ・辞書は D からの相対パスで渡す）
    lines = [
        "set -uo pipefail",
        'cd "$(dirname "$0")"; W="$PWD"',
        "mkdir -p bundle data out",
        "tar -xzf bundle.tar.gz -C bundle && tar -xzf data.tar.gz -C data || exit 90",
        'export LD_LIBRARY_PATH="$W/bundle/lib"',
        'export RUNFILES_DIR="$W/bundle/bin/mecari_train_main.runfiles"',
        'B="$W/bundle/bin/mecari_train_main"; R="$W/bundle/res"; D="$W/data"',
        'echo "nproc=$(nproc)"; free -g; grep -m1 "model name" /proc/cpuinfo',
        "TIME=; [ -x /usr/bin/time ] && TIME=/usr/bin/time",
        "run_cfg() {",
        '  local name=$1; shift; local o="$W/out/$name"; mkdir -p "$o"; local t0=$(date +%s)',
        '  if [ -n "$TIME" ]; then $TIME -v -o "$o/time.txt" "$@" > "$o/train.log" 2>&1;'
        ' else "$@" > "$o/train.log" 2>&1; fi',
        '  local rc=$?; echo "$name rc=$rc wall_s=$(( $(date +%s) - t0 ))" >> "$W/results.txt"',
        '  if [ "$rc" -ne 0 ]; then echo "$name" >> "$W/failed"; fi',
        "}",
    ]
    for c in cfgs:
        args = [
            '"$B"', "--stderrthreshold=0", "--ja_accent_system=keihan",
            f"--dictionary={c.dictionary},symbols.ltsv", f"--training_data={c.training_data}",
            f"--test_data={c.test_data}", f"--model_prefix=$W/out/{c.name}/keihan", "--pron_type=prons",
            "--output_model_type=linear",
            "--ja_feature_extractor_config_path=$R/japanese_feature_extractor_config.textproto",
            "--japanese_suffix_word_verbalizer_data_path=$R/suffix_mozc.bin",
            "--japanese_monetary_data_path=$R/japanese_monetary_data.bin",
            "--japanese_time_zone_data_path=$R/time_zone_data_ja_jp.bin",
            "--foreign_to_kana_model_path=$R/mecari_foreign_to_kana.bin",
            f"--ja_accent_optimizer_arow_fobos_r={c.r}", f"--ja_accent_optimizer_arow_fobos_c={c.c}",
            f"--lattice_builder_threads={threads}",
        ]
        lines.append(f"(cd \"$D\" && run_cfg {shlex.quote(c.name)} {' '.join(args)}) &")
    lines += [
        "wait",
        "for d in out/*/; do n=$(basename \"$d\"); tar -czf \"out_$n.tar.gz\" -C \"$d\" .; done",
        "sha256sum out_*.tar.gz results.txt > outputs.sha256",
        "cat results.txt",
        # 1 つでも失敗した設定があればジョブを失敗にする（結果のファイルは上で回収できるようにしてある）
        'if [ -s "$W/failed" ]; then echo "failed configs: $(tr "\\n" " " < "$W/failed")"; exit 1; fi',
    ]
    return "\n".join(lines) + "\n"


# ---------------------------------------------------------------- 実行
def _log(msg) -> None:
    print(time.strftime("%H:%M:%S"), msg if isinstance(msg, str) else json.dumps(msg, ensure_ascii=False)[:600],
          flush=True)


def check_job_rc(record: dict) -> None:
    """ジョブ（job.sh）の終了コードが 0 でなければ RuntimeError。結果を受け取ったあとで呼ぶ。"""
    rc = record.get("job_rc")
    if rc != 0:
        raise RuntimeError(f"学習のジョブが失敗した（rc={rc}）。results.txt と out_*/train.log を見ること")


def run_session(a: argparse.Namespace) -> None:
    ledger = Path(vast.LEDGER)
    spent = phase_check(ledger, since_ts=a.since, cap=a.cap, max_price=a.max_price, est_hours=a.est_hours,
                        phase=a.phase)
    _log(f"{a.phase} spent so far {spent:.4f}; total ledger {vast.cost_so_far(ledger):.4f}")
    cfgs = [TrainConfig(**c) for c in json.loads(Path(a.configs).read_text(encoding="utf-8"))]
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    (out / "job.sh").write_text(job_script(cfgs, threads=a.threads), encoding="utf-8")
    token = secrets.token_hex(16)
    client = CpuOfferClient(vast.VastClient(), min_cores=a.min_cores, min_ram_mb=a.min_ram_gb * 1000, log=_log)
    t0 = time.time()
    record = {"configs": [c.__dict__ for c in cfgs], "started": t0}
    try:
        with vast.session(None, IMAGE, a.max_price, client=client, est_hours=a.est_hours,
                          create_opts=create_opts(token, a.disk_gb)) as inst:
            record["instance_id"] = inst.id
            record["offer"] = client.chosen
            _log(f"instance {inst.id} dph={inst.dph:.4f} deadline in {inst.deadline_at - time.time():.0f}s")
            urls = vast.wait_endpoint(client, inst, [CTL_PORT], max_wait=1800)
            remote = TrainRemote(urls[CTL_PORT], token, deadline_at=inst.deadline_at)
            remote.wait_up(max_wait=1200)
            _log("control server up")
            for src, name in ((a.bundle, "bundle.tar.gz"), (a.data, "data.tar.gz"), (out / "job.sh", "job.sh")):
                t = time.time()
                remote.put(Path(src), name)
                _log(f"uploaded {name} ({os.path.getsize(src) / 1e6:.1f} MB, {time.time() - t:.0f}s)")
            remote.run("job.sh")
            _log("job started")
            st = remote.wait_done(poll=30, log=lambda s: _log({k: s.get(k) for k in ("phase", "rc")}
                                                              | {"tail": (s.get("log_tail") or "")[-300:]}))
            record["job_rc"] = st["rc"]
            (out / "run.log").write_text(st.get("log_tail", ""), encoding="utf-8")
            remote.get("outputs.sha256", out / "outputs.sha256")
            for ln in (out / "outputs.sha256").read_text().splitlines():
                digest, name = ln.split()
                remote.get(name, out / name, sha256=digest)
                _log(f"downloaded {name}")
            check_job_rc(record)
    finally:
        record["wall_s"] = time.time() - t0
        try:
            record["phase"] = a.phase
            record["phase_spent_after"] = phase_check(ledger, since_ts=a.since, cap=1e9, max_price=0, est_hours=0)
            record["instances_after"] = [i.get("id") for i in vast.VastClient().list_instances()]
        except Exception as e:  # 記録は best effort（破棄そのものは session のワーカーが行う）
            record["post_check_error"] = repr(e)
        (out / "session.json").write_text(json.dumps(record, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        _log(record)


def main(argv: list[str] | None = None) -> None:
    ap = argparse.ArgumentParser(prog="keihan-train-remote")
    ap.add_argument("--bundle", required=True, help="bin/ lib/ res/ を含む tar.gz")
    ap.add_argument("--data", required=True, help="学習データと辞書を含む tar.gz")
    ap.add_argument("--configs", required=True, help="TrainConfig の JSON 配列")
    ap.add_argument("--out", required=True)
    ap.add_argument("--max-price", type=float, default=0.6, help="ストレージ込みの上限 US$/h")
    ap.add_argument("--est-hours", type=float, default=2.0)
    ap.add_argument("--cap", type=float, default=E2_CAP, help="この段階（--phase）全体の上限 US$")
    ap.add_argument("--phase", default="E2", help="台帳の支出を数える段階の名前（記録用）")
    ap.add_argument("--since", type=float, default=E2_SINCE, help="この段階の開始時刻（UNIX 秒）。これ以降の台帳の行を数える")
    ap.add_argument("--min-cores", type=float, default=16)
    ap.add_argument("--min-ram-gb", type=float, default=48)
    ap.add_argument("--disk-gb", type=int, default=40)
    ap.add_argument("--threads", type=int, default=6, help="設定ごとの lattice_builder_threads")
    run_session(ap.parse_args(argv))


if __name__ == "__main__":
    main(sys.argv[1:])
