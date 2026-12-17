"""Offline path envelopes and startup contract. Recast and bot movement require UE."""
import math
from pathlib import Path
import unittest

import rixe_estuaire as level

ROOT = Path(__file__).resolve().parents[1]


def surface(x, y):
    top = -math.inf
    for p in PARTS:
        dx, dy = abs(x-p["x"]), abs(y-p["y"])
        if p["pitch"]:
            angle = math.radians(p["pitch"])
            run = p["sx"] * math.cos(angle)
            centre = abs(p["x"]) + p["sz"]/2 * math.sin(angle)
            offset = centre + run/2 - abs(x)
            if -0.01 <= offset <= run+0.01 and dy <= p["sy"]/2:
                top = max(top, offset * math.tan(angle))
        elif dx <= p["sx"]/2 and dy <= p["sy"]/2 and p["z"] < 500:
            top = max(top, p["z"] + p["sz"])
    return top


PARTS = level.layout()


class Estuaire(unittest.TestCase):
    def traverse(self, points):
        for (x, y, z), (a, b, c) in zip(points, points[1:]):
            steps = max(1, math.ceil(math.dist((x, y), (a, b))/25))
            for i in range(steps+1):
                t = i/steps
                for u, v in ((0, 0), (55, 0), (-55, 0), (0, 55), (0, -55)):
                    px, py = x+(a-x)*t+u, y+(b-y)*t+v
                    self.assertAlmostEqual(surface(px, py), z+(c-z)*t, delta=20, msg=str((px, py)))

    def test_starts_to_three_crossings(self):
        self.assertEqual(PARTS, level.layout())
        for team, side in (("RED", -1), ("BLUE", 1)):
            starts = [(x, y) for tag, x, y, yaw in level.SPAWNS if tag == team]
            self.assertEqual(len(set(starts)), 6)
            for x, y in starts:
                for dx in (-235, 0, 235):
                    for dy in (-235, 0, 235):
                        self.assertEqual(surface(x+dx, y+dy), 0)
                for route in (
                    [(2800,-1850,0),(1800,-1850,0),(900,-1850,300),
                     (400,-1850,300),(400,-1250,300),(0,-1250,300)],
                    [(2800,-1850,0),(2100,-1850,0),(2100,-700,0),(0,-700,0)],
                    [(2800,1700,0),(1600,1700,0),(1600,1200,0),(0,1200,0)],
                    [(2800,1700,0),(2100,1700,0),(2100,100,0),(500,100,0),
                     (500,650,0),(0,650,0)],
                ):
                    self.traverse([(x,y,0)] + [(side*a,b,c) for a,b,c in route])

    def test_existing_startup_path(self):
        cpp = (ROOT/"Source/fps/Private/RixeGraphicsPresets.cpp").read_text(encoding="utf8")
        init = cpp.split("void URixeGraphicsSubsystem::Initialize(", 1)[1].split("\n}", 1)[0]
        self.assertLess(init.index("State.Load(StatePath())"), init.index("ApplyAndSave();"))
        apply = cpp.split("void URixeGraphicsSubsystem::ApplyAndSave()", 1)[1].split("\n}", 1)[0]
        self.assertLess(apply.index("Resolve(State.Values, Caps, Fallbacks)"),
                        apply.index("ApplyToEngine(Applied, true)"))
        self.assertNotRegex(Path(level.__file__).read_text(encoding="utf8"),
                            r"(?i)scalability|console_command|screenpercentage|postprocess|gamesettings|preset")


if __name__ == "__main__":
    unittest.main()
