"""Cross-check the ability index, Unreal assertion labels and a completed automation log."""
import argparse
import csv
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent
TESTS = HERE.parents[1] / "Source/GardenOfRealms/Private/Tests"
ORDER_TEST = "GardenOfRealms.Abilities.OrderCoverage"
DECLARATION = re.compile(r'^\s*IMPLEMENT_SIMPLE_AUTOMATION_TEST\(\w+,\s*"([^"]+)"', re.M)
ASSERTION = re.compile(r'\bTest(?:True|False|Equal|Null|NotNull)\((?:\*FString::Printf\()?TEXT\("([^"]+)"\)')
RESULT = re.compile(r"LogAutomationController: [^\n]*Test Completed\. Result=\{([^}]+)\}[^\n]*Path=\{([^}]+)\}")


def by_id(path):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        rows = {}
        for row in csv.DictReader(stream):
            key = row["AbilityId"]
            if not key or key in rows:
                raise ValueError(f"{path.name} duplicate or missing ID {key!r}")
            rows[key] = row
        return rows


def source_labels():
    labels = {}
    for path in TESTS.glob("*.cpp"):
        code = re.sub(r"//[^\n]*|/\*.*?\*/", "", path.read_text(encoding="utf-8-sig"), flags=re.S)
        parts = DECLARATION.split(code)
        for name, body in zip(parts[1::2], parts[2::2]):
            if name in labels:
                raise ValueError(f"Duplicate test {name}")
            labels[name] = set(ASSERTION.findall(body))
    return labels


def verify(catalog, index, labels, log):
    if catalog.keys() != index.keys() or len(index) != 86:
        raise ValueError(f"Expected 86 abilities. Missing {catalog.keys() - index.keys()}, extra {index.keys() - catalog.keys()}")
    required = {ORDER_TEST}
    for key, row in index.items():
        test = row["TestPath"]
        if row["NameZh"] != catalog[key]["NameZh"] or not row["CheckZh"].strip():
            raise ValueError(f"{key} name or checkpoint missing or stale")
        if test == ORDER_TEST or row["Assertion"] not in labels.get(test, set()):
            raise ValueError(f"{key} check the effect test and its assertion in {test}")
        required.add(test)

    # Shared parameterized tests report a single result for all their cases.
    results = {}
    for outcome, test in RESULT.findall(log):
        if test in results or outcome != "Success":
            raise ValueError(f"Duplicate or unsuccessful result for {test}")
        results[test] = outcome
    if required - results.keys():
        raise ValueError(f"Missing results for {sorted(required - results.keys())}")
    if re.findall(r"TEST COMPLETE\. EXIT CODE:\s*(-?\d+)", log) != ["0"] or "LogAutomationController: Error:" in log:
        raise ValueError("Expected a single completed automation run without controller errors")
    verify_events(index, log)
    return len(required) - 1


def verify_events(index, log):
    """Attribute each runtime observation to its own Unreal test, including shared tests."""
    effects = set()
    orders = set()
    active = None
    events = re.compile(r"LogAutomationController: (BeginEvents|EndEvents|AbilityEffect|AbilityOrder): (\S+)\s*$")
    for line in log.splitlines():
        match = events.search(line)
        if not match:
            continue
        event, value = match.groups()
        if event == "BeginEvents":
            if active is not None:
                raise ValueError(f"Unclosed events for {active}")
            active = value
        elif event == "EndEvents":
            if active != value:
                raise ValueError(f"Unexpected events ending for {value}")
            active = None
        elif value not in index:
            raise ValueError(f"Unexpected ability {value}")
        elif event == "AbilityOrder":
            if active != ORDER_TEST or value in orders:
                raise ValueError(f"Duplicate or misplaced order check for {value}")
            orders.add(value)
        else:
            if active != index[value]["TestPath"]:
                raise ValueError(f"Misplaced effect check for {value} in {active}")
            # Repeated casts and research variants can cover the same ability.
            effects.add(value)
    if active is not None:
        raise ValueError(f"Unclosed events for {active}")
    for name, observed in (("effect", effects), ("order", orders)):
        missing = sorted(index.keys() - observed)
        if missing:
            raise ValueError(f"Missing {name} observations for {missing}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, help="Unreal automation log from a full GardenOfRealms run")
    args = parser.parse_args()
    try:
        count = verify(by_id(HERE.parent / "Data/Abilities.csv"), by_id(HERE / "AbilityCoverage.csv"),
                       source_labels(), args.log.read_text(encoding="utf-8-sig"))
    except (KeyError, OSError, ValueError, csv.Error) as error:
        parser.error(str(error))
    print(f"86 abilities observed in {count} effect tests and OrderCoverage. All referenced tests passed.")
