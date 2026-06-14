#!/usr/bin/env python3
"""orchestrator 라우팅 측정 + 리포트 (단일 생성기).

routing_cases.json + prompts.py 를 단일 소스로, 3개 system prompt 변형
(zero_shot / with_examples / with_boundaries) × 전체 발화를 Gemma 4 E2B에 돌려
발화별 {label, reason}을 받고 참고 label과 비교해 라우팅 정확도를 측정한다.

→ 결과를 results/<mode>_<타임스탬프>.json 에 저장하고, 리포트를 reports/ 에 기록한다.
   측정(full/smoke)은 reports/<mode>_<타임스탬프>.html 이력으로, --report 재렌더는 reports/_preview.html 덮어쓰기로 남긴다.
   커밋용 정본 routing_report.html 은 사람이 reports/ 에서 골라 복사한다(자동 갱신 안 함).
   측정 전(결과 없음)에는 같은 HTML이 설계 + 케이스 전수표 + '측정 전'을 보여준다.

LLM에 전달되는 입력은 system(변형) + user(발화 원문)뿐. 참고 label은 채점에만 쓴다.

사용:
  python3 test/run_routing_eval.py            # 결과 없으면 측정, 있으면 리포트만
  python3 test/run_routing_eval.py --force     # 다시 측정
  python3 test/run_routing_eval.py --limit 5   # 변형당 앞 5개만 (스모크, 저장 안 함)
  python3 test/run_routing_eval.py --report    # 측정 안 하고 현재 상태로 리포트만
환경: LLM_BASE (기본 http://jivi-life.com:8094)
"""
import os, sys, json, re, time, html, glob, collections, datetime
import requests
import prompts

BASE = os.environ.get("LLM_BASE", "http://jivi-life.com:8094")
HEADERS = {"Content-Type": "application/json", "Authorization": "Bearer jivi-infer"}
HERE = os.path.dirname(os.path.abspath(__file__))
CASES_PATH = os.path.join(HERE, "routing_cases.json")
RESULTS_DIR = os.path.join(HERE, "results")
REPORTS_DIR = os.path.join(HERE, "reports")


def latest_results_path():
    """results/ 에서 가장 최근 측정 JSON 경로 (없으면 None)."""
    files = sorted(glob.glob(os.path.join(RESULTS_DIR, "*.json")))
    return files[-1] if files else None

NONE = "(없음)"  # 파싱 실패 / 라벨 미산출
LABEL_COLOR = {
    "DEVICE_INFO": "#2563eb", "DEVICE_CONTROL": "#dc2626", "AUTOMATION": "#7c3aed",
    "PUBLIC": "#0891b2", "DIRECT_ANSWER": "#6b7280", NONE: "#b91c1c",
}
VARIANT_COMPOSE = {
    "zero_shot": "역할 + 에이전트설명 + 출력형식 (예시 없음)",
    "with_examples": "zero_shot + 위임 예시 5개",
    "with_boundaries": "with_examples + 경계 구분 지침",
}


# --- 측정 -----------------------------------------------------------------
def chat(system, user):
    payload = {"model": prompts.MODEL, **prompts.REQUEST_PARAMS,
               "messages": [{"role": "system", "content": system},
                            {"role": "user", "content": user}]}
    r = requests.post(f"{BASE}/v1/chat/completions", headers=HEADERS, json=payload, timeout=120)
    r.raise_for_status()
    return r.json()["choices"][0]["message"].get("content") or ""


def parse(content):
    """응답 텍스트 → (label, reason, fallback). JSON 우선, 실패 시 라벨 substring 폴백."""
    m = re.search(r"\{[^{}]*\}", content, re.S)
    if m:
        try:
            j = json.loads(m.group(0))
            lab = j.get("label")
            if lab in prompts.LABELS:
                return lab, str(j.get("reason", "")), False
        except Exception:
            pass
    hits = [l for l in prompts.LABELS if l in content.upper()]
    if len(hits) == 1:
        return hits[0], "(파싱폴백: 본문에서 라벨 추출)", True
    return None, "(파싱실패)", True


