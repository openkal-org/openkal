"""unreleased.py <branch> [--okrun <directory>] -- what a branch of the openkal family holds, on this machine.

The family's repositories are changed together on branches of one name and released one after the other,
so until the first is released the second finds it in no index. This adds to the copy of the index mcpp
reads, on this machine alone, an entry for each package whose version on the branch the index does not
list: the archive of the branch's commit, where a release's entry has the archive of its tag. Every
manifest is then examined as it will be released. Once the versions are released it adds nothing.

`--okrun` unpacks into the directory the okrun the branch's pull request packed for this system, instead: for
a machine that runs images and builds nothing. It reads GitHub's artifacts, which needs GITHUB_TOKEN.

It is for a machine that exists for one run, as continuous integration's do: on one that is kept, what
was fetched for such an entry would stay in mcpp's store under the version's name.
"""

import concurrent.futures
import hashlib
import io
import json
import os
import pathlib
import platform
import re
import subprocess
import sys
import urllib.error
import urllib.request
import zipfile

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


def unpack(archive, into):
    """The files of an archive, each with the mode it states."""
    for info in archive.infolist():
        path = pathlib.Path(archive.extract(info, into))
        mode = (info.external_attr >> 16) & 0o777
        if mode and path.is_file():
            path.chmod(mode)


def okrun(branch, into):
    """The newest okrun a pull request of the branch packed for this system, unpacked into `into`."""
    machine = platform.machine().lower()
    system = {"Linux": "linux", "Darwin": "macos", "Windows": "windows"}[platform.system()]
    name = f"okrun-{system}-" + {'amd64': 'x86_64', 'arm64': 'aarch64'}.get(machine, machine)
    authorized = {"Authorization": f"Bearer {os.environ['GITHUB_TOKEN']}"}
    api = "https://api.github.com/repos/openkal-org/openkal-image/actions/artifacts"
    with urllib.request.urlopen(urllib.request.Request(f"{api}?name={name}&per_page=100", headers=authorized)) as found:
        kept = [a for a in json.load(found)["artifacts"]
                if a["workflow_run"]["head_branch"] == branch and not a["expired"]]
    if not kept:
        sys.exit(f"openkal-image keeps no {name} of the branch {branch}")
    newest = max(kept, key=lambda a: a["created_at"])

    # GitHub answers with the address of the archive, which takes no authorization of GitHub's.
    class Addressed(urllib.request.HTTPRedirectHandler):
        def redirect_request(self, request, *_):
            return None
    archive = newest["archive_download_url"]
    try:
        urllib.request.build_opener(Addressed).open(urllib.request.Request(archive, headers=authorized))
        sys.exit(f"{archive}: no address")
    except urllib.error.HTTPError as e:
        if e.code not in (302, 307):
            raise
        address = e.headers["Location"]
    with zipfile.ZipFile(io.BytesIO(fetch(address))) as artifact:
        for packed in artifact.namelist():
            with zipfile.ZipFile(io.BytesIO(artifact.read(packed))) as package:
                unpack(package, into)
    print(f"{name} of {newest['workflow_run']['head_sha'][:7]} is in {into}")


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
    if len(sys.argv) == 2:
        main(sys.argv[1])
    elif len(sys.argv) == 4 and sys.argv[2] == "--okrun":
        okrun(sys.argv[1], sys.argv[3])
    else:
        sys.exit(__doc__)
