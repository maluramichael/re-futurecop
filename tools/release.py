"""Release: puts the tag v<version> on the pushed master and pushes it (all push addresses of origin).

    uv run --no-project python -I tools/release.py --version 0.3.0 [--dry-run]

.github/workflows/build.yml does the rest: builds the setup from exactly that commit and makes the GitHub release with
tools/release-notes.md. Refuses a dirty work tree, a commit that is not origin/master and a tag that exists. Expects
origin with two push addresses, our own and GitHub (handbook 15).
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent


def output(*command: str) -> str:
    done = subprocess.run(command, cwd=REPO, capture_output=True, encoding="utf-8")
    if done.returncode:
        sys.exit(f"{' '.join(command)}: {done.stderr.strip()}")
    return done.stdout.strip()


def main(argv: list[str] | None = None) -> None:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--version", required=True, help="like 0.3.0")
    p.add_argument("--dry-run", action="store_true")
    o = p.parse_args(argv)
    tag = f"v{o.version}"
    if not re.fullmatch(r"\d+\.\d+\.\d+", o.version):
        sys.exit("give a version like 0.3.0")
    if output("git", "status", "--porcelain", "--untracked-files=no"):
        sys.exit("work tree not clean: commit first")
    output("git", "fetch", "-q", "origin")
    if output("git", "rev-parse", "HEAD") != output("git", "rev-parse", "origin/master"):
        sys.exit("HEAD is not origin/master: push or pull first")
    if output("git", "tag", "-l", tag):
        sys.exit(f"tag {tag} exists")
    urls = output("git", "remote", "get-url", "--push", "--all", "origin").splitlines()
    github = next(filter(None, (re.search(r"github\.com[:/](.+?)(\.git)?$", url) for url in urls)), None)
    if not github:
        sys.exit("origin does not push to GitHub (handbook 15)")
    slug = github[1]
    if o.dry_run:
        print(f"dry run: would tag {output('git', 'rev-parse', '--short', 'HEAD')} as {tag} and push it to origin ({slug})")
        return
    output("git", "tag", "-a", tag, "-m", f"{REPO.name} {o.version}")
    if subprocess.run(["git", "push", "origin", tag], cwd=REPO).returncode:
        sys.exit(f"tag {tag} not pushed")
    print(f"pushed {tag}; GitHub now builds the setup and makes the release:")
    print(f"  gh run list -R {slug} --workflow build.yml --limit 1")
    print(f"  https://github.com/{slug}/releases/tag/{tag}")


if __name__ == "__main__":
    main()