def stratified(cases, n):
    """라벨별로 고르게 총 n개 추출 (맛보기용 균형 샘플)."""
    buckets = collections.defaultdict(list)
    for c in cases:
        buckets[c["label"]].append(c)
    out, i = [], 0
    while len(out) < n:
        progressed = False
        for l in prompts.LABELS:
            if i < len(buckets[l]):
                out.append(buckets[l][i])
                progressed = True
                if len(out) >= n:
                    break
        if not progressed:
            break
        i += 1
    return out


def run(cases):
    variants = {}
    for vname, sysp in prompts.SYSTEM_PROMPTS.items():
        subset = cases
        print(f"\n[{vname}] {len(subset)}개 측정 …")
        rows, t0 = [], time.time()
        for i, c in enumerate(subset):
            t1 = time.time()
            try:
                content = chat(sysp, c["text"])
                lab, reason, fallback = parse(content)
                err = None
            except Exception as e:
                content, lab, reason, fallback, err = "", None, "", True, str(e)
            rows.append({
                "id": c["id"], "text": c["text"], "category": c["category"],
                "expected": c["label"], "pred": lab or NONE, "reason": reason,
                "raw": content, "fallback": fallback, "err": err,
                "ok": lab == c["label"] or lab in c.get("accept", []),
                "latency": round(time.time() - t1, 2),
            })
            if (i + 1) % 10 == 0 or i + 1 == len(subset):
                print(f"  {i+1:>3}/{len(subset)}  누적 정확 {sum(r['ok'] for r in rows)}")
        variants[vname] = {"rows": rows, "elapsed": round(time.time() - t0, 1)}
    return {"model": prompts.MODEL, "params": prompts.REQUEST_PARAMS,
            "labels": prompts.LABELS, "variants": variants,
            "measured_at": datetime.datetime.now().isoformat(timespec="seconds")}


# --- 리포트 공통 ----------------------------------------------------------
def esc(s):
    return html.escape(str(s))


def badge(label):
    return f'<span class="badge" style="background:{LABEL_COLOR.get(label, "#888")}">{esc(label)}</span>'


# --- 설계 섹션 (항상 표시) ------------------------------------------------
def design_html(cases):
    by_label = collections.Counter(c["label"] for c in cases)
    cat_by_label = collections.defaultdict(collections.Counter)
    for c in cases:
        cat_by_label[c["label"]][c["category"]] += 1

    req_body = {"model": prompts.MODEL, **prompts.REQUEST_PARAMS,
                "messages": [{"role": "system", "content": "<아래 system prompt 전문>"},
                             {"role": "user", "content": "거실 플러그 꺼줘"}]}
    req_json = esc(json.dumps(req_body, ensure_ascii=False, indent=2))

    label_rows = "".join(
        f"<tr><td>{badge(l)}</td><td>{esc(prompts.LABEL_DESC[l])}</td>"
        f"<td style='text-align:right'>{by_label[l]}</td></tr>"
        for l in prompts.LABELS)

    compo_rows = ""
    for l in prompts.LABELS:
        cats = ", ".join(f"{esc(k)}({v})" for k, v in sorted(cat_by_label[l].items()))
        compo_rows += (f"<tr><td>{badge(l)}</td><td style='text-align:right'>{by_label[l]}</td>"
                       f"<td class='cats'>{cats}</td></tr>")

    variant_rows = "".join(
        f"<tr><td><code>{esc(k)}</code>{' (기본)' if k == prompts.DEFAULT_PROMPT else ''}</td>"
        f"<td>{esc(VARIANT_COMPOSE.get(k, ''))}</td></tr>"
        for k in prompts.SYSTEM_PROMPTS)
    variant_prompts = "".join(
        f"<details><summary><code>{esc(k)}</code> 전문</summary><pre>{esc(v)}</pre></details>"
        for k, v in prompts.SYSTEM_PROMPTS.items())

    return f"""
<h2>1. 목적 · 방법</h2>
<p>super-agent(오케스트레이터)가 발화를 읽고 <b>어느 하위 에이전트에 위임할지</b>를 얼마나 정확히
분류하는지 <b>{esc(prompts.MODEL)}</b>에서 검증한다. 하위 에이전트는 미구현이므로 <b>라우팅(분류) 단계만</b>
떼어 측정한다. 각 발화 → LLM 1회 호출 → <code>{{label, reason}}</code> 파싱 → 참고 label과 비교.
<code>temperature=0</code>, tools 미전달.</p>

<h2>2. LLM에 전달되는 입력 (이것이 전부)</h2>
<p><code>messages</code>는 <b>system 1개 + user 1개</b>. <code>user.content</code>는 <b>발화 원문</b>이며
정답 label·category는 <b>전달하지 않는다.</b></p>
<pre>{req_json}</pre>
<div class="note"><b>채점용 label은 입력 바깥에 있다.</b> 모델은 발화만 보고 스스로 분류한다.
데이터셋의 <code>label</code>은 예측과 비교해 맞고 틀림을 색칠하는 <b>참고 기준</b>일 뿐이고,
검토 중 틀렸다고 보면 수정한다.</div>

<h2>3. 라벨(에이전트) 정의</h2>
<table><thead><tr><th>라벨</th><th>위임 기준</th><th>수</th></tr></thead><tbody>{label_rows}</tbody></table>

<h2>4. 데이터셋 — 총 {len(cases)}개</h2>
<table><thead><tr><th>라벨</th><th>합계</th><th>카테고리 분포</th></tr></thead><tbody>{compo_rows}</tbody></table>

<h2>5. system prompt 변형 (3안 비교)</h2>
<p>출력 스키마 <code>{{label, reason}}</code> 고정, 지시문 블록만 더해가며 비교:</p>
<table><thead><tr><th>변형</th><th>구성</th></tr></thead><tbody>{variant_rows}</tbody></table>
{variant_prompts}
"""


