"""Run the ESP Buddy GSP simulator scenarios and summarize their reports.

Usage from the application directory:
    python tests/run_sim_scenarios.py [--only dashboard,pairing]
"""

from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
WORKSPACE = ROOT.parents[1]
GSP_TOOLS = WORKSPACE / "submodule" / "esp-mosaico-utils" / "mosaico-tools" / "tools" / "gsp-sim"

# scenario file -> BUDDY_DEMO_STAGE value (None keeps the default demo state)
SCENARIOS = {
    "dashboard": None,
    "pages": None,
    "prompt_allow": "prompt",
    "prompt_deny": "prompt",
    "prompt_long": "prompt_long",
    "stale_prompt": "stale_prompt",
    "context_over": "context_over",
    "battery_low": "battery_low",
    "battery_charging": "battery_charging",
    "battery_invalid": "battery_invalid",
    "asleep": "asleep",
    "settings": "settings",
    "settings_prompt": None,
    "pairing": "pairing",
    "waiting": "waiting",
    "auto_cycle": None,
}


def resolve_tools() -> tuple[Path, Path, Path]:
    sys.path.insert(0, str(GSP_TOOLS))
    import fetch_gspc  # type: ignore[import-not-found]

    gsp_root = fetch_gspc.resolve_gsp_root(ROOT)
    if gsp_root is None or not (gsp_root / "tools" / "sim_bridge" / "run.py").is_file():
        raise SystemExit("espressif/esp-gsp is missing; run `idf.py reconfigure` in the project first")
    gspc = fetch_gspc.resolve_gspc(gsp_root=gsp_root, project_dir=ROOT)
    sim = fetch_gspc.resolve_sim(gsp_root=gsp_root)
    if gspc is None or sim is None:
        raise SystemExit("could not resolve the pinned GSPC/simulator tools")
    return gsp_root, Path(gspc), Path(sim)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--only", help="comma-separated scenario names")
    arguments = parser.parse_args()
    selected = list(SCENARIOS)
    if arguments.only:
        selected = [name.strip() for name in arguments.only.split(",") if name.strip()]
        unknown = [name for name in selected if name not in SCENARIOS]
        if unknown:
            parser.error(f"unknown scenario(s): {', '.join(unknown)}")

    gsp_root, gspc, sim = resolve_tools()
    runner = gsp_root / "tools" / "sim_bridge" / "run.py"
    backend = ROOT / "components" / "app_buddy" / "host"
    build_dir = ROOT / "build-sim"
    reports_root = build_dir / "reports"
    reports_root.mkdir(parents=True, exist_ok=True)
    failures = []

    for name in selected:
        scenario = ROOT / "tests" / "sim" / f"{name}.json"
        report_dir = reports_root / name
        if report_dir.exists():
            shutil.rmtree(report_dir)
        env = os.environ.copy()
        stage = SCENARIOS[name]
        env.pop("BUDDY_DEMO_STAGE", None)
        if stage is not None:
            env["BUDDY_DEMO_STAGE"] = stage
        env.setdefault("PYTHONUTF8", "1")
        command = [
            sys.executable,
            str(runner),
            "--project",
            str(backend),
            "--component-dir",
            str(gsp_root),
            "--gspc",
            str(gspc),
            "--host",
            str(sim),
            "--build-dir",
            str(build_dir),
            "--scenario",
            str(scenario),
            "--report-dir",
            str(report_dir),
        ]
        result = subprocess.run(
            command, cwd=ROOT, env=env, capture_output=True, text=True, encoding="utf-8", errors="replace"
        )
        report_path = report_dir / "report.json"
        status = "FAILED"
        detail = ""
        if report_path.is_file():
            try:
                report = json.loads(report_path.read_text(encoding="utf-8"))
                status = str(report.get("status", "unknown")).upper()
                detail = f"steps={len(report.get('steps', []))}"
            except ValueError:
                detail = "invalid report JSON"
        if result.returncode != 0 or status not in {"PASS", "PASSED", "SUCCESS"}:
            failures.append(name)
            print(f"{name}: FAILED (exit {result.returncode}, status {status}) {detail}")
            tail = (result.stdout + "\n" + result.stderr).strip().splitlines()[-12:]
            for line in tail:
                print("  " + line)
        else:
            print(f"{name}: PASSED ({detail}) report={report_path}")
    if failures:
        print("FAILED scenarios: " + ", ".join(failures))
        return 1
    print(f"All {len(selected)} simulator scenario(s) passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
