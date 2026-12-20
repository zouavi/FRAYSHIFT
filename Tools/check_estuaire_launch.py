"""Read a private Estuaire -game log after rixe.gfx.Show and rixe.test.report."""
from pathlib import Path
import argparse
import re

NAMES = dict(Balanced="Équilibré", UltraPerformance="Ultra performance",
             Performance="Performance", High="Qualité élevée",
             VeryHigh="Très haute qualité", Ultra="Ultra", Custom="Personnalisé")


def check(log, choice, custom=None):
    if re.search(r"Fatal error|Ensure condition failed|Blueprint Runtime Error|TravelFailure|NetworkFailure", log):
        raise ValueError("runtime failure")
    if "Match rules: first team" not in log or not re.search(r"mode=host map=Lvl_RixeEstuaire time=\d+ pawn=(?!none\b)\S+", log):
        raise ValueError("missing Estuaire match report")
    loaded = re.findall(r"LogRixeGraphics: Graphics: (.*?) \((saved choice|first start, default preset)\)", log)
    active = re.findall(r"LogRixeGraphics: Display: Active: (.+)", log)
    if len(loaded) != 1 or active != [loaded[0][0]] or active[0].split(" : ")[0] != NAMES[choice]:
        raise ValueError(f"wrong startup choice {loaded}, {active}")
    if choice != "Balanced" and loaded[0][1] != "saved choice":
        raise ValueError("unexpected default")
    values = {}
    for phase in ("requested", "applied", "engine"):
        rows = re.findall(r"LogRixeGraphics: Display:\s+" + phase + r":\s+(ViewDistance=.+)", log)
        if len(rows) != 1:
            raise ValueError(f"missing or duplicate {phase}")
        values[phase] = dict(re.findall(r"(\w+)=(\d+)", rows[0]))
    actual = values["engine"]
    if len(actual) != 12 or actual != {k:v for k,v in values["applied"].items() if k != "HardwareRayTracing"}:
        raise ValueError(f"engine mismatch {values}")
    if choice == "Custom" and (not custom or values["requested"] != custom):
        raise ValueError(f"custom settings mismatch {values}")
    return values


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("choice", choices=NAMES)
    parser.add_argument("--custom", help="expected requested values as space-separated Key=Number pairs")
    args = parser.parse_args()
    print(check(args.log.read_text(encoding="utf-8-sig", errors="replace"), args.choice,
                dict(re.findall(r"(\w+)=(\d+)", args.custom or ""))))
