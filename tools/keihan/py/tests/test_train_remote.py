# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
import json
import subprocess

import pytest

from keihan_tools.train_remote import (TrainConfig, job_script, phase_check, rank_offers)


def _offer(i, cpu, cores=32, ram=64000, dph=0.2, stor=0.2, rel=0.99, up=500, down=500, ghz=4.0):
    return {"id": i, "cpu_name": cpu, "cpu_cores_effective": cores, "cpu_ram": ram, "dph_total": dph,
            "storage_cost": stor, "reliability2": rel, "inet_up": up, "inet_down": down, "cpu_ghz": ghz}


def test_rank_offers_prefers_fast_cpus_then_price():
    offers = [
        _offer(1, "Xeon® E5-2680 v4", dph=0.10),  # 古い Xeon は除外
        _offer(2, "AMD Ryzen 9 5950X 16-Core Processor", dph=0.30),
        _offer(3, "AMD EPYC 7B13 64-Core Processor", dph=0.15),
        _offer(4, "AMD Ryzen 9 9950X 16-Core Processor", dph=0.25),
        _offer(5, "AMD Ryzen 9 7950X 16-Core Processor", cores=8, dph=0.05),  # コア不足
        _offer(6, "13th Gen Core™ i9-13900K", ram=16000, dph=0.05),  # メモリ不足
    ]
    ranked = rank_offers(offers, min_cores=16, min_ram_mb=48000, disk_gb=40, max_dph=0.5)
    assert [o["id"] for o in ranked] == [3, 4, 2]
    assert all("effective_dph" in o for o in ranked)


def test_rank_offers_respects_max_effective_price():
    offers = [_offer(1, "AMD Ryzen 9 5950X", dph=0.45, stor=1.0)]  # 0.45 + 1.0*40/720 = 0.506
    assert rank_offers(offers, min_cores=16, min_ram_mb=48000, disk_gb=40, max_dph=0.5) == []


def test_phase_check(tmp_path):
    led = tmp_path / "ledger.jsonl"
    led.write_text(json.dumps({"ts": 100.0, "cost": 0.8}) + "\n" + json.dumps({"ts": 2000.0, "cost": 1.0}) + "\n")
    # E2 の開始以降（ts >= 1000）の支出 1.0 + 見積もり 0.5*4 = 3.0 <= 8
    phase_check(led, since_ts=1000.0, cap=8.0, max_price=0.5, est_hours=4)
    with pytest.raises(RuntimeError, match="E2"):
        phase_check(led, since_ts=1000.0, cap=8.0, max_price=2.0, est_hours=4)  # 1.0 + 8.0 > 8


def test_job_script_runs_each_config_and_is_valid_bash(tmp_path):
    cfgs = [TrainConfig("a", "train.mcorpus", r=1.0, c=0.01), TrainConfig("b", "train.mcorpus", r=0.5, c=0.1,
                                                                          dictionary="dic_keep.ltsv")]
    s = job_script(cfgs, threads=6)
    p = tmp_path / "job.sh"
    p.write_text(s)
    subprocess.run(["bash", "-n", str(p)], check=True)
    assert "--ja_accent_system=keihan" in s
    assert "--ja_accent_optimizer_arow_fobos_r=1.0" in s and "--ja_accent_optimizer_arow_fobos_c=0.01" in s
    assert "--ja_accent_optimizer_arow_fobos_r=0.5" in s and "--ja_accent_optimizer_arow_fobos_c=0.1" in s
    assert "--dictionary=dic_keep.ltsv,symbols.ltsv" in s
    assert "--lattice_builder_threads=6" in s
    assert "LD_LIBRARY_PATH" in s
    assert s.count("--ja_accent_system=keihan") == 2 and s.count("run_cfg ") == 2


def test_train_remote_imports_the_in_tree_vast_module():
    """vast は同じパッケージの keihan_tools.vast を普通に import する（KEIHAN_VAST_SRC での読み込みは廃止）。"""
    from pathlib import Path

    from keihan_tools import train_remote, vast

    assert train_remote.vast is vast
    assert not hasattr(train_remote, "load_vast")
    root = Path(__file__).resolve().parents[4]
    for p in (Path(train_remote.__file__), root / "tools/keihan/train_keihan.sh", root / "docs/keihan/training.md"):
        assert "KEIHAN_VAST_SRC" not in p.read_text(encoding="utf-8"), p


def _fake_bundle(tmp_path, fail_name):
    import tarfile

    b = tmp_path / "b"
    (b / "bin" / "mecari_train_main.runfiles").mkdir(parents=True)
    (b / "lib").mkdir()
    (b / "res").mkdir()
    exe = b / "bin" / "mecari_train_main"
    exe.write_text(f"#!/bin/bash\ncase \"$*\" in *out/{fail_name}/*) exit 3;; esac\necho ok\n")
    exe.chmod(0o755)
    d = tmp_path / "d"
    d.mkdir()
    (d / "train.mcorpus").write_text("x\n")
    work = tmp_path / "w"
    work.mkdir()
    with tarfile.open(work / "bundle.tar.gz", "w:gz") as t:
        t.add(b, arcname=".")
    with tarfile.open(work / "data.tar.gz", "w:gz") as t:
        t.add(d, arcname=".")
    return work


def test_job_exits_nonzero_when_any_config_fails(tmp_path):
    cfgs = [TrainConfig("a", "train.mcorpus"), TrainConfig("b", "train.mcorpus")]
    work = _fake_bundle(tmp_path, "b")
    (work / "job.sh").write_text(job_script(cfgs, threads=1))
    r = subprocess.run(["bash", str(work / "job.sh")], capture_output=True, text=True)
    assert r.returncode != 0
    res = (work / "results.txt").read_text()
    assert "a rc=0" in res and "b rc=3" in res
    assert (work / "out_a.tar.gz").exists() and (work / "outputs.sha256").exists()  # 失敗しても結果は回収できる


def test_job_exits_zero_when_all_configs_succeed(tmp_path):
    work = _fake_bundle(tmp_path, "none")
    (work / "job.sh").write_text(job_script([TrainConfig("a", "train.mcorpus")], threads=1))
    assert subprocess.run(["bash", str(work / "job.sh")], capture_output=True).returncode == 0


def test_check_job_rc_raises_on_failure():
    from keihan_tools.train_remote import check_job_rc

    check_job_rc({"job_rc": 0})
    with pytest.raises(RuntimeError, match="rc=1"):
        check_job_rc({"job_rc": 1})
    with pytest.raises(RuntimeError):
        check_job_rc({})


def test_phase_check_uses_given_phase_name(tmp_path):
    led = tmp_path / "l.jsonl"
    led.write_text(json.dumps({"instance_id": 1, "cost": 2.5, "destroyed": True, "ts": 100.0}) + "\n")
    with pytest.raises(RuntimeError, match="E2b"):
        phase_check(led, since_ts=50.0, cap=3.0, max_price=0.5, est_hours=2, phase="E2b")
