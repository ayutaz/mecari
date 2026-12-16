# Copyright 2026 The Mecari Keihan fork contributors.
# SPDX-License-Identifier: Apache-2.0
"""vast.ai の起動・破棄と費用台帳。API キーは実行時に VAST_API_KEY か KEIHAN_DOTENV（.env のパス）から読み、
表示しない（既定のパスは持たない）。

予算は計 US$20。破棄時に台帳へ 1 行追記し、累計 + 見積もり > 上限 なら起動しない。
公開の入口は `session()`（with 文）だけ（単体 launch は廃止: 返却前の中断で担当不在になるため）。
台帳へ書けなかった行は `<台帳>.PENDING` に退避し、それが残る間は起動を拒否する。

所有権: 破棄と台帳記録は非 daemon のワーカースレッド `_Reaper` だけが行う（KeyboardInterrupt は
メインスレッドにしか届かないので中断されない）。ワーカーはインスタンス作成「前」に起動しておき、
- create 開始直前に `recover`（ラベル一致の孤児回収）を設定する = 作成直後から既定の担当はワーカー
- session では作成後 `adopt(inst)`（単一代入）で本体インスタンスも同じワーカーの担当になる
メインスレッドは終了通知と join（割り込みは保持して最後に再送出）しかしない。各 id の担当は常に 1 つ。

信号（メインスレッドで session を使うとき）: session の間は SIGINT・SIGTERM・SIGHUP を `_SignalGuard` が受ける。
with 本体の実行中の最初の 1 回は例外（SIGINT は KeyboardInterrupt、SIGTERM・SIGHUP は `Terminated`。終了コード
128+信号番号の SystemExit）にして with を抜けさせ、後始末に入る。後始末の間と 2 回目以降の信号は送出せずに記録だけし、
破棄と台帳記録が終わってから伝える（既定の SIGTERM の動作でプロセスが即座に終わったり、2 回目の Ctrl-C でワーカーの
破棄の途中でインタプリタが終わったりして、課金中のインスタンスが残るのを防ぐ）。SIGKILL は受けられないので、
その場合は vast.ai のコンソールで keihan- のラベルのインスタンスを確かめて破棄する。
"""
from __future__ import annotations

import json
import os
import signal
import sys
import threading
import time
import uuid
from contextlib import contextmanager
from dataclasses import dataclass, field
from pathlib import Path

BUDGET_USD = 20.0
SAFETY_MARGIN_S = 300.0  # ストレージ課金・ブロッキング呼び出し分の余裕
BUDGET_FRACTION = 0.9
ORPHAN_WAIT_S = 3.0
DESTROY_WAIT_S = 5.0
REAPER_POLL_S = 0.5  # adopt 後に期限を拾うまでの最大遅れ
# 費用の台帳。KEIHAN_VAST_LEDGER で差し替える（既定は作業ディレクトリ。個人の情報は含まない）
LEDGER = Path(os.environ.get("KEIHAN_VAST_LEDGER", "/root/keihan-work/vast_costs.jsonl"))
API ="https://console.vast.ai/api/v0"


class BudgetExceeded(RuntimeError):
    pass


class DestroyFailed(RuntimeError):
    pass


class LedgerError(RuntimeError):
    pass


class Terminated(SystemExit):
    """session 中に SIGTERM・SIGHUP を受けた。後始末（破棄と台帳記録）の後に送出し、終了コードは 128+信号番号。"""

    def __init__(self, signum: int):
        super().__init__(128 + int(signum))
        self.signum = int(signum)


GUARDED_SIGNALS = tuple(getattr(signal, n) for n in ("SIGINT", "SIGTERM", "SIGHUP") if hasattr(signal, n))


def _signal_exception(signum: int) -> BaseException:
    return KeyboardInterrupt() if signum == signal.SIGINT else Terminated(signum)


