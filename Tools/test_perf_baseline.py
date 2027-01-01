"""Portable CLI regression tests; an Unreal executable is not required."""
from __future__ import annotations

import contextlib
import io
import json
import math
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
                self.assertIn("-ExitAfterCsvProfiling", argv)
                (csv_dir / "capture.csv").write_text("FrameTime\n" + "16\n" * 150, encoding="utf-8")
                log = build / "fps" / "Saved" / "Logs" / f"perf_{map_name}_team10.log"
                log.parent.mkdir()
                log.write_text(perf_baseline.CAPTURE_END, encoding="utf-8")
                return Mock(pid=1, **{"poll.return_value": None, "wait.return_value": 0})

            argv = ["perf_baseline.py", "--build", str(build), "--teams", "10",
                    "--seconds", "2", "--warmup", "0", *extra_args]
            output = io.StringIO()
            with (patch.object(sys, "argv", argv),
                  patch.object(perf_baseline.subprocess, "Popen", side_effect=launch) as popen,
                  patch.object(perf_baseline.subprocess, "run", return_value=Mock(stdout=b"", returncode=0)),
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

    def test_slow_constant_capture_does_not_depend_on_boundary_alignment(self):
        for frame_ms in (72, 73, 74, 75, 96, 123):
            with self.subTest(frame_ms=frame_ms), tempfile.TemporaryDirectory() as root:
                csv = Path(root) / "capture.csv"
                csv.write_text("FrameTime,GPUTime\n" + f"{frame_ms},70\n" * 1000, encoding="utf-8")
                result = perf_baseline.summarise(csv, 0, 60, precise=True)
                self.assertGreaterEqual(result["seconds"], 60)
                self.assertLess(result["seconds"], 60 + frame_ms / 1000 + 1e-8)
                self.assertAlmostEqual(result["avg_fps"], 1000 / frame_ms)
                self.assertEqual(result["spikes_over_50ms"], result["frames"])
                self.assertEqual(result["GPUTime_avg"], 70)

    def test_boundary_hitch_is_not_silently_removed(self):
        with tempfile.TemporaryDirectory() as root:
            csv = Path(root) / "capture.csv"
            csv.write_text("FrameTime,GPUTime\n60,45\n" + "16,10\n" * 124, encoding="utf-8")
            result = perf_baseline.summarise(csv, 0, 2, precise=True)
            self.assertEqual(result["frames"], 125)
            self.assertEqual(result["spikes_over_50ms"], 1)
            self.assertAlmostEqual(result["seconds"], 2.044)

    def test_unrepresentative_boundary_hitch_is_rejected_not_hidden(self):
        with tempfile.TemporaryDirectory() as root:
            csv = Path(root) / "capture.csv"
            csv.write_text("FrameTime\n200\n" + "16\n" * 124, encoding="utf-8")
            with self.assertRaisesRegex(SystemExit, "window cut short"):
                perf_baseline.summarise(csv, 0, 2)

    def test_short_capture_does_not_report_a_full_measurement(self):
        with tempfile.TemporaryDirectory() as root:
            csv = Path(root) / "capture.csv"
            csv.write_text("FrameTime\n" + "16\n" * 150, encoding="utf-8")
            with self.assertRaisesRegex(SystemExit, "only 2.40s after warmup; need 3s"):
                perf_baseline.summarise(csv, 0, 3)


class GameThreadTest(unittest.TestCase):
    def summarise(self, data, *options):
        with tempfile.TemporaryDirectory() as root:
            path = Path(root) / "host.csv"
            path.write_text(data, encoding="utf-8")
            argv = ["perf_baseline.py", "--summarise", str(path), "--warmup", "1", "--seconds", "2", *options]
            output = io.StringIO()
            with patch.object(sys, "argv", argv), contextlib.redirect_stdout(output):
                self.assertEqual(perf_baseline.main(), 0)
            return json.loads(output.getvalue())

    def test_slow_frames_are_those_of_the_measured_window(self):
        # Unreal adds columns while it records, then writes the complete header again.
        data = ("FrameTime,GameThreadTime\n" + "20,100\n" * 100 + "10,6,1,2,70\n" * 188 + "10,18,8,2,0\n" * 12
                + "FrameTime,GameThreadTime,Exclusive/GameThread/Animation,"
                  "Exclusive/GameThread/EventWait/EndPhysics,Exclusive/RenderThread/Animation\n"
                + "[HasHeaderRowAtEnd],1\n")
        self.assertNotIn("game_thread", self.summarise(data))
        report = self.summarise(data, "--game-thread")
        self.assertEqual(report["frames"], 200)
        self.assertNotIn("missing_samples", report)
        self.assertEqual(report["game_thread"], {
            "available": True, "slow_frames": 12, "threshold_ms": 18,  # every frame at the threshold counts
            "scopes": {"Animation": {"avg_ms": 1.42, "slow_avg_ms": 8},
                       "EventWait/EndPhysics": {"avg_ms": 2, "slow_avg_ms": 2}}})

    def test_scope_cost_on_the_slowest_frames(self):
        cols = {"GameThreadTime": [10, 4] * 50, "Exclusive/GameThread/TickActors": [8, 2] * 50,
                "Exclusive/GameThread/Animation": [1, 3] * 50, "Exclusive/GameThread/Unused": [0] * 100,
                "Exclusive/GameThread/Broken": [math.nan] + [1] * 99}
        report = perf_baseline.game_thread_breakdown(cols, 0)
        self.assertEqual(report["slow_frames"], 50)
        self.assertEqual(list(report["scopes"].items()), [("TickActors", {"avg_ms": 5, "slow_avg_ms": 8}),
                                                          ("Animation", {"avg_ms": 2, "slow_avg_ms": 1})])
        self.assertEqual(report["invalid_scopes"], ["Broken"])

    def test_scope_not_run_yet_costs_nothing(self):
        data = ("FrameTime,GameThreadTime\n" + "10,6\n" * 250 + "10,6,4\n" * 50
                + "FrameTime,GameThreadTime,Exclusive/GameThread/UI\n[HasHeaderRowAtEnd],1\n")
        self.assertEqual(self.summarise(data, "--game-thread")["game_thread"]["scopes"],
                         {"UI": {"avg_ms": 1, "slow_avg_ms": 1}})

    def test_unavailable_breakdown_says_why(self):
        for cols in ({}, {"GameThreadTime": [10]}, {"GameThreadTime": [0], "Exclusive/GameThread/UI": [1]},
                     {"GameThreadTime": [12], "Exclusive/GameThread/UI": [0]}):
            with self.subTest(cols=cols):
                report = perf_baseline.game_thread_breakdown(cols, 0)
                self.assertFalse(report["available"])
                self.assertTrue(report["reason"])


class RenderThreadTest(unittest.TestCase):
    def test_cli_uses_same_tail_window_and_render_thread_slow_frames(self):
        data = ("FrameTime,RenderThreadTime,GameThreadTime\n" + "10,99,99\n" * 100
                + "10,4,50,2,1\n" * 188 + "10,16,1,7,3\n" * 12
                + "FrameTime,RenderThreadTime,GameThreadTime,Exclusive/RenderThread/RDG,"
                  "Exclusive/RenderThread/EventWait\n[HasHeaderRowAtEnd],1\n")
        helper = GameThreadTest()
        report = helper.summarise(data, "--render-thread")
        self.assertNotIn("game_thread", report)
        self.assertEqual(report["frames"], 200)
        self.assertEqual(report["render_thread"]["slow_frames"], 12)
        self.assertEqual(report["render_thread"]["scopes"]["RDG"], {"avg_ms": 2.3, "slow_avg_ms": 7})
        self.assertEqual(report["render_thread"]["scopes"]["EventWait"], {"avg_ms": 1.12, "slow_avg_ms": 3})
        self.assertNotIn("render_thread", helper.summarise(data))

    def test_missing_and_invalid_render_data_is_not_claimed(self):
        self.assertFalse(perf_baseline.render_thread_breakdown({}, 0)["available"])
        cols = {"RenderThreadTime": [1, 2], "Exclusive/RenderThread/Good": [0, 1],
                "Exclusive/RenderThread/Bad": [float("nan"), 1], "Exclusive/RenderThread/Short": [1],
                "Exclusive/GameThread/Unrelated": [1, 1]}
        r = perf_baseline.render_thread_breakdown(cols, 0)
        self.assertEqual(r["scopes"], {"Good": {"avg_ms": .5, "slow_avg_ms": 1}})
        self.assertEqual(r["invalid_scopes"], ["Bad", "Short"])


class GPUPassTest(unittest.TestCase):
    def run_cli(self, text, *flags):
        with tempfile.TemporaryDirectory() as root:
            path = Path(root) / "gpu.csv"
            path.write_text(text, encoding="utf-8")
            args = ["perf_baseline.py", "--summarise", str(path), "--warmup", "1", "--seconds", "2", *flags]
            output = io.StringIO()
            with patch.object(sys, "argv", args), contextlib.redirect_stdout(output):
                self.assertEqual(perf_baseline.main(), 0)
            return json.loads(output.getvalue())

    def test_gpu_passes_use_the_same_measured_frames(self):
        text = ("FrameTime,GPUTime,GPU/Lumen,GPU/Lights,GPU/Inactive,GPU/Invalid\n"
                + "10,99,90,9,0,9\n" * 100 + "10,8,4,0,0,1\n" * 199 + "10,8,4,2,0,\n")
        self.assertNotIn("gpu_passes", self.run_cli(text))
        report = self.run_cli(text, "--gpu-passes")
        self.assertEqual(report["frames"], 200)
        stats = report["gpu_passes"]
        self.assertTrue(stats["available"])
        self.assertEqual(stats["passes"]["Lumen"], {"avg_ms": 4, "p95_ms": 4, "active_frames": 200})
        self.assertEqual(stats["passes"]["Lights"], {"avg_ms": .01, "p95_ms": 0, "active_frames": 1})
        self.assertNotIn("Inactive", stats["passes"])
        self.assertEqual(stats["invalid_passes"], {"Invalid": 1})
        json.dumps(stats, allow_nan=False)

    def test_missing_gpu_passes_are_not_zero_filled(self):
        for header, row in (("FrameTime,GPUTime", "10,8"), ("FrameTime,GPUTime,GPU/Bad", "10,8,nan"),
                            ("FrameTime,GPUTime,GPU/Inactive", "10,8,0")):
            with self.subTest(header=header):
                result = self.run_cli(header + "\n" + (row + "\n") * 300, "--gpu-passes")
                self.assertFalse(result["gpu_passes"]["available"])
                self.assertEqual(result["gpu_passes"]["passes"], {})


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

    def test_complete_capture_ends_with_its_header_and_one_metadata_row(self):
        frames = "FrameTime,GPUTime\n" + "16,10\n" * 150
        end = "FrameTime,GPUTime\n[HasHeaderRowAtEnd],1\n"
        self.assertEqual(self.summarise(frames + end)["frames"], 150)
        with self.assertRaises(SystemExit):  # anywhere else it is a damaged timeline
            self.summarise(frames + "[HasHeaderRowAtEnd],1\n" + "16,10\n" + end)

    def test_reject_ambiguous_or_damaged_timeline(self):
        for data in ("", "GPUTime\n16\n", "FrameTime,GPUTime\n16,10\nGPUTime,FrameTime\n", "FrameTime,FrameTime\n" + "16,16\n" * 100,
                     *("FrameTime,GPUTime\n" + "16,12\n" * 125 + bad + ",11\n"
                       for bad in ("", "nan", "inf", "-1", "0", "oops"))):
            with self.subTest(last=data[-12:]), self.assertRaisesRegex(SystemExit, "FrameTime"):
                self.summarise(data)


if __name__ == "__main__":
    unittest.main()
