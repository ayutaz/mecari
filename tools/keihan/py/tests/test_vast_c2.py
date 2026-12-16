# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""C2 で追加した vast の機能: オファー条件・作成オプションの受け渡し、公開ポートの取得。"""
import pytest

from keihan_tools import vast


class Client:
    """find_offer / create_instance に渡された引数を記録する偽クライアント。"""

    def __init__(self, infos=None):
        self.instances, self.destroyed, self.calls = [], [], {}
        self.infos = list(infos or [])

    def find_offer(self, gpu, max_price, **kw):
        self.calls["find_offer"] = (gpu, max_price, kw)
        return {"id": 7, "dph_total": max_price}

    def create_instance(self, offer_id, image, label=None, **kw):
        self.calls["create_instance"] = (offer_id, image, label, kw)
        self.instances.append({"id": 99, "label": label})
        return 99

    def instance_info(self, iid):
        return self.infos.pop(0) if self.infos else {}

    def list_instances(self):
        return list(self.instances)

    def destroy_instance(self, iid):
        self.destroyed.append(iid)
        self.instances = [i for i in self.instances if i["id"] != iid]

    def billed_cost(self, iid):
        return 0.1


@pytest.fixture(autouse=True)
def fast(monkeypatch):
    monkeypatch.setattr(vast, "ORPHAN_WAIT_S", 0.0)
    monkeypatch.setattr(vast, "DESTROY_WAIT_S", 0.0)
    monkeypatch.setattr(vast, "_LEDGER_FAILED", set())


def test_session_passes_offer_filters_and_create_opts(tmp_path):
    c = Client()
    filters = {"gpu_ram": {"gte": 79000}}
    opts = {"env": {"-p 8000:8000": "1"}, "onstart": "echo hi", "disk": 260, "runtype": "ssh_direc ssh_proxy"}
    with vast.session(["A100 PCIE", "A100 SXM4"], "img", 1.2, client=c, ledger=tmp_path / "l.jsonl",
                      est_hours=1, offer_filters=filters, create_opts=opts) as inst:
        assert inst.id == 99
    assert c.calls["find_offer"] == (["A100 PCIE", "A100 SXM4"], 1.2, {"extra": filters, "disk_gb": 260})
    assert c.calls["create_instance"][3] == opts
    assert c.destroyed == [99]


def test_session_without_extras_keeps_old_call_shape(tmp_path):
    c = Client()
    with vast.session("RTX_4090", "img", 0.5, client=c, ledger=tmp_path / "l.jsonl", est_hours=1):
        pass
    assert c.calls["find_offer"][2] == {} and c.calls["create_instance"][3] == {}


def test_find_offer_query_uses_gpu_list_and_extra(monkeypatch):
    sent = {}
    cl = vast.VastClient(api_key="k")

    def fake_req(method, path, **kw):
        sent.update(method=method, path=path, body=kw.get("json"))
        return {"offers": [{"id": 1, "dph_total": 0.4}]}

    monkeypatch.setattr(cl, "_req", fake_req)
    cl.find_offer(["A100 PCIE", "A100_SXM4"], 1.3, extra={"gpu_ram": {"gte": 79000}})
    q = sent["body"]
    assert q["gpu_name"] == {"in": ["A100 PCIE", "A100 SXM4"]}
    assert q["gpu_ram"] == {"gte": 79000} and q["dph_total"] == {"lte": 1.3}
    cl.find_offer("RTX_4090", 0.5)
    assert sent["body"]["gpu_name"] == {"eq": "RTX 4090"}


def test_create_instance_body_carries_env_onstart(monkeypatch):
    sent = {}
    cl = vast.VastClient(api_key="k")

    def fake_req(method, path, **kw):
        sent.update(method=method, path=path, body=kw.get("json"))
        return {"new_contract": 5}

    monkeypatch.setattr(cl, "_req", fake_req)
    assert cl.create_instance(3, "img", "lab", env={"-p 8001:8001": "1"}, onstart="x", disk=260,
                              runtype="ssh_direc ssh_proxy") == 5
    b = sent["body"]
    assert sent["path"] == "/asks/3/" and b["client_id"] == "me"
    assert b["env"] == {"-p 8001:8001": "1"} and b["onstart"] == "x" and b["disk"] == 260
    assert b["runtype"] == "ssh_direc ssh_proxy" and b["label"] == "lab"


def test_endpoint_from_instance_info():
    info = {"public_ipaddr": " 1.2.3.4\n", "ports": {"8001/tcp": [{"HostIp": "0.0.0.0", "HostPort": "40001"}]}}
    assert vast.endpoint(info, 8001) == "http://1.2.3.4:40001"
    assert vast.endpoint(info, 8000) is None
    assert vast.endpoint({"ports": None}, 8001) is None


def test_wait_endpoint_polls_until_running():
    infos = [
        {"actual_status": "loading"},
        {"actual_status": "running", "public_ipaddr": "1.2.3.4", "ports": {}},
        {"actual_status": "running", "public_ipaddr": "1.2.3.4",
         "ports": {"8001/tcp": [{"HostPort": "5"}], "8000/tcp": [{"HostPort": "6"}]}},
    ]
    c = Client(infos)
    inst = vast.Instance(id=99, dph=1.0, deadline_at=10_000.0)
    t = [0.0]
    got = vast.wait_endpoint(c, inst, [8001, 8000], poll=1, sleep=lambda s: t.__setitem__(0, t[0] + s),
                             now=lambda: t[0])
    assert got == {8001: "http://1.2.3.4:5", 8000: "http://1.2.3.4:6"}


def test_wait_endpoint_stops_at_deadline():
    c = Client([{"actual_status": "loading"}] * 100)
    inst = vast.Instance(id=99, dph=1.0, deadline_at=5.0)
    t = [0.0]
    with pytest.raises(vast.BudgetExceeded):
        vast.wait_endpoint(c, inst, [8001], poll=2, sleep=lambda s: t.__setitem__(0, t[0] + s), now=lambda: t[0])


def test_wait_endpoint_fails_fast_on_exited_instance():
    c = Client([{"actual_status": "exited", "status_msg": "image pull failed"}])
    inst = vast.Instance(id=99, dph=1.0, deadline_at=10_000.0)
    with pytest.raises(RuntimeError, match="image pull failed"):
        vast.wait_endpoint(c, inst, [8001], poll=1, sleep=lambda s: None, now=lambda: 0.0)


def test_wait_endpoint_fails_when_vast_stops_the_instance():
    c = Client([{"actual_status": "loading", "intended_status": "stopped", "status_msg": "pull timeout"}])
    inst = vast.Instance(id=99, dph=1.0, deadline_at=10_000.0)
    with pytest.raises(RuntimeError, match="pull timeout"):
        vast.wait_endpoint(c, inst, [8001], poll=1, sleep=lambda s: None, now=lambda: 0.0)


def test_wait_endpoint_gives_up_after_max_wait():
    c = Client([{"actual_status": "loading", "intended_status": "running"}] * 100)
    inst = vast.Instance(id=99, dph=1.0, deadline_at=10_000.0)
    t = [0.0]
    with pytest.raises(TimeoutError):
        vast.wait_endpoint(c, inst, [8001], poll=5, max_wait=20, sleep=lambda s: t.__setitem__(0, t[0] + s),
                           now=lambda: t[0])
