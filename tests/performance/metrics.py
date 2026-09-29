"""Write structured performance metrics for CI archiving."""

from __future__ import annotations

import json
from pathlib import Path
from typing import Any


REPO_ROOT = Path(__file__).resolve().parents[2]
METRICS_DIR = REPO_ROOT / "artifacts" / "performance"


def write_metrics(benchmark: str, **metrics: Any) -> None:
    """Write one benchmark result as a machine-readable JSON artifact."""
    METRICS_DIR.mkdir(parents=True, exist_ok=True)
    result = {"benchmark": benchmark, **metrics}
    path = METRICS_DIR / f"{benchmark}.json"
    path.write_text(json.dumps(result, sort_keys=True) + "\n", encoding="utf-8")
