# Publishing this folder to GitHub

1. Install git and the GitHub CLI (`gh`), then run `gh auth login`.
2. In this folder run `sh publish.sh` (or `sh publish.sh my-name` for another repo name).
   On Windows, use Git Bash.

The script will:
- create the repo (public);
- push everything;
- turn on GitHub Pages;
- print two links:
  - the repo;
  - the site: `https://<login>.github.io/<repo>/`, which opens the synth.

To do it by hand instead:
1. Create a public repo and push this folder.
2. Go to Settings → Pages and choose Deploy from branch → `main` / root.
