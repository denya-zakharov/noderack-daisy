#!/bin/sh
# One-shot: make this folder a git repo, push it to your GitHub as a public repo and turn on GitHub Pages.
# Needs: git, gh (GitHub CLI) logged in (`gh auth login`). Usage: sh publish.sh [repo-name]
set -e
cd "$(dirname "$0")"
NAME="${1:-noderack-daisy}"
gh auth status >/dev/null 2>&1 || { echo "first run: gh auth login"; exit 1; }
[ -d .git ] || git init -q -b main
git config core.autocrlf false
# libDaisy / DaisySP are submodules pinned to the commits this was built with (not cloned here; firmware builds do: git submodule update --init --recursive)
git add -A
git update-index --add --cacheinfo 160000,03fa8c517bb8e81d2f4a26245b28b822d0197afd,libDaisy
git update-index --add --cacheinfo 160000,2c72eaf9eac5fc0dca1919d65d606da907832618,DaisySP
git commit -q -m "Node Rack → Daisy: browser visual synth with shared C++ DSP (WASM + Daisy firmware)" || true
gh repo create "$NAME" --public --source . --remote origin --push
OWNER=$(gh api user -q .login)
gh api -X POST "repos/$OWNER/$NAME/pages" -f "source[branch]=main" -f "source[path]=/" >/dev/null 2>&1 || echo "(Pages: enable by hand in Settings → Pages → main / root if this failed)"
echo
echo "repo:  https://github.com/$OWNER/$NAME"
echo "site:  https://$OWNER.github.io/$NAME/   (first build takes ~1 min)"
