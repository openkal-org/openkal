"""unreleased.py <branch> -- what a branch of the openkal family holds, in this machine's index.

The family's repositories are changed together on branches of one name and released one after the other,
so until the first is released the second finds it in no index. This adds to the copy of the index mcpp
reads, on this machine alone, an entry for each package whose version on the branch the index does not
list: the archive of the branch's commit, where a release's entry has the archive of its tag. Every
manifest is then examined as it will be released. Once the versions are released it adds nothing.

It is for a machine that exists for one run, as continuous integration's do: on one that is kept, what
was fetched for such an entry would stay in mcpp's store under the version's name.
"""

import concurrent.futures
import hashlib
import pathlib
import re
import subprocess
import sys
import urllib.error
import urllib.request

HOME = "https://github.com/openkal-org/"
RAW = "https://raw.githubusercontent.com/openkal-org/"
# The packages of each repository, by the manifest that states their versions.
PACKAGES = {name: ["mcpp.toml"] for name in (
    "openkal", "openkal-linux", "openkal-macos", "openkal-windows", "openkal-freebsd", "openkal-uefi", "openkal-dos",
    "openkal-svr4", "openkal-opensbi", "openkal-musl", "openkal-llvm-runtime", "openkal-platform")}
PACKAGES["openkal-image"] = ["ld/mcpp.toml", "run/mcpp.toml", "tools/mcpp.toml", "bind/mcpp.toml"]


def fetch(url):
    for attempt in range(3):
        try:
            with urllib.request.urlopen(url, timeout=60) as answer:
                return answer.read()
        except urllib.error.HTTPError as e:
            if e.code == 404:
                return None
            failure = e
        except OSError as e:
            failure = e
    sys.exit(f"{url}: {failure}")


def index():
    """The copy of the index mcpp reads, fetched where there is none yet."""
    for command in (["status"], ["update"], ["status"]):
        said = subprocess.run(["mcpp", "index", *command], capture_output=True, text=True, encoding="utf-8").stdout
        for line in said.splitlines():
            if line.split()[:1] == ["mcpplibs"] and pathlib.Path(line.split()[-1], "pkgs").is_dir():
                return pathlib.Path(line.split()[-1])
    sys.exit("mcpp names no copy of the mcpplibs index:\n" + said)


def on_branch(repository, branch):
    """(commit, [(package, version)]) of the repository's branch, or None."""
    heads = subprocess.run(["git", "ls-remote", "--heads", HOME + repository + ".git", branch],
                           check=True, capture_output=True, text=True).stdout.split()
    if not heads:
        return None
    stated = []
    for manifest in PACKAGES[repository]:
        text = fetch(f"{RAW}{repository}/{heads[0]}/{manifest}").decode("utf-8")
        stated.append(tuple(re.search(rf'^{key} *= *"([^"]+)"', text, re.M).group(1) for key in ("name", "version")))
    return heads[0], stated


def main(branch):
    at = index() / "pkgs" / "o"
    with concurrent.futures.ThreadPoolExecutor() as pool:
        found = dict(zip(PACKAGES, pool.map(lambda r: on_branch(r, branch), PACKAGES)))
    added = []
    for repository, state in found.items():
        for name, version in state[1] if state else []:
            entry = at / f"{name}.lua"
            text = entry.read_text(encoding="utf-8")
            if f'["{version}"]' in text:
                continue
            url = f"{HOME}{repository}/archive/{state[0]}.tar.gz"
            digest = hashlib.sha256(fetch(url)).hexdigest()
            line = f'            ["{version}"] = {{ url = "{url}", sha256 = "{digest}" }},\n'
            text, tables = re.subn(r"(\n *(?:linux|macosx|windows) *= *\{\n)", lambda m: m.group(1) + line, text)
            if tables == 0:
                sys.exit(f"{entry}: no system's table to add {version} to")
            entry.write_text(text, encoding="utf-8", newline="\n")
            added.append(f"{name} {version} ({state[0][:7]})")
    print(f"of the branch {branch}: " + (", ".join(added) if added else "nothing, the index lists what it holds"))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
