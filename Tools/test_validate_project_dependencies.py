"""Isolated tests for the optional generator dependency check of validate_project.py.

numpy and scipy are never imported: their presence is simulated through find_spec.
"""
from __future__ import annotations

import ast
import contextlib
import importlib.util
import io
import os
import sys
import unittest
from pathlib import Path
from unittest import mock

SCRIPT = Path(__file__).resolve().with_name("validate_project.py")
_spec = importlib.util.spec_from_file_location("validate_project_under_test", SCRIPT)
validate_project = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(validate_project)


def simulate(missing: tuple[str, ...], ci: str | None):
    """Patch module lookup and the CI variable for one check."""
    stack = contextlib.ExitStack()
    stack.enter_context(mock.patch.object(
        validate_project.importlib.util, "find_spec",
        side_effect=lambda name, package=None: None if name in missing else object(),
    ))
    stack.enter_context(mock.patch.dict(os.environ))
    os.environ.pop("CI", None)
    if ci is not None:
        os.environ["CI"] = ci
    return stack


def run_check(missing: tuple[str, ...], ci: str | None) -> tuple[bool, str]:
    output = io.StringIO()
    with simulate(missing, ci), contextlib.redirect_stdout(output):
        available = validate_project.generator_dependencies_available()
    return available, output.getvalue()


ABSENT_CASES = (("numpy",), ("scipy",), ("numpy", "scipy"))


class GeneratorDependencyTests(unittest.TestCase):
    def test_both_present_runs_generators_locally_and_in_ci(self):
        for ci in (None, "true"):
            with self.subTest(ci=ci):
                self.assertEqual(run_check((), ci), (True, ""))

    def test_local_absence_is_reported_as_partial(self):
        for missing in ABSENT_CASES:
            # An empty CI variable counts as local, as before.
            for ci in (None, ""):
                with self.subTest(missing=missing, ci=ci):
                    available, output = run_check(missing, ci)
                    self.assertFalse(available)
                    self.assertTrue(output.startswith("PARTIAL:"), output)
                    self.assertIn("SKIPPED", output)
                    self.assertIn(f"missing {', '.join(missing)};", output)
                    self.assertNotIn("OK:", output)

    def test_ci_absence_fails_and_names_the_module(self):
        for missing in ABSENT_CASES:
            with self.subTest(missing=missing):
                with self.assertRaises(SystemExit) as caught:
                    run_check(missing, "true")
                message = str(caught.exception.code)
                self.assertTrue(message.startswith("FAILED:"), message)
                self.assertIn(f"missing in CI: {', '.join(missing)} ", message)


class MainWiringTests(unittest.TestCase):
    """Run only the dependency guard of main() and the import that follows it."""

    def run_guard_and_import(self, missing: tuple[str, ...], ci: str | None) -> None:
        tree = ast.parse(SCRIPT.read_text(encoding="utf-8"))
        main = next(node for node in tree.body if isinstance(node, ast.FunctionDef) and node.name == "main")
        start = next(
            index for index, node in enumerate(main.body)
            if isinstance(node, ast.If) and "generator_dependencies_available" in ast.dump(node.test)
        )
        main.body = main.body[start:start + 2]
        self.assertIsInstance(main.body[1], ast.Import)
        self.assertEqual([alias.name for alias in main.body[1].names], ["rixe_weapons"])
        namespace = dict(vars(validate_project))
        exec(compile(ast.Module(body=[main], type_ignores=[]), str(SCRIPT), "exec"), namespace)

        class BrokenDependency:
            """Import hook standing in for an installed but damaged scipy."""

            def find_spec(self, name, path=None, target=None):
                if name == "rixe_weapons":
                    raise ImportError("damaged scipy installation")
                return None

        with mock.patch.dict(sys.modules), mock.patch.object(sys, "meta_path", [BrokenDependency(), *sys.meta_path]):
            sys.modules.pop("rixe_weapons", None)
            with simulate(missing, ci), contextlib.redirect_stdout(io.StringIO()):
                namespace["main"]()

    def test_broken_installed_module_is_not_masked(self):
        for ci in (None, "true"):
            with self.subTest(ci=ci), self.assertRaisesRegex(ImportError, "damaged scipy"):
                self.run_guard_and_import((), ci)

    def test_local_absence_stops_before_the_generator_import(self):
        self.run_guard_and_import(("scipy",), None)

    def test_ci_absence_fails_before_the_generator_import(self):
        with self.assertRaisesRegex(SystemExit, "FAILED: .*scipy"):
            self.run_guard_and_import(("scipy",), "true")


if __name__ == "__main__":
    unittest.main()
