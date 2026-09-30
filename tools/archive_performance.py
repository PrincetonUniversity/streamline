"""Append performance benchmark results to a durable history directory."""

## @file
## Append performance benchmark results to a durable history directory.

from __future__ import annotations

import argparse
import json
import os
from datetime import datetime, timezone
from pathlib import Path


## Parse command-line arguments for the performance-history archiver.
#  @return Parsed metrics and archive directory arguments.
def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--metrics-dir", type=Path, required=True)
    parser.add_argument("--archive-dir", type=Path, required=True)
    return parser.parse_args()


## Append all metric JSON files to the branch-specific performance history.
#  @return Zero after the metrics have been archived.
def main() -> int:
    args = parse_args()
    metric_paths = sorted(args.metrics_dir.glob("**/*.json"))
    if not metric_paths:
        raise SystemExit(f"no performance metrics found in {args.metrics_dir}")

    branch = os.environ.get("GITHUB_REF_NAME", "unknown")
    timestamp = datetime.now(timezone.utc).isoformat()
    context = {
        "source_branch": branch,
        "commit": os.environ.get("GITHUB_SHA", "unknown"),
        "run_id": os.environ.get("GITHUB_RUN_ID", "unknown"),
        "runner_os": os.environ.get("RUNNER_OS", "unknown"),
        "compiler": os.environ.get("COMPILER_CHOICE", "unknown"),
        "recorded_at": timestamp,
    }

    args.archive_dir.mkdir(parents=True, exist_ok=True)
    history_path = args.archive_dir / f"{branch}.jsonl"
    with history_path.open("a", encoding="utf-8") as history:
        archived = 0
        for metric_path in metric_paths:
            metric = json.loads(metric_path.read_text(encoding="utf-8"))
            if "benchmark" not in metric:
                continue
            metadata_path = metric_path.parent / "metadata.json"
            metadata = {}
            if metadata_path.is_file():
                metadata = json.loads(metadata_path.read_text(encoding="utf-8"))
            history.write(json.dumps({**context, **metadata, **metric}, sort_keys=True) + "\n")
            archived += 1
    if not archived:
        raise SystemExit(f"no benchmark metrics found in {args.metrics_dir}")
    print(f"archived {archived} performance metrics to {history_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