class _SignalGuard:
    """session の間の SIGINT・SIGTERM・SIGHUP の受け手（モジュールの説明を参照）。メインスレッド以外では何もしない
    （Python の信号ハンドラはメインスレッドでしか設定・実行されない）。無視（SIG_IGN）に設定された信号はそのまま。"""

    def __init__(self):
        self._previous: dict = {}
        self.deferring = False
        self.pending: list[int] = []
        self.on_first = None  # 最初の信号で呼ぶ（session はワーカーの stop を渡し、with の巻き戻しを待たずに破棄を始める）

    def install(self) -> None:
        if threading.current_thread() is not threading.main_thread():
            return
        for s in GUARDED_SIGNALS:
            prev = signal.getsignal(s)
            if prev == signal.SIG_IGN:
                continue
            self._previous[s] = prev
            signal.signal(s, self._handle)

    def _handle(self, signum, frame) -> None:
        if self.deferring:
            self.pending.append(signum)
            try:
                print(f"vast: signal {signum} received during instance cleanup; it is held until the instance "
                      f"is destroyed and its cost recorded", file=sys.stderr, flush=True)
            except Exception:
                pass
            return
        self.deferring = True  # 以後の信号は記録だけ（with を抜ける途中・後始末の途中で割り込まない）
        if self.on_first is not None:
            try:
                self.on_first()  # 本体の巻き戻し（スレッドプールの終了待ちなど）が長くても、破棄はすぐ始まる
            except Exception:
                pass
        raise _signal_exception(signum)

    def defer(self) -> None:
        self.deferring = True

    def take_pending(self) -> list[BaseException]:
        out = [_signal_exception(s) for s in self.pending]
        self.pending.clear()
        return out

    def restore(self) -> None:
        for s, prev in self._previous.items():
            signal.signal(s, prev if prev is not None else signal.SIG_DFL)
        self._previous.clear()


@dataclass
class Instance:
    id: int
    dph: float  # 起動時の時間単価（USD/h）
    started: float = field(default_factory=time.time)
    info: dict = field(default_factory=dict)
    deadline_at: float | None = None  # session が設定する epoch 秒。HTTP タイムアウト上限に使う


_LEDGER_FAILED: set[str] = set()  # このプロセスで台帳書き込みに失敗した台帳パス（再起動まで起動拒否）


def _latch_key(ledger: Path) -> str:
    """symlink 経由・相対パス（その時点の cwd で解決）でも同じファイルなら同じキーになる。"""
    return os.path.realpath(os.fspath(ledger))


def pending_marker(ledger: Path) -> Path:
    """台帳への追記に失敗した行の退避先。存在する間は起動を拒否する。"""
    ledger = Path(ledger)
    return ledger.with_name(ledger.name + ".PENDING")


def cost_so_far(ledger: Path = LEDGER) -> float:
    """台帳の合計。過小計上を避けるため、未反映の行（PENDING マーカー）がある、または読めない行がある
    場合は LedgerError（session も起動しない）。"""
    ledger = Path(ledger)
    marker = pending_marker(ledger)
    if marker.exists():
        raise LedgerError(
            f"ledger has unrecorded cost lines in {marker}; to recover: (1) append to {ledger} only the "
            f"lines of {marker} whose instance_id/ts are not already in {ledger} (a failed fsync may have "
            f"written them already; do not double count), (2) delete {marker}, (3) verify with cost_so_far(). "
            f"Refusing to launch until then."
        )
    if not ledger.exists():
        return 0.0
    total = 0.0
    for n, line in enumerate(ledger.read_text(encoding="utf-8").splitlines(), 1):
        if not line.strip():
            continue
        try:
            total += float(json.loads(line)["cost"])
        except Exception as e:
            raise LedgerError(f"unreadable ledger line {n} in {ledger}; fix it by hand before launching: {e}") from e
    return round(total, 6)


def cost_since(ts: float, ledger: Path = LEDGER) -> float:
    """台帳のうち ts（UNIX 秒）以降に記録された行の合計。段階ごとの上限の確認に使う。
    未反映の行・読めない行があれば cost_so_far と同じく LedgerError。"""
    cost_so_far(ledger)  # PENDING マーカーと読めない行の確認
    ledger = Path(ledger)
    if not ledger.exists():
        return 0.0
    total = 0.0
    for line in ledger.read_text(encoding="utf-8").splitlines():
        if line.strip():
            d = json.loads(line)
            if float(d.get("ts", 0)) >= ts:
                total += float(d["cost"])
    return round(total, 6)


