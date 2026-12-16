// Copyright 2026 The Mecari Keihan fork contributors.
// SPDX-License-Identifier: Apache-2.0
"use strict";
// 項目: {id, kind, text, candidates:[{label,pitch}], meta:{moras?}}。結果: {id, verdict, corrected, note, chosen?, cands?}
// 文の表示モード（meta.mode === "text"）: candidates:[{label,text}]。高低は出さず、文を読んで判定する（規則表・生成文の比較用）。
const KIND_JA = {model_compare:"モデル比較", rule:"規則", word:"単語", train_spot:"学習データ抜き取り", eval_sentence:"評価文", wikt_spot:"Wiktionary抜き取り"};
let STORE = "keihan_review_results_v1";
let items = [], results = {}, idx = 0;

function parseItems(txt) {
  txt = txt.trim();
  if (txt.startsWith("[")) return JSON.parse(txt);
  return txt.split(/\r?\n/).filter(l => l.trim()).map(l => JSON.parse(l));
}
function morasOf(it) { return (it.meta && it.meta.moras) || null; }
function isText(it) { return !!(it.meta && it.meta.mode === "text"); }
// moras と pitch の長さが合わない候補があれば、日本語の警告文を返す（隠さない）
function lengthProblem(it) {
  if (isText(it)) {
    if (!it.candidates.length || it.candidates.some(c => typeof c.text !== "string")) return "この項目には表示する文がありません。判定せず、作成者に知らせてください。";
    return null;
  }
  const m = morasOf(it);
  if (!m) return "この項目には音（moras）の情報がありません。判定せず、作成者に知らせてください。";
  const bad = it.candidates.filter(c => c.pitch.length !== m.length);
  if (bad.length) return "音の数（" + m.length + "）と高低の数（" + bad.map(c => c.pitch.length).join(",") + "）が合いません。判定せず、作成者に知らせてください。";
  return null;
}
function hashOf(t) { let h = 5381; for (let i = 0; i < t.length; i++) h = ((h * 33) ^ t.charCodeAt(i)) >>> 0; return h.toString(36); }
function save() { try { localStorage.setItem(STORE, JSON.stringify(results)); } catch (e) {} }
function resultOf(it) { return results[it.id] || (results[it.id] = {id: it.id, verdict: null, corrected: null, note: ""}); }

// 句の区切り（meta.starts がある項目だけ）: 拍の位置の配列。0（文頭）は常に句頭
function startsOf(it) { return (it.meta && Array.isArray(it.meta.starts)) ? it.meta.starts.slice() : null; }
function toggleStart(starts, i) {
  const s = new Set(starts); if (s.has(i)) s.delete(i); else s.add(i); s.add(0);
  return [...s].sort((a, b) => a - b);
}
// 句の中で H→L と下がった後にまた H がある句の [開始, 終了) を返す（eval_sentences.label_phrases の rise_after_fall と同じ判定）
function riseAfterFall(pitch, starts) {
  const st = [...new Set([0, ...starts])].sort((a, b) => a - b), out = [];
  st.forEach((s, k) => {
    const e = k + 1 < st.length ? st[k + 1] : pitch.length, seg = pitch.slice(s, e);
    const f = seg.indexOf("HL");
    if (f >= 0 && seg.indexOf("H", f + 1) >= 0) out.push([s, e]);
  });
  return out;
}
let refocus = null;  // 再描画後にフォーカスを戻す要素（キーボード操作用）

// bounds: null（区切りを出さない）または {starts, onToggle?}。onToggle があれば区切りを編集できる
function moraRow(moras, pitch, editable, onToggle, bounds) {
  const row = document.createElement("span");
  row.className = "pitchrow" + (editable ? " editable" : "");
  const on = bounds ? new Set(bounds.starts) : null;
  for (let i = 0; i < pitch.length; i++) {
    if (bounds && i > 0) {
      const g = document.createElement(bounds.onToggle ? "button" : "span");
      g.className = "gap" + (on.has(i) ? " on" : "") + (bounds.onToggle ? " edit" : "");
      g.dataset.gap = i;
      if (bounds.onToggle) {
        g.type = "button";
        g.title = "ここで句を区切る／区切りを外す";
        g.setAttribute("aria-label", `${moras[i - 1]} と ${moras[i]} の間で句を区切る`);
        g.setAttribute("aria-pressed", on.has(i) ? "true" : "false");
        g.onclick = () => { refocus = `.fix [data-gap="${i}"]`; bounds.onToggle(i); };
      }
      row.appendChild(g);
    }
    const s = document.createElement("span");
    s.className = "mora " + pitch[i];
    s.textContent = moras[i];
    s.dataset.i = i;
    if (editable) {
      s.tabIndex = 0;
      s.setAttribute("role", "button");
      s.setAttribute("aria-label", `${moras[i]}（${pitch[i] === "H" ? "高" : "低"}）高低を切り替える`);
      s.onclick = () => { refocus = `.fix .mora[data-i="${i}"]`; onToggle(i); };
      s.onkeydown = e => { if (e.key === "Enter" || e.key === " ") { e.preventDefault(); s.onclick(); } };
    }
    row.appendChild(s);
  }
  return row;
}

