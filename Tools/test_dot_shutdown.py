import contextlib, io, unittest, tempfile
from pathlib import Path
import net_convergence_test as n
from test_net_convergence import game

# Shared intended end 1058s; host and another client run to 1065s during teardown.
def trim(log, cutoff):
    return '\n'.join(line for line in log.splitlines() if not (m:=n.WHERE.search(line)) or float(m.group(1)) <= cutoff)

class ShutdownCutoffTest(unittest.TestCase):
    def judge_case(self, cutoff, stop_at=None):
        logs={'host':game(), 'Axolotl':trim(game(0.2),cutoff), 'Quetzal':game(own='2')}
        with contextlib.redirect_stdout(io.StringIO()):
            if stop_at is None: return n.judge(logs)
            return n.judge(logs,stop_at=stop_at)

    def test_existing_analyzer_reproduces_terminal_stagger(self):
        problems,_=self.judge_case(1058.0)
        self.assertIn('Axolotl, match 2: no character during 6.9 s while the match went on',problems)

    def test_intentional_stop_does_not_count_cleanup(self):
        problems,unsure=self.judge_case(1058.0,1058.0)
        self.assertEqual([],problems)
        self.assertEqual(["Quetzal, match 1: the player only walked 0 m", "Quetzal, match 2: the player only walked 0 m"],unsure)

    def test_missing_samples_before_stop_still_fails(self):
        problems,_=self.judge_case(1052.0,1058.0)
        self.assertIn('Axolotl, match 2: no character during 6.0 s while the match went on',problems)

    def test_all_clients_stopping_early_still_fails(self):
        logs={'host':game(), 'Axolotl':trim(game(0.2),1052.0), 'Quetzal':trim(game(own='2'),1052.0)}
        with contextlib.redirect_stdout(io.StringIO()):
            problems,_=n.judge(logs,stop_at=1058.0)
        self.assertIn('Axolotl, match 2: no character during 6.0 s while the match went on',problems)
        self.assertIn('Quetzal, match 2: no character during 6.0 s while the match went on',problems)

    def test_old_log_without_marker_remains_conservative(self):
        problems,_=self.judge_case(1052.0)
        self.assertIn('Axolotl, match 2: no character during 12.9 s while the match went on',problems)

    def test_cutoff_marker_validation(self):
        with tempfile.TemporaryDirectory() as d:
            folder=Path(d)
            self.assertIsNone(n.read_stop_at(folder))
            marker=folder/n.STOP_AT
            for invalid in ['nan','inf','-1','abc','0']:
                marker.write_text(invalid,encoding='utf-8')
                self.assertIsNone(n.read_stop_at(folder))
            marker.write_text('1058.000',encoding='utf-8')
            self.assertEqual(1058.0,n.read_stop_at(folder))
            (folder/n.FAILURE).write_text('a game closed before the end',encoding='utf-8')
            self.assertIsNone(n.read_stop_at(folder))