def effective_dph(offer: dict, disk_gb: float | None) -> float:
    """ストレージ込みの 1 時間あたり単価。offer の dph_total には確保したディスクの料金が入っていない
    （storage_cost は 1GB・1 か月あたり）。実際の請求（dph_total 1.064/h、260GB で約 1.39〜1.42/h）に合わせる。"""
    dph = float(offer["dph_total"])
    if disk_gb and offer.get("storage_cost") is not None:
        dph += float(offer["storage_cost"]) * float(disk_gb) / (30 * 24)
    return dph


def _ledger_line(instance_id: int, cost: float, destroyed: bool) -> str:
    """台帳 1 行（改行なし）。書き込み失敗時に手で追記できるよう、この文字列をそのまま表示する。"""
    return json.dumps({"instance_id": instance_id, "cost": cost, "destroyed": destroyed, "ts": time.time()})


def _append_line(path: Path, line: str) -> None:
    """1 行追記して fsync。通常は 1 回の os.write。短い書き込みは残りを書き足し、0 バイトなら OSError。"""
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    data = (line + "\n").encode()
    fd = os.open(path, os.O_WRONLY | os.O_APPEND | os.O_CREAT, 0o644)
    try:
        while data:
            n = os.write(fd, data)
            if not n or n < 0:
                raise OSError(f"write made no progress ({len(data)} bytes left) in {path}")
            data = data[n:]
        os.fsync(fd)
    finally:
        os.close(fd)


def _record(
    ledger: Path, instance_id: int | None = None, cost: float | None = None, destroyed: bool = True, *,
    line: str | None = None,
) -> None:
    """台帳へ 1 行追記する。"""
    _append_line(ledger, line if line is not None else _ledger_line(instance_id, cost, destroyed))


def _api_key_from_environment() -> str:
    """環境変数 VAST_API_KEY、無ければ KEIHAN_DOTENV（VAST_API_KEY を書いた .env のパス）から読む。既定のパスは
    持たない。どちらも無い・ファイルが無い・キーが無いときは、何を設定すればよいかを書いた RuntimeError（キーは表示しない）。"""
    key = os.environ.get("VAST_API_KEY")
    if key:
        return key
    path = os.environ.get("KEIHAN_DOTENV")
    if not path:
        raise RuntimeError(
            "vast.ai API key not configured: set VAST_API_KEY, or KEIHAN_DOTENV to the path of a .env file "
            "that defines VAST_API_KEY (or pass api_key=)"
        )
    if not Path(path).is_file():
        raise RuntimeError(f"KEIHAN_DOTENV points to {path}, which is not a file; it must define VAST_API_KEY")
    from dotenv import dotenv_values

    key = dotenv_values(path).get("VAST_API_KEY")
    if not key:
        raise RuntimeError(f"VAST_API_KEY is not defined in KEIHAN_DOTENV ({path})")
    return key