function render() {
  const main = document.getElementById("main");
  main.innerHTML = "";
  if (!items.length) return;
  const it = items[idx], r = resultOf(it);
  const legend = document.querySelector("header .legend");
  if (legend) legend.hidden = isText(it);  // 文の表示モードでは高低の凡例を出さない
  const done = items.filter(x => results[x.id] && results[x.id].verdict).length;
  document.getElementById("progress").textContent = `${idx + 1} / ${items.length} 件目（判定済み ${done} 件）`;
  const card = document.createElement("div"); card.className = "card";
  card.innerHTML = `<div class="kind"></div><div class="text"></div>`;
  card.querySelector(".kind").textContent = (KIND_JA[it.kind] || it.kind) + "　" + it.id;
  card.querySelector(".text").textContent = it.text;
  const prob = lengthProblem(it);
  if (prob) {
    const w = document.createElement("p"); w.className = "warn"; w.textContent = "警告: " + prob;
    card.appendChild(w); main.appendChild(card); return;
  }
  const compare = it.candidates.length > 1;
  if (isText(it)) { renderText(it, r, card, compare); main.appendChild(card); return; }
  const shown = compare ? null : startsOf(it);  // 表示した区切り（評価文は B0 の句頭）
  if (shown && r.verdict === "ng" && !Array.isArray(r.starts)) r.starts = shown.slice();
  if (compare) {
    const p = document.createElement("p"); p.textContent = "どの読み方（高低）が自然ですか。一番近いものを選んでください。どれも違えば「どれも違う」を押して直してください。"; card.appendChild(p);
  }
  it.candidates.forEach(c => {
    const d = document.createElement("div"); d.className = "cand" + (r.chosen === c.label ? " chosen" : "");
    const lab = document.createElement("span"); lab.className = "label"; lab.textContent = compare ? c.label : "";
    d.appendChild(lab);
    d.appendChild(moraRow(morasOf(it), c.pitch, false, null, shown ? {starts: shown} : null));
    if (compare) {
      const b = document.createElement("button"); b.className = "ok" + (r.chosen === c.label ? " on" : ""); b.textContent = "これが正しい";
      b.onclick = () => { r.verdict = "ok"; r.chosen = c.label; r.corrected = c.pitch; save(); render(); };
      d.appendChild(b);
    }
    card.appendChild(d);
  });
  if (shown) {
    const h = document.createElement("p"); h.className = "hint";
    h.textContent = "高低と区切り（｜）の両方が合っていれば「正しい」。どちらかが違えば「違う」を押して直してください。";
    card.appendChild(h);
  }
  if (!compare) {
    const b = document.createElement("button"); b.className = "ok" + (r.verdict === "ok" ? " on" : ""); b.textContent = "正しい";
    b.onclick = () => {
      // 「違う」で直した値があるときは、黙って捨てずに確認する（キャンセルなら直した値を残す）
      const edited = r.verdict === "ng" && (r.corrected !== it.candidates[0].pitch ||
        (shown && Array.isArray(r.starts) && r.starts.join(",") !== shown.join(",")));
      if (edited && !confirm("「違う」で直した高低・区切りを捨てて、上の表示どおりを「正しい」にします。よろしいですか？\n（直した値を残すときは「キャンセル」）")) return;
      r.verdict = "ok"; r.corrected = null; if (shown) r.starts = shown.slice(); else delete r.starts; save(); render();
    };
    card.appendChild(b);
  }
  const ng = document.createElement("button"); ng.className = "ng" + (r.verdict === "ng" ? " on" : ""); ng.textContent = compare ? "どれも違う" : "違う";
  ng.onclick = () => {
    r.verdict = "ng"; delete r.chosen; if (!r.corrected) r.corrected = it.candidates[0].pitch;
    if (shown && !Array.isArray(r.starts)) r.starts = shown.slice();
    save(); render();
  };
  card.appendChild(ng);
  if (r.verdict === "ng") {
    const f = document.createElement("div"); f.className = "fix";
    f.innerHTML = shown
      ? "<div>正しい高低と句の区切りに直してください（音をクリックで 高⇄低、音と音の間の線をクリックで 句の区切り を付ける／外す）</div>"
      : "<div>正しい高低に直してください（音をクリックで 高⇄低）</div>";
    f.appendChild(moraRow(morasOf(it), r.corrected, true, i => {
      const a = r.corrected.split(""); a[i] = a[i] === "H" ? "L" : "H"; r.corrected = a.join(""); save(); render();
    }, shown ? {starts: r.starts, onToggle: i => { r.starts = toggleStart(r.starts, i); save(); render(); }} : null));
    if (shown) {
      riseAfterFall(r.corrected, r.starts).forEach(seg => {
        const n = document.createElement("p"); n.className = "note";
        n.textContent = `「${morasOf(it).slice(seg[0], seg[1]).join("")}」: この句は下がった後にまた上がっています。区切りを忘れていませんか（このままでも保存できます）`;
        f.appendChild(n);
      });
    }
    const t = document.createElement("textarea"); t.placeholder = "メモ（任意）"; t.value = r.note || "";
    t.oninput = () => { r.note = t.value; save(); };
    f.appendChild(t); card.appendChild(f);
  }
  main.appendChild(card);
  if (refocus) { const el = main.querySelector(refocus); refocus = null; if (el) el.focus(); }
}

