"""Portable checks of the test-only FSR workaround (no Unreal process)."""
import argparse
import ast
from pathlib import Path
import unittest
from unittest.mock import patch

import match_rules_test as match
import net_lobby_gungame_test as lobby
import packaged_restore_test as restore
import packaged_suite as suite

TOOLS = Path(__file__).resolve().parent
HEADLESS = {
    "colours_test.py", "death_recap_test.py", "match_rules_test.py",
    "net_address_privacy_test.py", "net_capacity_test.py", "net_conditions_test.py",
    "net_convergence_test.py", "net_lobby_gungame_test.py", "net_moderation_test.py",
    "net_name_test.py", "net_pings_test.py", "net_private_game_test.py",
    "net_quit_credit_test.py", "net_rejoin_test.py", "packaged_join_restart_test.py",
    "packaged_restore_test.py", "respawn_weapon_test.py",
}


def assigned_expression(module, name):
    """Extract the actual launcher's conditional view expression, without launching it."""
    tree = ast.parse(Path(module.__file__).read_text(encoding="utf-8"))
    return next(node.value for node in ast.walk(tree) if isinstance(node, ast.Assign)
                and any(isinstance(target, ast.Name) and target.id == name for target in node.targets))


def view(module, name, windowed, **locals_):
    expr = ast.Expression(assigned_expression(module, name))
    return eval(compile(expr, module.__file__, "eval"), vars(module),
                {"args": argparse.Namespace(windowed=windowed), **locals_})


class NullRHITest(unittest.TestCase):
    def test_shared_arguments(self):
        self.assertEqual(getattr(match, "NULL_RHI_ARGS", None), ("-nullrhi", "-DisablePlugins=FSR"))
        self.assertEqual(getattr(match, "NULL_RHI", "").split(), list(match.NULL_RHI_ARGS))

    def test_all_packaged_headless_launchers_use_shared_options(self):
        scripts = {options[0] for options in suite.SUITE.values()}
        self.assertTrue(HEADLESS <= scripts)
        for script in sorted(scripts):
            with self.subTest(script=script):
                tree = ast.parse((TOOLS / script).read_text(encoding="utf-8"))
                # Ignore docstrings and the one central constant definition, not executable flags.
                if (tree.body and isinstance(tree.body[0], ast.Expr)
                        and isinstance(tree.body[0].value, ast.Constant)):
                    tree.body.pop(0)
                tree.body = [node for node in tree.body if not (
                    script == "match_rules_test.py" and isinstance(node, ast.Assign)
                    and any(isinstance(t, ast.Name) and t.id == "NULL_RHI_ARGS" for t in node.targets))]
                raw = [node.value for node in ast.walk(tree) if isinstance(node, ast.Constant)
                       and isinstance(node.value, str) and ("-nullrhi" in node.value.lower()
                                                          or "-disableplugins=fsr" in node.value.lower())]
                self.assertEqual([], raw, "Use the shared paired options, not independent flags")
                uses = any(isinstance(node, ast.Name) and node.id in ("NULL_RHI", "NULL_RHI_ARGS")
                           and isinstance(node.ctx, ast.Load) for node in ast.walk(tree))
                self.assertEqual(script in HEADLESS, uses)

    def test_match_client_retains_windowed_alternative(self):
        self.assertEqual(view(match, "client_view", False), ["-nullrhi", "-DisablePlugins=FSR"])
        self.assertEqual(view(match, "client_view", True),
                         ["-windowed", "-ResX=960", "-ResY=540", "-WinX=40", "-WinY=40"])

    def test_lobby_host_retains_windowed_alternative(self):
        self.assertEqual(view(lobby, "view", True, role="host"),
                         "-windowed -ResX=960 -ResY=600 -WinX=40 -WinY=40")
        for windowed, role in ((False, "host"), (True, "guest"), (False, "guest")):
            with self.subTest(windowed=windowed, role=role):
                self.assertEqual(view(lobby, "view", windowed, role=role).split(),
                                 ["-nullrhi", "-DisablePlugins=FSR"])

    def test_restore_command_only_disables_fsr_without_rendering(self):
        with patch.object(restore.subprocess, "Popen") as popen:
            for windowed in (False, True):
                restore.Game(Path("fps.exe"), Path("test-profile"), Path("synthetic.log"),
                             ["rixe.test.report 1"], "-windowed" if windowed else "",
                             windowed=windowed)
                command = popen.call_args.args[0]
                self.assertEqual(not windowed, "-nullrhi" in command)
                self.assertEqual(not windowed, "-DisablePlugins=FSR" in command)