class VastClient:
    """vast.ai REST API の薄いラッパ。キーは引数、VAST_API_KEY、KEIHAN_DOTENV（.env のパス）の順に探す。"""

    def __init__(self, api_key: str | None = None):
        self._key = api_key if api_key else _api_key_from_environment()

    def _req(self, method: str, path: str, **kw):
        import requests

        r = requests.request(
            method, API + path, headers={"Authorization": f"Bearer {self._key}"}, timeout=60, **kw
        )
        r.raise_for_status()
        return r.json() if r.content else {}

    def credit(self) -> float:
        return float(self._req("GET", "/users/current/").get("credit", 0.0))

    def list_instances(self) -> list[dict]:
        return self._req("GET", "/instances/").get("instances", [])

    def find_offer(self, gpu, max_price: float, extra: dict | None = None, disk_gb: float | None = None) -> dict:
        """gpu は名前 1 つか名前のリスト。extra は vast の検索条件（gpu_ram, inet_down など）を追加・上書きする。
        disk_gb を渡すと、ストレージ込みの実効単価（effective_dph）で max_price 以下のうち一番安いものを選び、
        offer["effective_dph"] に入れて返す。"""
        names = [g.replace("_", " ") for g in gpu] if isinstance(gpu, (list, tuple)) else gpu.replace("_", " ")
        q = {
            "gpu_name": {"in": names} if isinstance(names, list) else {"eq": names},
            "dph_total": {"lte": max_price},
            "rentable": {"eq": True},
            "verified": {"eq": True},
            "order": [["dph_total", "asc"]],
            "type": "on-demand",
            "limit": 64,
        }
        if extra:
            q.update(extra)
        offers = self._req("POST", "/bundles/", json=q).get("offers", [])
        for o in offers:
            o["effective_dph"] = effective_dph(o, disk_gb)
        offers = sorted((o for o in offers if o["effective_dph"] <= max_price), key=lambda o: o["effective_dph"])
        if not offers:
            raise RuntimeError(f"no offer for {gpu} <= {max_price}/h (including storage for {disk_gb} GB)")
        return offers[0]

    def create_instance(
        self, offer_id: int, image: str, label: str | None = None, *, env: dict | None = None,
        onstart: str | None = None, disk: int = 100, runtype: str = "ssh",
    ) -> int:
        """env には vast の書式でポート公開（{"-p 8000:8000": "1"}）も入れる。onstart は起動時に実行される。"""
        body = {"client_id": "me", "image": image, "disk": disk, "runtype": runtype, "label": label}
        if env:
            body["env"] = env
        if onstart:
            body["onstart"] = onstart
        return int(self._req("PUT", f"/asks/{offer_id}/", json=body)["new_contract"])

    def instance_info(self, iid: int) -> dict:
        return self._req("GET", f"/instances/{iid}/").get("instances", {})

    def destroy_instance(self, iid: int) -> None:
        self._req("DELETE", f"/instances/{iid}/")

    def billed_cost(self, iid: int) -> float:
        info = self.instance_info(iid)
        return float(info["total_cost"]) if "total_cost" in info else float(info["dph_total"]) * (
            (time.time() - float(info["start_date"])) / 3600
        )


def deadline_seconds(dph: float, est_hours: float, ledger: Path = LEDGER) -> float:
    """min(est_hours, 残予算*0.9/dph) から安全マージンを引いた秒数（下限 0）。"""
    remaining = max(0.0, BUDGET_USD - cost_so_far(ledger))
    cap = remaining * BUDGET_FRACTION / dph * 3600 if dph > 0 else est_hours * 3600
    return max(0.0, min(est_hours * 3600, cap) - SAFETY_MARGIN_S)


def _find_orphans(client, before: set, label: str, sleep, tries: int = 3):
    """自分のラベルの新規インスタンス id。一覧取得不能・0 件でも黙らない。"""
    last: Exception | None = None
    listed = False
    for attempt in range(tries):
        try:
            found = [i["id"] for i in client.list_instances() if i["id"] not in before and i.get("label") == label]
            listed = True
            if found:
                return found
        except Exception as e:
            last = e
        if attempt < tries - 1:
            sleep(ORPHAN_WAIT_S)
    if not listed:
        raise RuntimeError(
            f"possible orphan: could not list instances after create failure; check the vast.ai console "
            f"for an instance labelled {label} and destroy it ({last})"
        )
    return []


def _precheck(max_price: float, est_hours: float, ledger: Path) -> None:
    """見積もり = max_price * est_hours。累計と合わせて上限超え、または期限 0 以下なら起動しない。"""
    if _latch_key(ledger) in _LEDGER_FAILED:
        raise LedgerError(
            f"a cost line could not be written to {ledger} earlier in this process, so its total is not "
            f"trustworthy: recover the ledger by hand (see the printed line / {pending_marker(ledger)}), "
            f"then restart the process before launching again."
        )
    estimate = max_price * est_hours
    spent = cost_so_far(ledger)
    if spent + estimate > BUDGET_USD:
        raise BudgetExceeded(f"spent {spent:.2f} + estimate {estimate:.2f} > {BUDGET_USD:.2f}")
    if deadline_seconds(max_price, est_hours, ledger) <= 0:
        raise BudgetExceeded("deadline would be <= 0 (est_hours too small or budget nearly spent)")


