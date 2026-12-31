"""Release: puts the tag v<version> on the pushed master and pushes it.

    uv run --no-project python -I tools/release.py --version x.y.z --dry-run     only checks
    uv run --no-project python -I tools/release.py --version x.y.z

.github/workflows/build.yml builds from exactly that commit and makes the GitHub release with tools/release-notes.md.
Before: update the warning box in README.md and at the top of tools/release-notes.md (handbook 13 and 15).
Refuses a dirty work tree, a commit that is not origin/master, a tag that exists, notes that do not name the version or
do not have the shared shape (notes_problems, handbook 13), a commit whose build on GitHub is not green and a green
build that lacks an artifact named in RELEASE_FILES.
"""
import argparse
import json
import re
import subprocess
from pathlib import Path

# Project
# Artifacts of build.yml that a release must have, e.g. ["re-x-setup", "re-x-portable", "re-x-linux"]; empty: not asked.
RELEASE_FILES = ["re-futurecop-setup", "re-futurecop-portable", "re-futurecop-linux"]

REPO = Path(__file__).resolve().parent.parent


def run(*args: str) -> str:
    done = subprocess.run(args, cwd=REPO, capture_output=True, text=True)
    if done.returncode:
        raise SystemExit(f"{' '.join(args)}: {done.stderr.strip()}")
    return done.stdout.strip()


def number(version: str) -> tuple[int, ...]:
    return tuple(int(part) for part in version.removeprefix("v").split("."))


def previous_version(tags: list[str], version: str) -> str | None:
    """The highest tag v<number> below the version, without the v; None for the first release."""
    older = [t.removeprefix("v") for t in tags if re.fullmatch(r"v[0-9]+(\.[0-9]+)*", t) and number(t) < number(version)]
    return max(older, key=number, default=None)


def notes_problems(text: str, version: str, previous: str | None) -> list[str]:
    """What is wrong with the release notes of this version; previous is None for the first release."""
    problems = []
    lines = [line.rstrip() for line in text.lstrip("\ufeff").splitlines()]
    version = version.removeprefix("v")
    if not re.search(rf"(?<![0-9.]){re.escape(version)}(?!\.?[0-9])", text):
        problems.append(f"the notes do not name {version}")
    if not lines or lines[0] != "> [!WARNING]":
        problems.append("the first line is not '> [!WARNING]' (templates/docs/warning-box.md)")
    wanted = f"## New since {previous.removeprefix('v')}" if previous else "## First release"
    if wanted not in [line.replace("## New since v", "## New since ") for line in lines]:
        problems.append(f"there is no line '{wanted}'")
    return problems


def missing_release_files(artifact_names: list[str], wanted: list[str]) -> list[str]:
    """The artifacts of `wanted` that the build did not upload."""
    return [name for name in wanted if name not in artifact_names]


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--version", required=True, help="like 0.6.0")
    parser.add_argument("--dry-run", action="store_true")
    options = parser.parse_args(argv)
    version = options.version
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
        raise SystemExit("give a version like 0.6.0")
    tag = f"v{version}"
    if run("git", "status", "--porcelain", "--untracked-files=no"):
        raise SystemExit("work tree not clean: commit first")
    run("git", "fetch", "-q", "--tags", "origin")
    head = run("git", "rev-parse", "HEAD")
    if head != run("git", "rev-parse", "origin/master"):
        raise SystemExit("HEAD is not origin/master: push or pull first")
    if run("git", "tag", "-l", tag):
        raise SystemExit(f"tag {tag} exists: raise the version in CMakeLists.txt")
    previous = previous_version(run("git", "tag", "-l").splitlines(), version)
    problems = notes_problems((REPO / "tools/release-notes.md").read_text(encoding="utf-8"), version, previous)
    if problems:
        raise SystemExit("\n".join(f"tools/release-notes.md: {p}" for p in problems))
    github = next((u for u in run("git", "remote", "get-url", "--all", "--push", "origin").splitlines() if "github.com" in u), "")
    slug = re.sub(r"^.*github\.com[:/]|\.git$", "", github)
    if not slug:
        raise SystemExit("origin does not push to GitHub")
    runs = json.loads(run("gh", "run", "list", "-R", slug, "-c", head, "--workflow", "build.yml",
                          "--json", "conclusion,databaseId"))
    green = next((r["databaseId"] for r in runs if r["conclusion"] == "success"), None)
    if green is None:
        raise SystemExit(f"no green build of {head[:7]} on GitHub yet")
    if RELEASE_FILES:
        uploaded = json.loads(run("gh", "api", f"repos/{slug}/actions/runs/{green}/artifacts?per_page=100"))
        missing = missing_release_files([a["name"] for a in uploaded["artifacts"]], RELEASE_FILES)
        if missing:
            raise SystemExit(f"the green build of {head[:7]} has no {', '.join(missing)}: build.yml has to upload it")
    if options.dry_run:
        print(f"would tag {head[:7]} as {tag} and push it")
        return
    run("git", "tag", "-a", tag, "-m", f"re-futurecop {version}")
    run("git", "push", "origin", tag)
    print(f"pushed {tag}; GitHub builds and releases it: gh run list -R {slug} --workflow build.yml --limit 1")


if __name__ == "__main__":
    main()
