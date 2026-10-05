"""Generate the published performance-history Doxygen page."""

## @file
## Generate a Doxygen page from archived CI performance records.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import argparse
import json
import os
import sys
from datetime import datetime
from pathlib import Path
from urllib.error import URLError
from urllib.request import Request, urlopen


METRIC_FIELDS = (
    ("kh_3d", "zone_cycles_per_s_per_rank", "3D zone-cycles/s/rank"),
    ("linear_wave_1d", "zone_cycles_per_s_per_rank", "1D zone-cycles/s/rank"),
    ("regression_suite", "active_rank_minutes", "Regression rank-minutes"),
)


def parse_args() -> argparse.Namespace:
    """Parse the history input and generated Doxygen output paths."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--history", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument(
        "--earliest-commit",
        help="Inclusive commit SHA/prefix at which history parsing begins.",
    )
    parser.add_argument(
        "--blacklist",
        action="append",
        default=[],
        help="Commit SHA/prefix to exclude; may be repeated.",
    )
    parser.add_argument(
        "--blacklist-file",
        type=Path,
        help="Optional file containing one blacklisted commit SHA/prefix per line.",
    )
    return parser.parse_args()


def load_records(path: Path) -> list[dict[str, object]]:
    """Load valid JSON records from a JSONL history file."""
    if str(path) == "-":
        contents = sys.stdin.read()
    elif path.is_file():
        contents = path.read_text(encoding="utf-8")
    else:
        return []
    records: list[dict[str, object]] = []
    for line in contents.splitlines():
        if not line.strip():
            continue
        record = json.loads(line)
        if isinstance(record, dict) and record.get("benchmark"):
            records.append(record)
    return records


def commit_matches(commit: str, selector: str) -> bool:
    """Return whether a full commit SHA matches a full or abbreviated selector."""
    return bool(selector) and commit.startswith(selector)


def filter_records(
    records: list[dict[str, object]],
    earliest_commit: str | None,
    blacklist: list[str],
) -> list[dict[str, object]]:
    """Apply the inclusive earliest-commit boundary and commit blacklist."""
    start_index = 0
    if earliest_commit:
        matches = [
            index
            for index, record in enumerate(records)
            if commit_matches(str(record.get("commit", "")), earliest_commit)
        ]
        if not matches:
            raise ValueError(f"earliest commit was not found in performance history: {earliest_commit}")
        start_index = min(matches)
    selectors = [selector for selector in blacklist if selector]
    return [
        record
        for record in records[start_index:]
        if not any(commit_matches(str(record.get("commit", "")), selector) for selector in selectors)
    ]


def platform_name(record: dict[str, object]) -> str:
    """Return a stable display name for the runner operating system."""
    platform = str(record.get("platform") or record.get("runner_os") or "unknown")
    if platform.startswith("macOS"):
        return "macOS"
    if platform.startswith("Linux"):
        return "Linux"
    return platform.split("-", 1)[0] or "unknown"


def configuration(record: dict[str, object]) -> tuple[str, str]:
    """Return the OS/compiler key used for table columns."""
    return platform_name(record), str(record.get("compiler", "unknown"))


def timestamp(value: object) -> datetime:
    """Parse an ISO timestamp, treating a missing timezone as UTC."""
    text = str(value or "")
    if text.endswith("Z"):
        text = text[:-1] + "+00:00"
    parsed = datetime.fromisoformat(text)
    if parsed.tzinfo is None:
        parsed = parsed.astimezone()
    return parsed


def ci_start_times(records: list[dict[str, object]]) -> dict[str, str]:
    """Resolve GitHub Actions start times for archived run IDs when possible."""
    repository = os.environ.get("GITHUB_REPOSITORY", "PrincetonUniversity/streamline")
    token = os.environ.get("GITHUB_TOKEN", "")
    run_ids = {str(record.get("run_id")) for record in records if record.get("run_id")}
    resolved: dict[str, str] = {}
    for run_id in sorted(run_ids):
        url = f"https://api.github.com/repos/{repository}/actions/runs/{run_id}"
        headers = {"Accept": "application/vnd.github+json", "User-Agent": "streamline-docs"}
        if token:
            headers["Authorization"] = f"Bearer {token}"
        try:
            request = Request(url, headers=headers)
            with urlopen(request, timeout=10) as response:
                payload = json.load(response)
        except (OSError, URLError, ValueError):
            continue
        started = payload.get("run_started_at") or payload.get("created_at")
        if started:
            resolved[run_id] = str(started)
    return resolved


def record_start(record: dict[str, object], resolved: dict[str, str]) -> datetime:
    """Return CI start time, falling back to the archive timestamp."""
    run_id = str(record.get("run_id", ""))
    return timestamp(record.get("ci_started_at") or resolved.get(run_id) or record.get("recorded_at"))


def records_by_commit(records: list[dict[str, object]], resolved: dict[str, str]) -> dict[str, list[dict[str, object]]]:
    """Group archived records by commit and retain the latest duplicate metric."""
    grouped: dict[str, dict[tuple[tuple[str, str], str], dict[str, object]]] = {}
    for record in records:
        commit = str(record.get("commit", "unknown"))
        key = (configuration(record), str(record["benchmark"]))
        current = grouped.setdefault(commit, {}).get(key)
        if current is None or record_start(record, resolved) >= record_start(current, resolved):
            grouped[commit][key] = record
    return {commit: list(values.values()) for commit, values in grouped.items()}


def metric_value(
    records: list[dict[str, object]], config: tuple[str, str], benchmark: str, field: str
) -> float | None:
    """Find one metric for a commit/configuration pair."""
    for record in records:
        if configuration(record) == config and record.get("benchmark") == benchmark:
            value = record.get(field)
            if isinstance(value, (int, float)):
                return float(value)
    return None


def format_metric(value: float | None, field: str) -> str:
    """Format one metric for a compact Markdown table cell."""
    if value is None:
        return "—"
    if field == "active_rank_minutes":
        return f"{value:.3f}"
    return f"{value:.3e}"


def available_metric_columns(
    records: list[dict[str, object]], configs: list[tuple[str, str]]
) -> list[tuple[tuple[str, str], str, str, str]]:
    """Return only configuration metrics that have archived numeric data."""
    columns: list[tuple[tuple[str, str], str, str, str]] = []
    for config in configs:
        for benchmark, field, title in METRIC_FIELDS:
            if any(
                configuration(record) == config
                and record.get("benchmark") == benchmark
                and isinstance(record.get(field), (int, float))
                for record in records
            ):
                columns.append((config, benchmark, field, title))
    return columns


def markdown_table(
    selected: list[tuple[str, str, list[dict[str, object]]]],
    columns: list[tuple[tuple[str, str], str, str, str]],
    resolved: dict[str, str],
) -> str:
    """Build the comparison table for the selected commits."""
    headers = ["CI start (UTC)", "Commit", "Selection"]
    for (platform, compiler), _, _, title in columns:
        headers.append(f"{platform} / {compiler} — {title}")
    lines = [
        "| " + " | ".join(headers) + " |",
        "| " + " | ".join("---" for _ in headers) + " |",
    ]
    for label, commit, records in selected:
        start = min(
            (record_start(record, resolved) for record in records),
            default=datetime.now().astimezone(),
        )
        cells = [start.astimezone().strftime("%Y-%m-%d %H:%M"), f"`{commit[:10]}`", label]
        for config, benchmark, field, _ in columns:
            cells.append(format_metric(metric_value(records, config, benchmark, field), field))
        lines.append("| " + " | ".join(cells) + " |")
    return "\n".join(lines)


def generate_page(records: list[dict[str, object]]) -> str:
    """Generate the Doxygen performance-history page."""
    if not records:
        return "/** @page performance Performance results\n *\n * No archived CI performance history is available.\n */\n"

    resolved = ci_start_times(records)
    grouped = records_by_commit(records, resolved)
    configs = sorted({configuration(record) for record in records})
    columns = available_metric_columns(records, configs)
    three_d = [record for record in records if record.get("benchmark") == "kh_3d"]
    fastest_config = max(
        three_d,
        key=lambda record: float(record.get("zone_cycles_per_s_per_rank", float("-inf"))),
    )
    fastest_key = configuration(fastest_config)
    fastest_records = [
        (commit, rows)
        for commit, rows in grouped.items()
        if metric_value(rows, fastest_key, "kh_3d", "zone_cycles_per_s_per_rank") is not None
    ]
    latest_commit = max(grouped, key=lambda commit: max(record_start(record, resolved) for record in grouped[commit]))
    fastest_commit, _ = max(
        fastest_records,
        key=lambda item: metric_value(item[1], fastest_key, "kh_3d", "zone_cycles_per_s_per_rank") or float("-inf"),
    )
    slowest_commit, _ = min(
        fastest_records,
        key=lambda item: metric_value(item[1], fastest_key, "kh_3d", "zone_cycles_per_s_per_rank") or float("inf"),
    )
    selected = [
        ("Latest passing", latest_commit, grouped[latest_commit]),
        ("Fastest 3D", fastest_commit, grouped[fastest_commit]),
        ("Slowest 3D", slowest_commit, grouped[slowest_commit]),
    ]
    table = markdown_table(selected, columns, resolved)
    fastest_value = metric_value(grouped[fastest_commit], fastest_key, "kh_3d", "zone_cycles_per_s_per_rank")
    return f"""/** @page performance Performance results
 *
 * Archived GitHub Actions results for passing commits. The leftmost column is
 * the CI run start time in UTC. Throughput is reported in zone-cycles per
 * second per MPI rank; the regression metric is active rank-minutes and
 * excludes compilation, initialization, output, and analysis.
 *
 * The fastest observed 3D configuration is **{fastest_key[0]} / {fastest_key[1]}**
 * ({fastest_value:.3e} zone-cycles/s/rank). The rows show the latest passing
 * commit and the fastest and slowest commits observed for that configuration.
 *
 * {table.replace(chr(10), chr(10) + ' * ')}
 */
"""


def main() -> int:
    """Write the generated Doxygen page."""
    args = parse_args()
    earliest_commit = args.earliest_commit or os.environ.get("PERFORMANCE_EARLIEST_COMMIT")
    blacklist = list(args.blacklist)
    blacklist.extend(
        selector
        for selector in os.environ.get("PERFORMANCE_COMMIT_BLACKLIST", "").replace(",", " ").split()
        if selector
    )
    if args.blacklist_file is not None and args.blacklist_file.is_file():
        blacklist.extend(
            line.strip()
            for line in args.blacklist_file.read_text(encoding="utf-8").splitlines()
            if line.strip() and not line.lstrip().startswith("#")
        )
    records = filter_records(load_records(args.history), earliest_commit, blacklist)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(generate_page(records), encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

## @endcond