def _create(
    w: "_Reaper", gpu, image: str, max_price: float, *, client, ledger: Path, est_hours: float,
    offer_filters: dict | None = None, create_opts: dict | None = None,
) -> Instance:
    """起動済みワーカー w の下でインスタンスを作る。create 直前に w.recover を立てるので、以降どこで
    中断されても（メインで何もしなくても）ワーカーがラベル一致の新規分を破棄・記録する。
    成功時は必ず w.adopt(inst)（単一代入で所有権移転）してから recover を下ろす。担当の無い瞬間は無い。"""
    before = {i["id"] for i in client.list_instances()}
    if before:
        raise RuntimeError(f"instances still exist, destroy them first: ids={sorted(before)}")
    disk = (create_opts or {}).get("disk")
    offer = client.find_offer(gpu, max_price, **({"extra": offer_filters} if offer_filters else {}),
                              **({"disk_gb": disk} if disk else {}))
    dph = float(offer.get("effective_dph", offer.get("dph_total", max_price)))  # ストレージ込みの単価で期限を決める
    label = f"keihan-{uuid.uuid4().hex}"
    w.recover = (before, label, dph)
    iid = client.create_instance(offer["id"], image, label, **(create_opts or {}))
    inst = Instance(id=iid, dph=dph)
    inst.deadline_at = time.time() + deadline_seconds(dph, est_hours, ledger)
    w.adopt(inst)
    w.recover = None  # adopt 済み: 以後の担当はワーカーのみ（下ろし損ねても回収側は adopt 済み id を除外）
    return inst


def _settle(w: "_Reaper", exc: BaseException | None, guard: _SignalGuard | None = None) -> None:
    """メインスレッド側の後始末: 終了通知と join だけ。join 中の割り込みは保持する（guard が記録した信号も、
    join の後で割り込みとして扱う）。
    送出の優先順:
      1. ワーカーの失敗（DestroyFailed / LedgerError / possible orphan）。割り込みは note に残す
      2. 期限到来の BudgetExceeded。割り込みは note に残す
      3. 保持した割り込み（呼び出し元の例外は __context__ に残る）。ただし呼び出し元の例外自体が
         KeyboardInterrupt なら、それをそのまま伝えて追加の割り込み数を note に残す
      4. 呼び出し元の例外（このとき本関数は何も送出せず戻る）
    1・2 が無いときワーカーの後始末は成功している（"cleanup completed" の note はこの場合のみ付く）。"""
    interrupts: list[BaseException] = []
    while not w.done.is_set():
        try:
            w.stop()
        except BaseException as e:
            interrupts.append(e)
    while w.is_alive():
        try:
            w.join()
        except BaseException as e:
            interrupts.append(e)
    if guard is not None:
        interrupts.extend(guard.take_pending())
    if exc is not None:
        for n in w.notes:
            exc.add_note(n)
    primary: BaseException | None = w.error
    if primary is None and w.deadline_hit:
        primary = BudgetExceeded(f"deadline reached; instance {w.inst.id} was destroyed by the watchdog")
    if primary is not None:
        if primary is not w.error:
            state = "cleanup completed: the instance was destroyed"
        elif isinstance(primary, LedgerError):  # _reap は破棄失敗を優先するので、これは全件破棄済み
            state = "instance destroyed; ledger NOT updated - see this error"
        else:
            state = "cleanup FAILED - an instance may still be billing; see this error"
        for i in interrupts:
            primary.add_note(f"{type(i).__name__} received while waiting for vast cleanup ({state})")
        raise primary
    if interrupts:
        if isinstance(exc, (KeyboardInterrupt, Terminated)):  # 既に割り込み・信号で抜けている途中なら、それをそのまま伝える
            exc.add_note(f"{len(interrupts)} more interrupt(s) while waiting for vast cleanup (cleanup completed)")
            return
        interrupts[0].add_note("received while waiting for vast cleanup; cleanup completed before re-raising")
        raise interrupts[0]


