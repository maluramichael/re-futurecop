"""Table and settings of tools/affected.py for re-futurecop (the engine is a copy of re-playbook templates/tools)."""

from pathlib import Path

EVERYTHING = "*"

SOURCES = r"(engine|app|launcher|setup|tests)/.+\.(cpp|h)$"  # C++ read for the include graph
INCLUDE_DIRS = ("engine", "engine/gfx_gl", "launcher", "app", "")  # after the folder of the including file
TESTS = r"tests/[^/]+\.cpp$"  # the test sources, each with its cases
CASE = r"^(?:RE_TEST|RE_TEST_DATA|RE_TEST_NEEDS)\((\w+)[,)]"
# Tests that start a program next to the test need all its code: futurecop.exe, the launcher, the setup.
GAME_MAIN = ("app/main.cpp", "app/system_win32.cpp", "app/system_sdl.cpp")
STARTS = {
    r"tests/test_(picture|internal_menu|reports|showcase)\.cpp$": GAME_MAIN,
    r"tests/test_launcher\.cpp$": ("launcher/main.cpp", *GAME_MAIN),
    r"tests/test_settings\.cpp$": ("setup/setup.cpp", *GAME_MAIN),
}
# It scans every source under engine, app, launcher and setup for assembly and tables of numbers. Every case without
# game data runs anyway, in one process.
SMOKE = ("^report_no_original_content_no_assembly_and_no_byte_tables$",)
# The cases write fixed names next to the exe and into its test-temp: each process runs its own copy of the programs,
# in this folder beside the test program, as tools/test.py does.
COPY_PROGRAMS = "test-workers"

# The normal build of the project, so --run finds what the work before it has built.
PROGRAM = {"win32": ".local/bin/futurecop_test.exe", "darwin": ".local/bin-mac/futurecop_test",
           "linux": ".local/bin-linux/futurecop_test"}
BUILD = {"win32": [["uv", "run", "--no-project", "python", "-I", "tools/build.py", "--no-test"]],
         "darwin": [["sh", "tools/build-mac.sh"]], "linux": [["sh", "tools/build-linux.sh"]]}
# --record, Windows only: a Release build of its own with a linker map, which tells what each case ran.
RECORD_DIR = ".local/build-record"
RECORD_PROGRAM = f"{RECORD_DIR}/bin/Release/futurecop_test.exe"
RECORD_BUILD = [["cmake", "-S", ".", "-B", RECORD_DIR, "-G", "Visual Studio 17 2022", "-A", "Win32", "-T", "v141_xp",
                 "-DCMAKE_EXE_LINKER_FLAGS_RELEASE=/INCREMENTAL:NO /MAP /OPT:REF /OPT:NOICF",
                 f"-DCMAKE_RUNTIME_OUTPUT_DIRECTORY={Path(__file__).resolve().parent.parent.as_posix()}/{RECORD_DIR}/bin"],
                ["cmake", "--build", RECORD_DIR, "--config", "Release", "--target", "futurecop_test", "--", "/nologo",
                 "/v:minimal", "/m:4", "/p:XPDeprecationWarning=false"]]
CACHE = {"win32": ".local/build-xp/CMakeCache.txt", "darwin": ".local/build-mac/CMakeCache.txt",
         "linux": ".local/build-linux/CMakeCache.txt"}
GAME = ".local/game"  # in the main work tree
GAME_FILE = "FCopLAPD/missions/GlblData"
# A part of a mission (FUTURECOP_PART) is not its case: an empty one would end every mission case at once, green.
ENV = {"FUTURECOP_BACKGROUND": "1", "FUTURECOP_TEST_TIMEOUT_S": "3600", "FUTURECOP_PART": None}
CASE_TIMEOUT_S = 3700

SETUP = ("tests/test_settings.cpp", "tests/test_reports.cpp")  # install with the setup, look into what it carries
DESKTOP = ("tests/test_launcher.cpp", "tests/test_menu.cpp", "tests/test_internal_menu.cpp", "tests/test_picture.cpp",
           "tests/test_reports.cpp", "tests/test_settings.cpp", "tests/test_showcase.cpp")  # start futurecop.exe


def route_readers(root: Path, match) -> tuple[str, ...]:
    """A route of tests/playthrough/ is read by the autopilot case of its mission and embedded into futurecop.exe for
    the showcase; the noted ways replay route 1, the secret weapons hunt drives routes 2 and 4."""
    mission = int(match[1])
    return (rf"^the_autopilot_wins_mission_{mission}$", "^the_routes_hold_only_what_a_player_can_do$",
            "tests/test_showcase.cpp", *(["^a_run_with_the_noted_ways_is_the_same_run$"] if mission == 1 else []),
            *(["^the_secret_weapons_are_found_and_the_saved_game_keeps_them$"] if mission in (2, 4) else []))


# (pattern at the start of the path, tests, reason); the first that matches wins. Tests: EVERYTHING, or a tuple of
# test sources and patterns of case names. A C++ source also selects what the record or the include graph gives.
RULES = (
    (r"(docs|progress)/|[^/]+\.md$|\.github/|\.githooks/|\.claude/|\.clang-format$|\.clang-tidy$|\.clang-tidy-befund$|"
     r"\.editorconfig$|\.gitignore$|\.recomp\.json$|\.sauber-basis\.json$",
     (), "documentation and settings of the checks"),
    (r"(.*/)?CMakeLists\.txt$|cmake/|\.gitattributes$|tests/lsan\.supp$", EVERYTHING, "build system"),
    (r"tools/(affected|affected_rules|build|machine|check_names|xp_check|testmap|test)\.py$|"
     r"tools/build-(mac|linux)\.sh$", EVERYTHING, "builds or runs the tests"),
    (r"tools/build_setup\.py$", ("^report_portable_the_zip_holds_what_the_setup_installs$",),
     "read as text by the test"),
    (r"tools/", (), "tool, its own tests are tools/test_*.py"),
    (r"LICENSE$|NOTICE$", SETUP, "carried by the setup"),
    (r"tests/playthrough/0(\d)_\w+\.route$", route_readers, "the route of a mission"),
    (r"app/main\.cpp$|engine/core/settings\.cpp$", ("tests/test_launcher.cpp",), "read as text by the test"),
    (r"app/settings_dialog\.rc$", ("tests/test_settings.cpp",), "the settings dialog"),
    (r"app/futurecop\.(rc|ico)$", DESKTOP, "resources of futurecop.exe and the test program"),
    (r"launcher/(launcher\.rc|art/)", (*SETUP, "tests/test_launcher.cpp"), "resources of the launcher"),
    (r"setup/setup\.rc$", SETUP, "resources of the setup, read as text by the test"),
)
