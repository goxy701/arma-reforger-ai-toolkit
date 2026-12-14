import argparse
from collections import Counter
import csv
import json
from pathlib import Path
import re


IDENTITY_DOCUMENT = "6676FF9B716402CC"


def inventory(node, path=(), *, ignore_documents=False):
    """Track each prefab under its container, ignoring clothing slot renumbering."""
    items = Counter()
    for storage in node.get("storages", []):
        component = storage["id"].split(":", 1)[0]
        if ignore_documents and component == "SCR_IdentityItemStorageComponent":
            continue
        for item in storage["slots"].values():
            if ignore_documents and item["prefab"] == IDENTITY_DOCUMENT:
                continue
            location = (*path, component, item["prefab"])
            items[location] += 1
            items.update(inventory(item, location, ignore_documents=ignore_documents))
    return items


def prepare(seed, profile, matrix, waist_report, previous_reports, pair_fixture):
    audit = waist_report or seed.parents[2] / "outputs" / "GRS-Waist-Placement-1.0.11.tsv"
    with audit.open(encoding="utf-8-sig", newline="") as file:
        rows = csv.DictReader(file, delimiter="\t")
        magazines = dict.fromkeys(
            row["magazine"] for row in rows if row["pouch"].startswith("{9FF96CE108DDA22B}")
        )
    (profile / "magazines.txt").write_text("\n".join(magazines) + "\n", encoding="utf-8")
    if matrix:
        cases = {}
        sources = [audit]
        if matrix == "full" and previous_reports:
            sources.extend(previous_reports)
        elif matrix == "full":
            work = seed.parents[1]
            names = ["game-pouch-full", "game-pouch-follow-up", "game-pouch-preview-fal2"]
            sources.extend(work / run / "profile" / "pouch-audit.tsv" for run in names)
        for source in sources:
            with source.open(encoding="utf-8-sig", newline="") as file:
                for row in csv.DictReader(file, delimiter="\t"):
                    carrier = row.get("belt", row.get("carrier"))
                    if carrier and row.get("pouch") and row.get("magazine") and row["magazine"] != "-":
                        cases.setdefault((carrier, row["pouch"]), set()).add(row["magazine"])
        with (profile / "pouch-matrix.txt").open("w", encoding="utf-8") as output:
            for (carrier, pouch), variants in sorted(cases.items()):
                output.write(f"@{carrier}|{pouch}\n")
                output.writelines(f"{magazine}\n" for magazine in sorted(variants))
        total = sum(map(len, cases.values()))
        (profile / "pouch-matrix-plan.json").write_text(json.dumps({"cases": total}), encoding="utf-8")

    for number in range(2):
        kit = json.loads((seed / f"input-{number}.json").read_text(encoding="utf-8-sig"))
        kit["faction"] = "US"
        clothing = next(
            storage
            for storage in kit["arsenalLoadout"]["storages"]
            if storage["id"].startswith("SCR_CharacterInventoryStorageComponent:")
        )
        if number == 0:
            paired = pair_fixture or seed.parents[1] / "standalone-tfl-order-placement" / "profile" / "input-0.json"
            pair_kit = json.loads(paired.read_text(encoding="utf-8-sig"))
            equipped = next(
                storage
                for storage in pair_kit["arsenalLoadout"]["storages"]
                if storage["id"].startswith("SCR_CharacterInventoryStorageComponent:")
            )
            grs_belt = "01D4758E17A25811"
            for slot, item in clothing["slots"].items():
                if item["prefab"] == grs_belt:
                    clothing["slots"][slot] = next(
                        source for source in equipped["slots"].values() if source["prefab"] == grs_belt
                    )
                    break
        if number == 1:
            clothing["id"] = "SCR_CharacterInventoryStorageComponent:FFFFFFFFFFFFFFFF"
        (profile / f"input-{number}.json").write_text(
            json.dumps(kit, separators=(",", ":")) + "\n", encoding="utf-8"
        )