# --- 결과 섹션 ------------------------------------------------------------
def per_label_acc(rows):
    tot = collections.Counter(r["expected"] for r in rows)
    ok = collections.Counter(r["expected"] for r in rows if r["ok"])
    return tot, ok


def confusion(rows, labels):
    cols = labels + [NONE]
    mat = {e: collections.Counter() for e in labels}
    for r in rows:
        mat[r["expected"]][r["pred"]] += 1
    head = "".join(f"<th>{badge(c)}</th>" for c in cols)
    body = ""
    for e in labels:
        cells = ""
        for c in cols:
            n = mat[e][c]
            cls = "z" if n == 0 else ("diag" if e == c else "off")
            cells += f"<td class='{cls}'>{n if n else '·'}</td>"
        body += f"<tr><th class='rowh'>{badge(e)}</th>{cells}</tr>"
    return (f"<table class='conf'><thead><tr><th>실제＼예측</th>{head}</tr></thead>"
            f"<tbody>{body}</tbody></table>")


def variant_section(vname, vdata, labels):
    rows = vdata["rows"]
    n = len(rows)
    acc = sum(r["ok"] for r in rows)
    avg_lat = sum(r["latency"] for r in rows) / n if n else 0
    fb = sum(r["fallback"] for r in rows)
    tot, ok = per_label_acc(rows)

    lab_rows = "".join(
        f"<tr><td>{badge(l)}</td><td>{ok[l]}/{tot[l]}</td>"
        f"<td>{(ok[l]/tot[l]*100 if tot[l] else 0):.0f}%</td></tr>" for l in labels)

    case_rows = ""
    for r in rows:
        cls = "ok" if r["ok"] else "bad"
        mark = "✓" if r["ok"] else "✗"
        warn = " <span class='warn' title='JSON 파싱 실패 → 폴백'>⚠</span>" if r["fallback"] else ""
        case_rows += (
            f"<tr class='{cls}'><td class='cid'>{esc(r['id'])}</td>"
            f"<td class='cat'>{esc(r['category'])}</td><td>{esc(r['text'])}</td>"
            f"<td>{badge(r['expected'])}</td><td>{badge(r['pred'])}{warn}</td>"
            f"<td class='mk'>{mark}</td><td class='rsn'>{esc(r['reason'])}</td></tr>")

    return f"""
<section>
  <h3>{esc(vname)} — <b>{acc}/{n} = {acc/n*100:.1f}%</b>
    <span class="sub">평균 {avg_lat:.1f}s · 소요 {vdata['elapsed']}s · 파싱폴백 {fb}건</span></h3>
  <div class="grid">
    <div><h4>라벨별 정확도</h4>
      <table><thead><tr><th>라벨</th><th>맞음</th><th>%</th></tr></thead><tbody>{lab_rows}</tbody></table></div>
    <div><h4>혼동표 (실제 → 예측)</h4>{confusion(rows, labels)}</div>
  </div>
  <details open><summary>케이스 전수 ({n}개)</summary>
    <table class="cases"><thead><tr><th>id</th><th>category</th><th>발화</th><th>기대</th><th>예측</th><th></th><th>모델 근거(reason)</th></tr></thead>
    <tbody>{case_rows}</tbody></table>
  </details>
</section>"""


