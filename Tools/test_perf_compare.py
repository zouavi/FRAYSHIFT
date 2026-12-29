"""Portable Phase 2 comparison tests with synthetic profiler data and host logs."""
from __future__ import annotations

import contextlib
import io
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import Mock, patch

import perf_baseline as baseline
import perf_compare as compare


def host_log(map_name="arena", preset="balanced"):
    return (
        "LogRixeGraphics: Graphics: Équilibré (first start, default preset), 0 saved configuration(s)\n"
        "LogRixeMatch: Match rules: first team to 1000, time limit 600 s.\n"
        f"LogRixeGraphics: Display: Active: {compare.PRESETS[preset]}\n"
        "LogRixeGraphics: Display:   engine:    ViewDistance=2 AntiAliasing=1 GI=0 ResolutionScale=75%\n"
        "LogRixeGraphics: Display:   cvars:     r.Lumen.DiffuseIndirect.Allow=0 r.Lumen.Reflections.Allow=0\n"
        "LogRixeGraphics: Display:   weapon models: level 2 of 4\n"
        "LogRixeGraphics: Display:   ray tracing: r.RayTracing.Enable=0 r.Lumen.HardwareRayTracing=0 IsRayTracingEnabled=0\n"
        f"LogRixeTest: Report: world=7 mode=host map={Path(baseline.MAPS[map_name]).name} "
        "time=30 pawn=Player team=1 widgets[]\n"
        f"LogCsvProfiler: Display:   {baseline.CAPTURE_END} : 0.019 seconds\n"
    )


class ComparisonTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()
        self.out = self.root / "output"
        for role in ("reference", "candidate"):
            exe = self.root / role / "fps/Binaries/Win64/fps.exe"
            exe.parent.mkdir(parents=True)
            exe.touch()

    def run_comparison(self, launch, map_name="arena", preset="balanced"):
        argv = ["perf_compare.py", "--reference", str(self.root / "reference"),
                "--candidate", str(self.root / "candidate"), "--out", str(self.out),
                "--map", map_name, "--preset", preset]
        with (patch.object(sys, "argv", argv), patch.object(baseline.subprocess, "Popen", side_effect=launch),
              patch.object(baseline.subprocess, "run", return_value=Mock(stdout=b"", returncode=0)),
              patch.object(baseline.time, "sleep"), contextlib.redirect_stdout(io.StringIO())):
            compare.main()

    def write_capture(self, argv, gt, pawns=20, map_name="arena", preset="balanced"):
        folder = Path(next(arg.split("=", 1)[1] for arg in argv if arg.startswith("-UserDir=")))
        self.assertEqual(folder.parent, self.out)
        self.assertFalse(any(folder.iterdir()))
        self.assertIn(f"{baseline.MAPS[map_name]}?listen", argv)
        self.assertIn("-ini:Engine:[ConsoleVariables]:rixe.match.ScoreLimit=1000", argv)
        cmd = next(arg for arg in argv if arg.startswith("-ExecCmds="))
        self.assertIn("rixe.gfx.Show" if preset == "balanced" else
                      "rixe.gfx.Preset " + ("perf" if preset == "performance" else preset), cmd)
        self.assertIn("rixe.test.report 30", cmd)
        self.assertIn("TeamSize 10", cmd)
        self.assertTrue(cmd.endswith(", csv.ForceExit 1, rixe.test.after 85 csvprofile stop"))
        self.assertIn("-ExitAfterCsvProfiling", argv)
        log = folder / "Saved/Logs" / f"perf_{map_name}_team10.log"
        self.assertIn(f"-log={log.name}", argv)
        log.parent.mkdir(parents=True)
        log.write_text(host_log(map_name, preset), encoding="utf-8")
        csv = folder / "Saved/Profiling/CSV/capture.csv"
        csv.parent.mkdir(parents=True)
        csv.write_text("FrameTime,GameThreadTime,GPUTime,Ticks/RixeCharacterMovement,GPU/Lights\n"
                       + "25,24,24,2,20\n" * 1000 + f"16,{gt},12,{pawns},2\n" * 3750, encoding="utf-8")
        return Mock(pid=1, **{"poll.return_value": None, "wait.return_value": 0})

    def test_six_isolated_runs_and_paired_medians(self):
        order = []

        def launch(argv):
            role = Path(argv[0]).relative_to(self.root).parts[0]
            order.append(role)
            return self.write_capture(argv, [12, 8, 18, 14, 11, 7][len(order) - 1])

        self.run_comparison(launch)
        self.assertEqual(order, ["reference", "candidate", "candidate", "reference", "reference", "candidate"])
        report = json.loads((self.out / "comparison.json").read_text())
        self.assertEqual(len(list(self.out.glob("*/summary.json"))), 6)
        self.assertEqual(report["medians"]["GameThreadTime_avg"],
                         {"reference": 12, "candidate": 8, "delta": -4, "target": 13, "median_within_target": True})
        self.assertEqual(report["runs"]["candidate"][1]["GameThreadTime_avg"], 18)
        self.assertEqual(report["runs"]["reference"][0]["frames"], 3750)
        self.assertEqual(report["runs"]["reference"][0]["gpu_passes"]["passes"]["Lights"],
                         {"avg_ms": 2, "p95_ms": 2, "active_frames": 3750})
        self.assertEqual(report["medians"]["frame_ms_p95"]["candidate"], 16)

    def test_performance_on_depot_has_no_balanced_target(self):
        self.run_comparison(lambda args: self.write_capture(args, 9, map_name="depot", preset="performance"),
                            "depot", "performance")
        report = json.loads((self.out / "comparison.json").read_text())
        self.assertEqual(report["medians"]["GameThreadTime_avg"], {"reference": 9, "candidate": 9, "delta": 0})

    def test_all_fixed_presets_have_a_comparable_launch(self):
        for preset in ("ultraperf", "high", "veryhigh", "ultra"):
            with self.subTest(preset=preset):
                self.out = self.root / ("output-" + preset)
                self.run_comparison(lambda args: self.write_capture(args, 9, preset=preset), preset=preset)
                report = json.loads((self.out / "comparison.json").read_text())
                self.assertEqual(report["preset"], preset)
                self.assertNotIn("target", report["medians"]["GameThreadTime_avg"])
                self.assertEqual(report["medians"]["frame_ms_p99"]["candidate"], 16)

    def test_active_label_can_use_any_supported_game_locale(self):
        path = self.root / "host.log"
        for preset, names in {
            "ultraperf": ("Ultra performance", "超高性能"),
            "performance": ("Performance", "性能"),
            "balanced": ("Équilibré", "Balanced", "均衡"),
            "high": ("Qualité élevée", "High", "高画质"),
            "veryhigh": ("Très haute qualité", "Very high", "超高画质"),
            "ultra": ("Ultra", "极致"),
        }.items():
            for name in names:
                with self.subTest(preset=preset, label=name):
                    log = host_log().replace("Active: Équilibré", f"Active: {name}")
                    path.write_text(log, encoding="utf-8")
                    self.assertEqual(compare.check_log(path, "arena", preset)["active"], name)
        path.write_text(host_log().replace("Active: Équilibré", "Active: High"), encoding="utf-8")
        with self.assertRaises(SystemExit):
            compare.check_log(path, "arena", "balanced")

    def test_reject_incomplete_or_wrong_log(self):
        path = self.root / "host.log"
        for log in ("", host_log("depot"), host_log(preset="performance"), host_log() * 2,
                    host_log() + "Fatal error", host_log().replace("first start, default preset", "saved choice"),
                    host_log() + "ProcessServerTravel", host_log().replace("pawn=Player", "pawn=none"),
                    host_log().replace("1000,", "100,"), host_log().replace("engine:", "missing:")):
            path.write_text(log, encoding="utf-8")
            with self.subTest(log=log), self.assertRaises(SystemExit):
                compare.check_log(path, "arena", "balanced")

    def test_different_engine_settings_stop_the_comparison(self):
        def launch(argv):
            host = self.write_capture(argv, 10)
            if "candidate" in Path(argv[0]).parts:
                log = self.out / "candidate-1/Saved/Logs/perf_arena_team10.log"
                log.write_text(host_log().replace("GI=0", "GI=1"), encoding="utf-8")
            return host

        with self.assertRaisesRegex(SystemExit, "engine settings differ"):
            self.run_comparison(launch)
        self.assertFalse((self.out / "comparison.json").exists())
        self.assertTrue((self.out / "reference-1/summary.json").exists())

    def test_same_scalability_different_runtime_switches_stop_comparison(self):
        for left, right in (("r.Lumen.Reflections.Allow=0", "r.Lumen.Reflections.Allow=1"),
                            ("IsRayTracingEnabled=0", "IsRayTracingEnabled=1"),
                            ("weapon models: level 2", "weapon models: level 1")):
            with self.subTest(setting=left):
                self.out = self.root / ("output-" + left.split("=")[0].split(":")[0].replace(" ", "-"))

                def launch(argv):
                    host = self.write_capture(argv, 10)
                    if "candidate" in Path(argv[0]).parts:
                        log = self.out / "candidate-1/Saved/Logs/perf_arena_team10.log"
                        log.write_text(host_log().replace(left, right), encoding="utf-8")
                    return host

                with self.assertRaisesRegex(SystemExit, "engine settings differ"):
                    self.run_comparison(launch)
                self.assertFalse((self.out / "comparison.json").exists())

    def test_missing_or_duplicate_runtime_diagnostic_is_rejected(self):
        path = self.root / "host.log"
        log = host_log()
        runtime = next(line for line in log.splitlines(keepends=True) if "ray tracing:" in line)
        for replacement in ("", runtime * 2):
            path.write_text(log.replace(runtime, replacement), encoding="utf-8")
            with self.subTest(replacement=replacement), self.assertRaises(SystemExit):
                compare.check_log(path, "arena", "balanced")

    def test_reject_wrong_population(self):
        with self.assertRaisesRegex(SystemExit, "20 moving pawns"):
            self.run_comparison(lambda argv: self.write_capture(argv, 5, pawns=10))
        self.assertFalse((self.out / "comparison.json").exists())

    def test_reject_failed_or_unconfirmed_end_even_with_a_full_csv(self):
        for code, log, message in ((777003, None, "exited with code 777003"),
                                   (0, "LogCore: Engine exit requested (reason: closed)\n", "end of the capture"),
                                   (0, "LogCsvProfiler: Display: Capture Ended. Writing CSV to file\n", "end of the capture"),
                                   (0, "", "end of the capture")):
            with self.subTest(code=code, log=log):
                self.out = self.root / f"output-{code}-{len(log or '')}"

                def launch(argv):
                    host = self.write_capture(argv, 10)
                    host.wait.return_value = code
                    if log is not None:
                        path = self.out / "reference-1/Saved/Logs/perf_arena_team10.log"
                        path.write_text(log, encoding="utf-8")
                    return host

                with self.assertRaisesRegex(SystemExit, message):
                    self.run_comparison(launch)
                self.assertFalse((self.out / "comparison.json").exists())

    def test_reject_ambiguous_capture(self):
        def launch(argv):
            host = self.write_capture(argv, 10)
            (self.out / "reference-1/Saved/Profiling/CSV/other.csv").touch()
            return host

        with self.assertRaisesRegex(SystemExit, "expected one new CSV"):
            self.run_comparison(launch)
        self.assertFalse((self.out / "comparison.json").exists())

    def test_reject_forced_shutdown(self):
        def launch(argv):
            host = self.write_capture(argv, 10)
            host.wait.side_effect = [baseline.subprocess.TimeoutExpired("fps.exe", 60), 1]
            return host

        with self.assertRaisesRegex(SystemExit, "forced host exit"):
            self.run_comparison(launch)
        self.assertFalse((self.out / "comparison.json").exists())

    def test_do_not_reuse_evidence(self):
        self.out.mkdir()
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
            self.run_comparison(lambda _: self.fail("unexpected launch"))

    def test_use_unrounded_values_at_thresholds(self):
        self.run_comparison(lambda args: self.write_capture(args, 13.004))
        report = json.loads((self.out / "comparison.json").read_text())
        self.assertFalse(report["medians"]["GameThreadTime_avg"]["median_within_target"])

    def test_game_thread_targets_depend_on_the_map(self):
        runs = {role: [{"GameThreadTime_avg": 12.5, "GameThreadTime_p95": 16}] * 3
                for role in ("reference", "candidate")}
        for map_name, average, p95, reached in (("arena", 13, 17, True), ("depot", 12, 15, False)):
            with self.subTest(map_name=map_name):
                result = compare.compare(runs, "balanced", map_name)
                self.assertEqual(result["GameThreadTime_avg"]["target"], average)
                self.assertEqual(result["GameThreadTime_avg"]["median_within_target"], reached)
                self.assertEqual(result["GameThreadTime_p95"]["target"], p95)
                self.assertEqual(result["GameThreadTime_p95"]["median_within_target"], reached)

    def test_one_missing_gpu_sample_prevents_a_gpu_verdict(self):
        result = compare.compare({"reference": [{"GPUTime_avg": 9}] * 3,
                                  "candidate": [{"GPUTime_avg": 10}, {}, {"GPUTime_avg": 12}]}, "balanced", "arena")
        self.assertEqual(result["GPUTime_avg"], {"reference": 9, "candidate": None})


if __name__ == "__main__":
    unittest.main()
