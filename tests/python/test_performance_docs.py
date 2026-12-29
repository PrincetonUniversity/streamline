"""Regression tests for the published benchmark history generator."""
## @file
## Exercise the performance-history CLI using local benchmark records.
## @cond DOXYGEN_SKIP_INTERNAL

import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


SCRIPT = Path(__file__).resolve().parents[2] / "tools" / "generate_performance_docs.py"


class PerformanceDocsTests(unittest.TestCase):
    def render(self, records):
        with tempfile.TemporaryDirectory() as tmp:
            directory = Path(tmp)
            output = directory / "performance.dox"
            result = subprocess.run(
                [sys.executable, str(SCRIPT), "--history", "-", "--output", str(output)],
                input="".join(json.dumps(record) + "\n" for record in records),
                text=True, capture_output=True, check=False,
                env={**os.environ, "PERFORMANCE_EARLIEST_COMMIT": "", "PERFORMANCE_COMMIT_BLACKLIST": ""},
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            return output.read_text(encoding="utf-8")

    def test_matrix_history_without_3d(self):
        shared = {"recorded_at": "2026-10-01T12:00:00Z", "commit": "abc123",
                  "runner_os": "Linux", "compiler": "gcc"}
        page = self.render([
            {**shared, "benchmark": "linear_wave_1d", "zone_cycles_per_s_per_rank": 1.2e6},
            {**shared, "benchmark": "regression_suite", "active_rank_minutes": 3.25},
        ])
        self.assertIn("`abc123` | Latest passing | — | 1.200e+06 | 3.250", page)
        self.assertNotIn("Fastest 3D", page)
        self.assertNotIn("Slowest 3D", page)

    def test_ranks_3d_when_present(self):
        records = [
            {"benchmark": "kh_3d", "runner_os": "Linux", "compiler": "gcc",
             "commit": commit, "zone_cycles_per_s_per_rank": score,
             "recorded_at": f"2026-10-0{day}T12:00:00Z"}
            for day, commit, score in [(1, "fast", 2e6), (2, "slow", 1e6)]
        ]
        page = self.render(records)
        self.assertIn("`slow` | Latest passing", page)
        self.assertIn("`fast` | Fastest 3D", page)
        self.assertIn("`slow` | Slowest 3D", page)

    def test_latest_commit_without_3d_over_older_3d(self):
        shared = {"runner_os": "Linux", "compiler": "gcc"}
        page = self.render([
            {**shared, "benchmark": "kh_3d", "commit": "a",
             "zone_cycles_per_s_per_rank": 2e6, "recorded_at": "2026-10-01T12:00:00Z"},
            {**shared, "benchmark": "linear_wave_1d", "commit": "new",
             "zone_cycles_per_s_per_rank": 1.2e6, "recorded_at": "2026-10-03T12:00:00Z"},
        ])
        self.assertIn("`new` | Latest passing | — ", page)
        self.assertIn("`a` | Fastest 3D", page)


## @endcond