def destroy(
    instance: Instance, *, client=None, ledger: Path = LEDGER, retries: int = 3, wait: float | None = None,
    sleep=time.sleep,
) -> None:
    """費用を決めて破棄（リトライ）し、結果にかかわらず台帳へ 1 回記録する。割り込みがあっても破棄を続け、
    記録後に再送出する。費用取得失敗時は dph*max(1h, 経過) を計上。破棄できなければ DestroyFailed。"""
    wait = DESTROY_WAIT_S if wait is None else wait
    cost = instance.dph
    interrupted: BaseException | None = None
    ok = False
    last: BaseException | None = None
    try:
        client = client or VastClient()
        cost = instance.dph * max(1.0, (time.time() - instance.started) / 3600)
        try:
            cost = float(client.billed_cost(instance.id))
        except Exception:
            pass
        except BaseException as e:  # KeyboardInterrupt 等でも破棄は続行する
            interrupted = interrupted or e
        for attempt in range(retries):
            try:
                client.destroy_instance(instance.id)
                ok = True
                break
            except Exception as e:
                last = e
            except BaseException as e:
                interrupted = interrupted or e
                last = e
            if attempt < retries - 1:
                try:
                    sleep(wait)
                except BaseException as e:
                    interrupted = interrupted or e
    finally:
        line = _ledger_line(instance.id, cost, ok)
        ledger_err: BaseException | None = None
        how = ""
        try:
            _record(ledger, line=line)
        except BaseException as e:  # 記録できなくても金額は必ず人に見せ、次回の起動を止める
            _LEDGER_FAILED.add(_latch_key(ledger))  # マーカーも書けない場合でもこのプロセスでは起動しない
            ledger_err = e
            marker = pending_marker(ledger)
            try:
                _append_line(marker, line)
                how = f"; launches are blocked until you append it and then delete {marker}"
            except BaseException as me:
                how = (
                    f"; ALSO could not write {marker} ({me!r}): only this process refuses to launch, "
                    f"so do not launch from another process before recovering"
                )
            try:
                print(
                    f"vast: LEDGER WRITE FAILED ({e!r}); append this exact line to {ledger} by hand{how}:\n{line}",
                    file=sys.stderr, flush=True,
                )
            except Exception:
                pass
    if not ok:
        err = DestroyFailed(
            f"WARNING: instance {instance.id} NOT destroyed and still billing; destroy it manually: {last}"
        )
        if ledger_err is not None:
            err.add_note(f"ledger write also failed; append this exact line to {ledger} by hand{how}: {line}")
            raise err from ledger_err
        raise err
    if ledger_err is not None:
        raise LedgerError(
            f"instance {instance.id} destroyed but its cost was NOT recorded; "
            f"append this exact line to {ledger} by hand{how}: {line}"
        ) from ledger_err
    if interrupted is not None:
        raise interrupted


class _Reaper(threading.Thread):
    """破棄と台帳記録を行う唯一の場所。KeyboardInterrupt はメインスレッドにしか届かないので中断されない。
    インスタンス作成前に起動する。done（終了通知）・adopt 済みインスタンスの期限・作成元スレッドの終了
    のいずれかで、adopt 済みインスタンスの破棄と recover（ラベル一致の孤児回収）を 1 回だけ行う。"""

    def __init__(self, client, ledger: Path, sleep):
        super().__init__(name="vast-reaper", daemon=False)
        self.client, self.ledger, self.sleep = client, ledger, sleep
        self.owner = threading.current_thread()
        self.inst: Instance | None = None  # 代入された瞬間からこのワーカーが唯一の担当
        self.recover: tuple | None = None  # (before_ids, label, dph)
        self.done = threading.Event()
        self._wake = threading.Event()  # adopt / stop で待機を早く切り上げる（取りこぼしても POLL で拾う）
        self.deadline_hit = False
        self.error: BaseException | None = None
        self.notes: list[str] = []

    def adopt(self, inst: Instance) -> None:
        self.inst = inst  # 単一代入 = 所有権移転（途中状態なし）
        self._wake.set()

    def stop(self) -> None:
        self.done.set()
        self._wake.set()

    def run(self):
        while True:
            self._wake.clear()
            if self.done.is_set():
                break
            if not self.owner.is_alive():  # 作成元が後始末せずに終わった（インタプリタ終了を含む）
                break
            inst = self.inst
            wait = REAPER_POLL_S
            if inst is not None and inst.deadline_at is not None:
                left = inst.deadline_at - time.time()
                if left <= 0:
                    self.deadline_hit = True
                    break
                wait = min(wait, left)
            self._wake.wait(wait)
        self._reap()

    def _reap(self):
        errors: list[BaseException] = []
        inst = self.inst
        if inst is not None:
            try:
                destroy(inst, client=self.client, ledger=self.ledger, sleep=self.sleep)
            except BaseException as e:
                errors.append(e)
        if self.recover is not None:
            before, label, dph = self.recover
            try:
                orphans = [
                    o for o in _find_orphans(self.client, before, label, self.sleep)
                    if inst is None or o != inst.id
                ]
                if not orphans and inst is None:
                    self.notes.append(
                        f"possible orphan: no instance with label {label} was found; verify in the console"
                    )
                for oid in orphans:
                    try:
                        destroy(Instance(id=oid, dph=dph), client=self.client, ledger=self.ledger, sleep=self.sleep)
                    except BaseException as e:
                        errors.append(e)
            except BaseException as e:
                errors.append(e)
        if errors:
            # 課金が続く可能性のある失敗（破棄失敗・孤児不明）を、破棄済みで台帳だけ失敗した LedgerError より優先
            self.error = next((e for e in errors if not isinstance(e, LedgerError)), errors[0])
            for extra in errors:
                if extra is not self.error:
                    self.error.add_note(f"also during vast cleanup: {extra!r}")


