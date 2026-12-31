"""Which test cases a changed file can break: the map behind `tools/test.py --changed`.

uv run --no-project python -I tools/testmap.py        prints the cases the changes against origin/master pick
uv run --no-project python -I tools/testmap.py --since <commit or tree>
                                                      the same for the changes against exactly that state

A case belongs to the group of its file (tests/test_<group>.cpp), except the long ones: every autopilot mission is a
group of its own, the Precinct Assault matches of test_mission.cpp are "matches" and its secret weapons hunt, which
plays three maps, is "secrets". tools/test_test.py fails when a case is in no group. A file no rule names picks
everything. A C++ file whose changes
are only // comment lines and blank lines counts as unchanged.
"""

from __future__ import annotations

import re
import subprocess
import sys
from fnmatch import fnmatchcase
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent

MISSIONS = [f"mission{n}" for n in range(1, 9)]
GROUPS = ["broken_files", "combat", "controls_file", "effects", "enemies", "formats", "fragments", "game_data", "hud", "internal_menu",
          "launcher", "menu", "mission", "mission_end", "mission_file", "model", "movers", "music", "opponent", "picture", "precinct",
          "radio", "script", "settings", "showcase", "sides", "sim", "supplies", "terrain", "reports", "matches", "secrets", *MISSIONS]

# What only shows. No autopilot mission, no Precinct Assault match.
DRAWING = ["broken_files", "effects", "fragments", "mission", "model", "internal_menu", "picture", "showcase", "terrain"]
HUD = ["broken_files", "hud", "mission", "internal_menu", "picture", "showcase", "supplies"]
MENU = ["broken_files", "menu", "mission", "internal_menu", "picture", "reports", "settings"]
DESKTOP = ["launcher", "menu", "internal_menu", "picture", "reports", "settings"]  # dialogs, windows beside the game
PLATFORM = ["broken_files", "effects", "menu", "model", "music", "internal_menu", "picture", "radio",
            "reports", "showcase", "terrain"]
# Movement, fire, enemies, mission scripts: whatever plays the game.
PLAY = [g for g in GROUPS if g not in ("controls_file", "formats", "game_data", "launcher", "menu", "mission_file", "settings",
                                       "terrain")]

# The first pattern that matches wins, * matches / too. {n} is the mission number of a route file.
RULES: list[tuple[str, list[str]]] = [
    ("docs/*", []), ("*.md", []), ("progress/*", []), ("LICENSE", []), ("NOTICE", []),
    (".github/*", []), (".githooks/*", []), (".claude/*", []), (".gitignore", []), (".gitattributes", []),
    (".editorconfig", []), (".clang-format", []), (".clang-tidy", []), (".recomp.json", []),
    (".sauber-basis.json", []), (".clang-tidy-befund", []),
    # What builds and runs the tests can break all of them, the other tools build no test and run none.
    ("tools/build.py", GROUPS), ("tools/check.py", GROUPS), ("tools/machine.py", GROUPS),
    ("tools/oracle/*", []), ("tools/*.py", []), ("tools/*.md", []),
    ("app/fcdump.cpp", []),
    # The secret weapons hunt drives along the routes of missions 2 and 4.
    ("tests/playthrough/02_*.route", ["mission2", "mission", "secrets", "showcase"]),
    ("tests/playthrough/04_*.route", ["mission4", "mission", "secrets", "showcase"]),
    ("tests/playthrough/0{n}_*.route", ["mission{n}", "mission", "showcase"]),
    ("tests/test_mission.cpp", ["mission", "matches", "secrets", *MISSIONS]),
    ("tests/way_book.h", ["mission", *MISSIONS]), ("tests/loudest.h", ["music", "showcase"]),
    *((f"tests/test_{g}.cpp", [g]) for g in GROUPS),
    ("engine/data/scene_mesh.cpp", DRAWING),
    ("engine/sim/effects.*", DRAWING), ("engine/sim/debris.cpp", DRAWING), ("engine/sim/limbs.*", DRAWING),
    ("engine/sim/showers.*", DRAWING),
    ("engine/sim/gun_view.*", DRAWING),
    ("engine/gfx/*", DRAWING), ("engine/gfx_gl/*", DRAWING), ("engine/platform/terrain_view.*", DRAWING),
    ("engine/sim/chase_camera.*", ["internal_menu", "mission", "picture", "sim"]),
    ("engine/sim/*", PLAY), ("app/mission.*", PLAY), ("engine/data/effects.*", PLAY),
    ("engine/data/speech.*", PLAY),
    ("engine/data/music.*", ["mission", "music", "showcase"]),
    ("app/mission_music.*", ["mission", "music", "showcase"]),
    ("engine/data/wav.h", ["broken_files", "mission", "music", "radio", "showcase"]),
    ("engine/hud/*", HUD), ("engine/data/font.*", HUD), ("engine/data/program_text.*", HUD),
    ("engine/menu/*", MENU), ("engine/flow/*", MENU), ("engine/data/menu_art.*", MENU),
    ("app/internal_menu.*", MENU), ("engine/core/settings.*", [*MENU, "launcher"]),
    ("app/main.cpp", [*DESKTOP, "showcase"]), ("app/settings_*", DESKTOP), ("app/dialog.*", DESKTOP),
    ("app/system*", DESKTOP), ("launcher/*", ["launcher", "reports", "settings"]), ("setup/*", ["launcher", "reports", "settings"]),
    ("app/showcase.*", ["mission", "showcase"]), ("app/stages.h", ["mission", "showcase"]),
    ("engine/platform/bindings*", [*MENU, "controls_file", "launcher", "mission", "sim"]),
    ("engine/platform/controls_file.*", ["controls_file", "internal_menu"]),
    ("engine/platform/controls*", ["internal_menu", "menu", "mission", "picture", "sim"]),
    ("engine/platform/*", PLATFORM),
]


