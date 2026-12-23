"""Every packaged test asks Windows whether a game already runs; the answer must be read as bytes (portable)."""
import ast
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parent


def tasklist_calls():
    for path in sorted(TOOLS.glob("*.py")):
        for node in ast.walk(ast.parse(path.read_text(encoding="utf-8"), str(path))):
            if isinstance(node, ast.Call) and node.args and isinstance(node.args[0], ast.List):
                first = node.args[0].elts[0] if node.args[0].elts else None
                if isinstance(first, ast.Constant) and first.value == "tasklist":
                    yield path.name, node


class BusyCheckTests(unittest.TestCase):
    def test_tasklist_output_is_read_as_bytes(self):
        """A French Windows answers in an OEM code page: read as text, it stops the test under Python's UTF-8 mode."""
        calls = list(tasklist_calls())
        self.assertGreaterEqual(len(calls), 20)
        decoded = [name for name, call in calls if {k.arg for k in call.keywords} & {"text", "encoding", "universal_newlines"}]
        self.assertEqual(decoded, [])


if __name__ == "__main__":
    unittest.main()
