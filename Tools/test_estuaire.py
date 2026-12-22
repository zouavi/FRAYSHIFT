"""Offline path envelopes and startup contract. Recast and bot movement require UE."""
import math
from pathlib import Path
import unittest

from check_estuaire_bots import observations
from check_estuaire_launch import check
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

    def test_gallery_guard_and_through_route(self):
        # Both ramps and the narrow passage between the bend and the screen.
        self.traverse([(-2100,-1610,0), (-1800,-1610,0), (-900,-1610,300),
                       (900,-1610,300), (1800,-1610,0), (2100,-1610,0)])
        rail = next(p for p in PARTS if p["label"] == "Gallery_Rail")
        guard = level.part("Original", 0, -995, 1200, 30, 95, "brass", 300)
        self.assertEqual(rail["z"] + rail["sz"], 395)
        self.assertLess(rail["sz"], 12)
        for p in [rail, *level.hall_details()]:
            self.assertIn(p["mat"], level.PALETTE)
            self.assertIn(p["mesh"], (level.CUBE, level.CYLINDER))
            if p["label"].startswith("Gallery_"):
                for axis in ("x", "y"):
                    self.assertLessEqual(2*abs(p[axis]-guard[axis])+p["s"+axis], guard["s"+axis])
                self.assertGreaterEqual(p["z"], guard["z"])
                self.assertLessEqual(p["z"]+p["sz"], guard["z"]+guard["sz"])

    def test_idle_bot_is_not_a_crossing(self):
        def point(x, y, z):
            return ("Lvl_RixeEstuaire:PersistentLevel.BP_ShooterNPC_C_1.CollisionCylinder."
                    f"RelativeLocation = (X={x},Y={y},Z={z})")

        spawn = point(-2800, 220, 98)
        self.assertEqual(observations(spawn*10)[0], set())
        self.assertFalse(observations(point(0,-1240,398))[1])
        self.assertFalse(observations(spawn+point(0,-1240,98))[1])
        sides, lanes = observations(spawn+point(-2150,-1750,98)+point(0,-1240,398))
        self.assertEqual(sides, {"RED"})
        self.assertEqual(set(lanes), {"gallery"})

    def test_detect_engine_mismatch_even_when_menu_matches(self):
        fields = ("ViewDistance=2 AntiAliasing=1 Shadows=1 GI=0 Reflections=1 PostProcess=2 "
                  "Textures=2 Effects=2 Foliage=2 Shading=2 Landscape=2 ResolutionScale=75%")
        log = """Match rules: first team to 100
Report: world=1 mode=host map=Lvl_RixeEstuaire time=3 pawn=BP_ShooterCharacter_C
LogRixeGraphics: Graphics: Performance (saved choice)
LogRixeGraphics: Display: Active: Performance
LogRixeGraphics: Display: requested: {0} HardwareRayTracing=0
LogRixeGraphics: Display: applied: {0} HardwareRayTracing=0
LogRixeGraphics: Display: engine: {0}""".format(fields)
        self.assertEqual(check(log, "Performance")["engine"]["Shadows"], "1")
        with self.assertRaisesRegex(ValueError, "engine mismatch"):
            check(log[:-3]+"0%", "Performance")
        with self.assertRaisesRegex(ValueError, "wrong startup"):
            check(log, "Balanced")

    def test_existing_startup_path(self):
        cpp = (ROOT/"Source/fps/Private/RixeGraphicsPresets.cpp").read_text(encoding="utf8")
        init = cpp.split("void URixeGraphicsSubsystem::Initialize(", 1)[1].split("\n}", 1)[0]
        # A game instance can be initialized before UGameEngine allows scalability changes.
        early = init.index("!GEngine->IsInitialized()")
        deferred = init.index("GetOnPostEngineInit().AddWeakLambda(this, ")
        self.assertLess(init.index("State.Load(StatePath())"), early)
        self.assertLess(init.index("if (GIsEditor)"), early)
        self.assertLess(early, deferred)
        # The deferred start and the direct one do the same: the working display first, then the settings.
        later, direct = init[deferred:].split("return;", 1)
        for start in (later, direct):
            self.assertEqual(start.count("ApplyAndSave();"), 1)
            self.assertLess(start.index("RestoreDisplay();"), start.index("ApplyAndSave();"))
        self.assertNotIn("ApplyAndSave();", init[:deferred])
        shutdown = cpp.split("void URixeGraphicsSubsystem::Deinitialize()", 1)[1].split("\n}", 1)[0]
        self.assertIn("GetOnPostEngineInit().RemoveAll(this)", shutdown)
        apply = cpp.split("void URixeGraphicsSubsystem::ApplyAndSave()", 1)[1].split("\n}", 1)[0]
        self.assertLess(apply.index("Resolve(State.Values, Caps, Fallbacks)"),
                        apply.index("ApplyToEngine(Applied, true)"))
        self.assertNotRegex(Path(level.__file__).read_text(encoding="utf8"),
                            r"(?i)scalability|console_command|screenpercentage|postprocess|gamesettings|preset")


if __name__ == "__main__":
    unittest.main()