// 文の表示モード: 比較（meta.judge === "each"）は候補ごとに「自然／不自然」、1 件は「正しい／違う」。メモはいつでも書ける。
// 候補ごとの判定は r.cands = {label: "natural" | "unnatural"}。全候補を判定したら r.verdict = "judged"。
function renderText(it, r, card, compare) {
  const each = compare || (it.meta && it.meta.judge === "each");
  const p = document.createElement("p");
  p.textContent = each
    ? "それぞれの文について、大阪市内の今の話し言葉として自然か不自然かを選んでください（順番に意味はありません）。不自然なものは理由や正しい形をメモに書いてください。"
    : "この規則と例は、大阪市内の今の話し言葉として正しいですか。違えば「違う」を押し、正しい形をメモに書いてください。";
  card.appendChild(p);
  it.candidates.forEach(c => {
    const v = each && r.cands ? r.cands[c.label] : null;
    const d = document.createElement("div"); d.className = "cand" + (v ? " " + v : "");
    const lab = document.createElement("span"); lab.className = "label"; lab.textContent = each ? c.label : "例:";
    const t = document.createElement("span"); t.className = "ctext"; t.textContent = c.text;
    d.appendChild(lab); d.appendChild(t);
    if (each) {
      [["natural", "ok", "自然"], ["unnatural", "ng", "不自然"]].forEach(([val, cls, ja]) => {
        const b = document.createElement("button"); b.className = cls + (v === val ? " on" : ""); b.textContent = ja;
        b.dataset.label = c.label; b.dataset.value = val;
        b.onclick = () => {
          r.cands = r.cands || {}; r.cands[c.label] = val; delete r.chosen; r.corrected = null;
          r.verdict = it.candidates.every(x => r.cands[x.label]) ? "judged" : null;
          save(); render();
        };
        d.appendChild(b);
      });
    }
    card.appendChild(d);
  });
  if (!each) {
    const b = document.createElement("button"); b.className = "ok" + (r.verdict === "ok" ? " on" : ""); b.textContent = "正しい";
    b.onclick = () => { r.verdict = "ok"; r.corrected = null; save(); render(); };
    card.appendChild(b);
    const ng = document.createElement("button"); ng.className = "ng" + (r.verdict === "ng" ? " on" : ""); ng.textContent = "違う";
    ng.onclick = () => { r.verdict = "ng"; r.corrected = null; save(); render(); };
    card.appendChild(ng);
  }
  const t = document.createElement("textarea"); t.placeholder = "メモ（任意。違う・不自然なときは理由や正しい形）"; t.value = r.note || "";
  t.oninput = () => { r.note = t.value; save(); };
  card.appendChild(t);
}

function download() {
  const out = items.map(i => results[i.id]).filter(x => x && (x.verdict || (x.cands && Object.keys(x.cands).length)));
  const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob([JSON.stringify(out, null, 2)], {type: "application/json"}));
  a.download = "review_results.json"; document.body.appendChild(a); a.click(); a.remove();
  window.__lastSaved = out;
}
function clearSaved() {
  if (!confirm("このファイルについて保存済みの判定をすべて消します。よろしいですか？")) return;
  results = {}; try { localStorage.removeItem(STORE); } catch (e) {}
  render();
}
function load(txt, name) {
  items = parseItems(txt);
  STORE = "keihan_review_results_v2:" + (name || "") + ":" + hashOf(txt);
  try { results = JSON.parse(localStorage.getItem(STORE) || "{}"); } catch (e) { results = {}; }
  idx = 0; render();
}
async function boot() {
  document.getElementById("prev").onclick = () => { if (idx > 0) { idx--; render(); } };
  document.getElementById("next").onclick = () => { if (idx < items.length - 1) { idx++; render(); } };
  document.getElementById("save").onclick = download;
  document.getElementById("clear").onclick = clearSaved;
  document.getElementById("file").onchange = e => { const f = e.target.files[0]; if (f) f.text().then(t => load(t, f.name)); };
  const q = new URLSearchParams(location.search).get("items");
  for (const u of [q, "review_items.jsonl", "review_items.sample.jsonl"].filter(Boolean)) {
    try { const r = await fetch(u); if (r.ok) { load(await r.text(), u); return; } } catch (e) {}
  }
  document.getElementById("loadmsg").textContent = "項目ファイル（review_items.jsonl）が見つかりません。";
  document.getElementById("progress").textContent = "項目なし";
}
boot();