@contextmanager
def session(
    gpu, image: str, max_price: float, *, client=None, ledger: Path = LEDGER, est_hours: float = 4.0,
    sleep=time.sleep, offer_filters: dict | None = None, create_opts: dict | None = None,
):
    """with 文の外へ出る/例外/期限のいずれでもワーカーが破棄・記録する。期限到来時はメインへ割り込まず、
    インスタンスが消えるので以降の HTTP は失敗する（inst.deadline_at を chat へ渡して送信前に止める）。"""
    client = client or VastClient()
    _precheck(max_price, est_hours, ledger)
    r = _Reaper(client, ledger, sleep)
    guard = _SignalGuard()
    guard.on_first = r.stop
    exc: BaseException | None = None
    try:
        guard.install()  # SIGTERM・SIGHUP・2 回目の Ctrl-C でも後始末を最後まで行う（モジュールの説明）
        r.start()  # インスタンスが存在する前に起動（ここでの中断は何も残さない）
        inst = _create(
            r, gpu, image, max_price, client=client, ledger=ledger, est_hours=est_hours,
            offer_filters=offer_filters, create_opts=create_opts,
        )
        yield inst
    except BaseException as e:
        exc = e
        raise
    finally:
        try:
            guard.defer()  # ここから先の信号は記録だけ（破棄と台帳記録の後で伝える）
        finally:  # defer の直前に信号が来ても後始末を飛ばさない（破棄は on_first で始まっている）
            try:
                _settle(r, exc, guard)
            finally:
                guard.restore()


def endpoint(info: dict, port: int) -> str | None:
    """インスタンス情報から、コンテナの port に対応する公開 URL（http://ip:host_port）を返す。無ければ None。"""
    ip = (info.get("public_ipaddr") or "").strip()
    mapped = (info.get("ports") or {}).get(f"{port}/tcp")
    if not ip or not mapped:
        return None
    return f"http://{ip}:{mapped[0]['HostPort']}"


def wait_endpoint(
    client, inst: Instance, ports, *, poll: float = 10.0, max_wait: float | None = None, sleep=time.sleep,
    now=time.time,
) -> dict:
    """インスタンスが running になり、全ポートの公開先が分かるまで待つ。inst.deadline_at を過ぎたら
    BudgetExceeded、max_wait 秒を過ぎたら TimeoutError、exited / offline になるか vast が止めた
    （intended_status=stopped、イメージ取得失敗など）ら RuntimeError（破棄は session のワーカーが行う）。"""
    last: dict = {}
    give_up = None if max_wait is None else now() + max_wait
    while True:
        if inst.deadline_at is not None and now() >= inst.deadline_at:
            raise BudgetExceeded(f"deadline reached while waiting for instance {inst.id}: {last.get('actual_status')}")
        if give_up is not None and now() >= give_up:
            raise TimeoutError(f"instance {inst.id} not reachable after {max_wait}s: {last.get('actual_status')} "
                               f"{last.get('status_msg')}")
        try:
            last = client.instance_info(inst.id) or {}
        except Exception as e:  # 一時的な API 失敗は待つ
            last = {"error": repr(e)}
        status = last.get("actual_status")
        if status in ("exited", "offline") or last.get("intended_status") == "stopped":
            raise RuntimeError(f"instance {inst.id} is {status}: {last.get('status_msg')}")
        if status == "running":
            urls = {p: endpoint(last, p) for p in ports}
            if all(urls.values()):
                return urls
        sleep(poll)