def results_html(results):
    labels = results["labels"]
    variants = results["variants"]
    head = "".join(f"<th>{badge(l)}</th>" for l in labels)
    comp = ""
    for vname, vdata in variants.items():
        rows = vdata["rows"]
        n = len(rows)
        acc = sum(r["ok"] for r in rows)
        tot, ok = per_label_acc(rows)
        cells = "".join(f"<td>{(ok[l]/tot[l]*100 if tot[l] else 0):.0f}%</td>" for l in labels)
        comp += (f"<tr><td><code>{esc(vname)}</code></td>"
                 f"<td class='big'>{acc}/{n}<br>{acc/n*100:.1f}%</td>{cells}</tr>")
    sections = "".join(variant_section(v, variants[v], labels) for v in variants)
    return f"""
<h2>6. 결과 — 변형별 비교 <span class="sub">측정 {esc(results.get('measured_at',''))}</span></h2>
<table><thead><tr><th>변형</th><th>전체</th>{head}</tr></thead><tbody>{comp}</tbody></table>
<p class="meta">⚠=모델이 JSON을 안 지켜 본문에서 라벨 추출(폴백). 혼동표 행=실제(참고label), 열=예측, 대각선=정답.</p>
{sections}"""


def pending_html(cases):
    # 측정 전: 케이스 전수표 (참고 label 포함)
    secs = ""
    by_label = collections.Counter(c["label"] for c in cases)
    for l in prompts.LABELS:
        rows = "".join(
            f"<tr><td class='cid'>{esc(c['id'])}</td><td class='cat'>{esc(c['category'])}</td>"
            f"<td>{esc(c['text'])}</td></tr>" for c in cases if c["label"] == l)
        secs += (f"<details><summary>{badge(l)} <b>{by_label[l]}</b>개</summary>"
                 f"<table class='cases'><thead><tr><th>id</th><th>category</th><th>발화</th></tr></thead>"
                 f"<tbody>{rows}</tbody></table></details>")
    return f"""
<h2>6. 결과</h2>
<p class="pending">측정 전. <code>python3 test/run_routing_eval.py</code> 실행 후 변형별 정확도·혼동표·케이스 전수가 채워진다.</p>
<h3>케이스 전수 (참고 label)</h3>{secs}"""