def groups_of_file(path: str) -> list[str]:
    for pattern, groups in RULES:
        for n in range(1, 9):
            if fnmatchcase(path, pattern.replace("{n}", str(n))):
                return [g.replace("{n}", str(n)) for g in groups]
    return GROUPS


def group_of_case(file: str, name: str) -> str:
    """file: the stem of the test file, test_combat."""
    mission = re.fullmatch(r"the_autopilot_wins_mission_(\d)", name)
    if mission:
        return f"mission{mission[1]}"
    if file == "test_mission" and name.startswith("precinct_"):
        return "matches"
    if name == "the_secret_weapons_are_found_and_the_saved_game_keeps_them":
        return "secrets"
    return file.removeprefix("test_")


def cases(tests: Path = REPO / "tests") -> dict[str, set[str]]:
    """Case name to its groups. Two files may use one name, the exe then runs both."""
    out: dict[str, set[str]] = {}
    for source in sorted(tests.glob("*.cpp")):
        for name in re.findall(r"^RE_TEST\w*\(\s*(\w+)", source.read_text(encoding="utf-8"), re.MULTILINE):
            out.setdefault(name, set()).add(group_of_case(source.stem, name))
    return out


def code_lines(text: bytes) -> list[bytes]:
    """A C++ file without its blank lines and // comment lines. What could be more than that stays: a line that ends
    in a backslash or follows one, and a comment with the end of a block comment."""
    kept, spliced = [], False
    for line in text.splitlines():
        bare = line.strip()
        splices = bare.endswith(b"\\")
        if spliced or splices or bare and (not bare.startswith(b"//") or b"*/" in bare):
            kept.append(line)
        spliced = splices
    return kept


def only_comments_changed(start: str, path: str) -> bool:
    """False for whatever is unclear: another language, a new or deleted file, a raw string."""
    if not path.endswith((".cpp", ".h", ".mm")):
        return False
    shown = subprocess.run(["git", "show", f"{start}:{path}"], cwd=REPO, capture_output=True, check=False)
    if shown.returncode or not (REPO / path).is_file():
        return False
    old, new = shown.stdout, (REPO / path).read_bytes()
    return b'R"' not in old + new and code_lines(old) == code_lines(new)


def changed_files(base: str = "origin/master", since: bool = False) -> list[str] | None:
    """Committed, staged, unstaged and new files against where the branch left base, with since against base itself
    (which may be a tree). None without that base."""
    def git(*args: str) -> str:
        return subprocess.run(["git", "-c", "core.quotepath=off", *args], cwd=REPO, capture_output=True, check=True,
                              encoding="utf-8").stdout

    try:
        start = base if since else git("merge-base", "HEAD", base).strip()
        out = git("diff", "--name-only", "--no-renames", start) + git("ls-files", "--others", "--exclude-standard")
    except subprocess.CalledProcessError:
        return None
    return sorted(f for f in set(out.splitlines()) if not only_comments_changed(start, f))


def select(files: list[str] | None, names: list[str], known: dict[str, set[str]] | None = None) -> list[str]:
    """The cases of names that a change of files can break, in the order of names."""
    known = cases() if known is None else known
    wanted = set(GROUPS) if files is None else {g for f in files for g in groups_of_file(f)}
    if not wanted:
        return []
    # A name the sources do not show runs: better too much.
    return [n for n in names if wanted == set(GROUPS) or n not in known or known[n] & wanted]


if __name__ == "__main__":
    files = changed_files(sys.argv[2], since=True) if sys.argv[1:2] == ["--since"] else changed_files()
    print("\n".join(select(files, list(cases()))))
