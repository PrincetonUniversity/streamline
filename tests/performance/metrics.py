"""Write structured performance metrics for CI archiving."""

## @file
## Write structured performance metrics for CI archiving.

from __future__ import annotations

import json
from pathlib import Path
from typing import Any


## Repository root used to locate generated performance artifacts.
REPO_ROOT = Path(__file__).resolve().parents[2]
## Directory where benchmark JSON artifacts are written.
METRICS_DIR = REPO_ROOT / "artifacts" / "performance"


## Write one benchmark result as a machine-readable JSON artifact.
#  @param benchmark Short benchmark name used as the output filename.
#  @param metrics Additional scalar or structured benchmark measurements.
#  @return `None`.
def write_metrics(benchmark: str, **metrics: Any) -> None:
    METRICS_DIR.mkdir(parents=True, exist_ok=True)
    result = {"benchmark": benchmark, **metrics}
    path = METRICS_DIR / f"{benchmark}.json"
    path.write_text(json.dumps(result, sort_keys=True) + "\n", encoding="utf-8")