CSS = """
  * { box-sizing: border-box; }
  body { font-family: -apple-system, "Apple SD Gothic Neo", "Noto Sans KR", sans-serif;
         max-width: 1100px; margin: 0 auto; padding: 28px 20px 80px; color: #1f2937; line-height: 1.55; }
  h1 { font-size: 1.6rem; } h2 { margin-top: 34px; border-bottom: 2px solid #e5e7eb; padding-bottom: 6px; }
  h3 { margin-top: 26px; } h4 { margin: 6px 0; color: #374151; }
  .meta, .sub { color: #6b7280; font-size: .88rem; } .sub { font-weight: 400; }
  table { border-collapse: collapse; width: 100%; margin: 8px 0; font-size: .9rem; }
  th, td { border: 1px solid #e5e7eb; padding: 5px 9px; text-align: left; vertical-align: top; }
  th { background: #f9fafb; }
  pre { background: #0f172a; color: #e2e8f0; padding: 14px; border-radius: 8px; overflow-x: auto; font-size: .82rem; line-height: 1.5; }
  code { background: #f1f5f9; padding: 1px 5px; border-radius: 4px; }
  .badge { color: #fff; padding: 2px 7px; border-radius: 10px; font-size: .74rem; font-weight: 600; white-space: nowrap; }
  .grid { display: grid; grid-template-columns: 1fr 1.4fr; gap: 20px; align-items: start; }
  .note { background: #fffbeb; border-left: 4px solid #f59e0b; padding: 10px 14px; border-radius: 4px; margin: 14px 0; }
  .pending { color: #9ca3af; font-style: italic; }
  td.cats { color: #4b5563; font-size: .85rem; }
  tr.bad { background: #fef2f2; } tr.ok td.mk { color: #16a34a; } tr.bad td.mk { color: #dc2626; font-weight: 700; }
  td.cid { font-family: monospace; color: #6b7280; white-space: nowrap; }
  td.cat, td.mk { white-space: nowrap; } td.cat { color: #6b7280; } td.rsn { color: #4b5563; font-size: .85rem; }
  table.conf td { text-align: center; } table.conf td.diag { background: #dcfce7; font-weight: 700; }
  table.conf td.off { background: #fee2e2; font-weight: 600; } table.conf td.z { color: #d1d5db; } table.conf th.rowh { background: #fff; }
  td.big { font-weight: 700; text-align: center; font-size: 1.05rem; }
  .warn { color: #d97706; cursor: help; }
  summary { cursor: pointer; padding: 5px 0; }
"""


def render(cases, results=None, mode="report", ts=None):
    state = "측정 완료" if results else "측정 전 (설계)"
    body = design_html(cases) + (results_html(results) if results else pending_html(cases))
    doc = (f'<!doctype html><html lang="ko"><head><meta charset="utf-8">'
           f'<meta name="viewport" content="width=device-width, initial-scale=1">'
           f'<title>Jivi 라우팅 실험</title><style>{CSS}</style></head><body>'
           f'<h1>Jivi 오케스트레이터 라우팅 — 실험 &amp; 결과</h1>'
           f'<div class="meta">모델: <b>{esc(prompts.MODEL)}</b> · 상태: <b>{state}</b> · '
           f'케이스 {len(cases)}개 · 변형 {len(prompts.SYSTEM_PROMPTS)}안</div>'
           f'{body}</body></html>')
    os.makedirs(REPORTS_DIR, exist_ok=True)
    if mode == "report":  # 재렌더만 — 이력 안 쌓고 고정 파일 덮어쓰기
        out = os.path.join(REPORTS_DIR, "_preview.html")
    else:                 # 실제 측정(full/smoke)만 타임스탬프 이력으로 남김
        ts = ts or datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
        out = os.path.join(REPORTS_DIR, f"{mode}_{ts}.html")
    with open(out, "w", encoding="utf-8") as f:
        f.write(doc)
    print(f"wrote {out}  (상태: {state})")


# --- main -----------------------------------------------------------------
def main():
    args = sys.argv[1:]
    limit = int(args[args.index("--limit") + 1]) if "--limit" in args else None
    report_only = "--report" in args
    force = "--force" in args

    with open(CASES_PATH, encoding="utf-8") as f:
        cases = json.load(f)["cases"]

    def load_results():
        p = latest_results_path()
        if p:
            with open(p, encoding="utf-8") as f:
                return json.load(f)
        return None

    if report_only:
        render(cases, load_results(), mode="report")
        return
    if latest_results_path() and not force and not limit:
        print("기존 측정 결과 존재 → 측정 건너뜀(리포트만). 재측정은 --force.")
        render(cases, load_results(), mode="report")
        return

    run_cases = stratified(cases, limit) if limit else cases
    results = run(run_cases)
    if limit:  # 부분 측정: 리포트는 그리되 결과 JSON은 저장하지 않음
        print(f"\n(부분 측정 {len(run_cases)}개 균형샘플: 결과 JSON 저장 생략, 리포트만)")
        render(cases, results, mode="smoke")
        return
    os.makedirs(RESULTS_DIR, exist_ok=True)
    ts = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    out = os.path.join(RESULTS_DIR, f"full_{ts}.json")
    with open(out, "w", encoding="utf-8") as f:
        json.dump(results, f, ensure_ascii=False, indent=2)
    print(f"saved {out}")
    render(cases, results, mode="full", ts=ts)


if __name__ == "__main__":
    main()