def verify(profile, log, server_order):
    with log.open(encoding="utf-8", errors="replace") as lines:
        contents = "".join(line for line in lines if "[BLRSTANDALONE]" in line or "[BLRMATRIX]" in line)
    results = dict(re.findall(r"\[BLRSTANDALONE\] (.+): ([01])\s*$", contents, re.MULTILINE))
    expected = [
        "Native magazine transfer",
        "Stock kit exact save/load",
        "Existing kit 0 applied",
        "Existing kit 1 applied",
        "Waist pair and chest pouch present",
        "60-round magazine rejected by 2AR stays at source",
        "Catalog moves respect native pouch rules",
        "Authoritative arsenal saver wrote a kit",
        "Legacy preset import restored",
        "Preset handoff issues no document",
        "Later ordinary possession can issue a document",
    ]
    if not server_order:
        expected.append("TACO rejects FAL 10-round and keeps source")
    removal_checks = [
        "Pouch to cargo leaves pouch empty and spare untouched",
        "Pouch to ground leaves pouch empty and spare untouched",
    ]
    if not server_order or any(name in results for name in removal_checks):
        expected.extend(removal_checks)
    for index in range(4):
        if server_order:
            checks = ["native waist rejection keeps ground source", "native waist rejection keeps carried source"]
        else:
            checks = ["ground to selected waist", "pouch to pouch", "native automatic Add", "full target keeps source"]
            if index < 3:
                checks += ["counts as FAL reserve"]
            if index in (1, 2):
                checks += ["waist to chest", "chest to waist"]
        expected.extend(f"Magazine {index} {check}" for check in checks)

    failures = 0
    for name in expected:
        passed = results.get(name) == "1"
        failures += not passed
        print(f"{'PASS' if passed else 'FAIL'} {name}")

    for number in range(2):
        expected_kit = json.loads((profile / f"input-{number}.json").read_text(encoding="utf-8"))
        result = profile / f"restored-{number}.json"
        if not result.is_file():
            failures += 1
            print(f"FAIL respawn kit {number}: no result file")
            continue
        actual_kit = json.loads(result.read_text(encoding="utf-8-sig"))
        wanted = inventory(expected_kit["arsenalLoadout"], ignore_documents=True)
        actual = inventory(actual_kit["arsenalLoadout"])
        missing = wanted - actual
        unexpected = actual - wanted
        recovered = 0
        if number == 0 and server_order:
            fal_magazine = "3A99BB9AB0B97D28"
            for location in list(missing):
                if location[-3:] != ("9FF96CE108DDA22B", "GRS_EquipmentStorageComponent", fal_magazine):
                    continue
                for other in list(unexpected):
                    if other[-1] != fal_magazine:
                        continue
                    count = min(missing[location], unexpected[other])
                    missing[location] -= count
                    unexpected[other] -= count
                    recovered += count
            missing = +missing
            unexpected = +unexpected
        passed = not (missing or unexpected)
        failures += not passed
        print(f"{'PASS' if passed else 'FAIL'} respawn kit {number}: "
              f"{sum(missing.values())} missing, {sum(unexpected.values())} unexpected, {recovered} moved to compatible gear")
        for location, count in missing.items():
            print(f"  missing {count} × {' / '.join(location)}")
        for location, count in unexpected.items():
            print(f"  unexpected {count} × {' / '.join(location)}")

        if number == 0:
            server_save = profile / "server-saved.json"
            passed = False
            if server_save.is_file():
                stored = json.loads(server_save.read_text(encoding="utf-8-sig"))
                passed = stored["faction"] == "US" and inventory(stored["arsenalLoadout"]) == actual
            failures += not passed
            print(f"{'PASS' if passed else 'FAIL'} authoritative arsenal save keeps all kit items")
            imported_save = profile / "import-restored.json"
            passed = False
            if imported_save.is_file():
                imported = json.loads(imported_save.read_text(encoding="utf-8-sig"))
                imported_items = inventory(imported["arsenalLoadout"])
                passed = imported_items == actual
            failures += not passed
            print(f"{'PASS' if passed else 'FAIL'} preset import matches Deploy and creates no personal documents")

    matrix_plan = profile / "pouch-matrix-plan.json"
    if matrix_plan.is_file():
        expected_cases = json.loads(matrix_plan.read_text(encoding="utf-8"))["cases"]
        result = re.search(r"\[BLRMATRIX\] tested=(\d+), unavailable=(\d+), failed=(\d+), automatic=(\d+), transfers=(\d+)", contents)
        if not result:
            failures += 1
            print("FAIL matrix did not report results")
        else:
            tested, unavailable, failed, automatic, transfers = map(int, result.groups())
            detail = re.search(r"\[BLRMATRIX\] automatic mismatches=(\d+), cargo round trips=(\d+)", contents)
            automatic_mismatches, cargo_round_trips = map(int, detail.groups()) if detail else (-1, 0)
            unavailable_templates = re.search(r"\[BLRMATRIX\] non-replicated templates rejected=(\d+)", contents)
            templates = int(unavailable_templates[1]) if unavailable_templates else 0
            passed = (tested == expected_cases and tested > 0 and failed == 0 and unavailable == 0
                      and automatic_mismatches == 0 and cargo_round_trips > 0)
            failures += not passed
            print(f"{'PASS' if passed else 'FAIL'} matrix {tested}/{expected_cases} cases, "
                  f"{unavailable} unavailable, {failed} failures, {automatic} native Add, "
                  f"{automatic_mismatches} native Add mismatches, {transfers} ground transfers, "
                  f"{cargo_round_trips} pouch-to-cargo round trips, {templates} non-replicated templates rejected")
    return int(failures != 0)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("profile", type=Path)
    parser.add_argument("--server-order", action="store_true")
    parser.add_argument("--matrix", choices=("waist", "full"))
    parser.add_argument("--waist-report", type=Path)
    parser.add_argument("--previous-report", type=Path, action="append")
    parser.add_argument("--pair-fixture", type=Path)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path, metavar="SEED")
    mode.add_argument("--verify", type=Path, metavar="CONSOLE_LOG")
    args = parser.parse_args()
    if args.prepare:
        prepare(args.prepare, args.profile, args.matrix, args.waist_report, args.previous_report, args.pair_fixture)
    else:
        raise SystemExit(verify(args.profile, args.verify, args.server_order))
