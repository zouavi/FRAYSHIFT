"""Portable CLI regression tests; an Unreal executable is not required."""
from __future__ import annotations

import contextlib
import io
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import Mock, patch

import perf_baseline


class MapSelectionTest(unittest.TestCase):
    def run_case(self, extra_args: list[str], map_name: str, expected_path: str) -> None:
        with tempfile.TemporaryDirectory() as root:
            build = Path(root)
            exe = build / "fps" / "Binaries" / "Win64" / "fps.exe"
            exe.parent.mkdir(parents=True)
            exe.touch()
            csv_dir = build / "fps" / "Saved" / "Profiling" / "CSV"
            csv_dir.mkdir(parents=True)

            def launch(argv):
                self.assertIn(f"{expected_path}?listen", argv)
                self.assertIn(f"-log=perf_{map_name}_team10.log", argv)
                (csv_dir / "capture.csv").write_text("FrameTime\n" + "16\n" * 150, encoding="utf-8")
                return Mock(pid=1, **{"poll.return_value": None, "wait.return_value": 0})

            argv = ["perf_baseline.py", "--build", str(build), "--teams", "10",
                    "--seconds", "2", "--warmup", "0", *extra_args]
            output = io.StringIO()
            with (patch.object(sys, "argv", argv),
                  patch.object(perf_baseline.subprocess, "Popen", side_effect=launch) as popen,
                  patch.object(perf_baseline.subprocess, "run", return_value=Mock(stdout="", returncode=0)),
                  patch.object(perf_baseline.time, "sleep"),
                  contextlib.redirect_stdout(output)):
                self.assertEqual(perf_baseline.main(), 0)
                popen.assert_called_once()
            result = json.loads(output.getvalue())
            self.assertEqual(result["map"], map_name)
            self.assertEqual(result["frames"], 125)

    def test_default_still_launches_arena(self):
        self.run_case([], "arena", "/Game/Variant_Shooter/Lvl_ArenaShooter")

    def test_depot_is_forwarded_to_host_and_report(self):
        self.run_case(["--map", "depot"], "depot", "/Game/Rixe/Maps/Lvl_RixeDepot")

    def test_unknown_map_is_rejected_before_launch(self):
        with (patch.object(sys, "argv", ["perf_baseline.py", "--map", "unknown"]),
              patch.object(perf_baseline.subprocess, "Popen") as popen,
              contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as exc):
            perf_baseline.main()
        self.assertEqual(exc.exception.code, 2)
        popen.assert_not_called()


class MeasurementWindowTest(unittest.TestCase):
    def test_tail_excludes_older_frames_and_keeps_gpu_rows_aligned(self):
        with tempfile.TemporaryDirectory() as root:
            csv = Path(root) / "capture.csv"
            csv.write_text("FrameTime,GPUTime\n" + "25,24\n" * 160 + "16,10\n" * 150,
                           encoding="utf-8")
            bounded = perf_baseline.summarise(csv, 1, 2)
            self.assertEqual(bounded["frames"], 125)
            self.assertEqual(bounded["seconds"], 2.0)
            self.assertEqual(bounded["GPUTime_avg"], 10)
            legacy = perf_baseline.summarise(csv, 1)
            self.assertEqual(legacy["seconds"], 5.4)
            self.assertGreater(legacy["GPUTime_avg"], 10)

    def test_reject_a_stall_that_truncates_the_requested_window(self):
        with tempfile.TemporaryDirectory() as root:
            csv = Path(root) / "capture.csv"
            csv.write_text("FrameTime\n5000\n" + "16\n" * 125, encoding="utf-8")
            with self.assertRaisesRegex(SystemExit, "window cut short"):
                perf_baseline.summarise(csv, 0, 5)

    def test_short_capture_does_not_report_a_full_measurement(self):
        with tempfile.TemporaryDirectory() as root:
            csv = Path(root) / "capture.csv"
            csv.write_text("FrameTime\n" + "16\n" * 150, encoding="utf-8")
            with self.assertRaisesRegex(SystemExit, "only 2.40s after warmup; need 3s"):
                perf_baseline.summarise(csv, 0, 3)


class CaptureTest(unittest.TestCase):
    def summarise(self, data, warmup=0):
        with tempfile.TemporaryDirectory() as root:
            path = Path(root) / "capture.csv"
            path.write_text(data, encoding="utf-8")
            return perf_baseline.summarise(path, warmup)

    def test_incomplete_thread_timings_cannot_meet_a_budget_by_zero_filling(self):
        for bad in ("", "oops", "nan", "inf", "-1", "0"):
            with self.subTest(bad=bad):
                result = self.summarise("FrameTime,GameThreadTime,GPUTime\n"
                                        + f"16,12,16\n16,{bad},{bad}\n" * 100)
                self.assertEqual(result["frames"], 200)
                self.assertNotIn("GameThreadTime_avg", result)
                self.assertNotIn("GPUTime_p95", result)
                self.assertEqual(result["missing_samples"], {"GameThreadTime": 100, "GPUTime": 100})
                json.dumps(result, allow_nan=False)

    def test_last_header_extends_first_header_and_only_measured_rows_need_timings(self):
        result = self.summarise("\ufeffFrameTime,EVENTS\n" + '20,"load, wait"\n' * 50
                                + "16,,12,20\n" * 125
                                + "FrameTime,EVENTS,GameThreadTime,Ticks/RixeCharacterMovement\n"
                                + "[Metadata],ignored\n", warmup=1)
        self.assertEqual(result["frames"], 125)
        self.assertEqual(result["GameThreadTime_avg"], 12)
        self.assertEqual(result["pawns_moving_median"], 20)
        self.assertNotIn("missing_samples", result)

    def test_bracketed_event_is_a_frame(self):
        result = self.summarise("EVENTS,FrameTime\n" + ",16\n" * 100 + "[hitch],120\n[Metadata],misc\n")
        self.assertEqual(result["spikes_over_50ms"], 1)

    def test_preserve_zero_population_and_sparse_network_semantics(self):
        result = self.summarise("FrameTime,Ticks/RixeCharacterMovement,Replication/OutRate\n"
                                + "16,0,\n16,20,0\n16,20,100\n" * 50)
        self.assertEqual(result["pawns_moving_min"], 0)
        self.assertEqual(result["pawns_moving_median"], 20)
        self.assertEqual(result["OutRate_avg"], 100)

    def test_reject_ambiguous_or_damaged_timeline(self):
        for data in ("", "GPUTime\n16\n", "FrameTime,GPUTime\n16,10\nGPUTime,FrameTime\n", "FrameTime,FrameTime\n" + "16,16\n" * 100,
                     *("FrameTime,GPUTime\n" + "16,12\n" * 125 + bad + ",11\n"
                       for bad in ("", "nan", "inf", "-1", "0", "oops"))):
            with self.subTest(last=data[-12:]), self.assertRaisesRegex(SystemExit, "FrameTime"):
                self.summarise(data)


if __name__ == "__main__":
    unittest.main()
