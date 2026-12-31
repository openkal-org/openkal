"""unreleased.py <branch> [--okrun <directory> [<system>-<processor>]] -- what a branch of the openkal family holds, on this machine.

The family's repositories are changed together on branches of one name and released one after the other,
so until the first is released the second finds it in no index. This adds to the copy of the index mcpp
reads, on this machine alone, an entry for each package whose version on the branch the index does not
list: the archive of the branch's commit, where a release's entry has the archive of its tag. Every
manifest is then examined as it will be released. Once the versions are released it adds nothing.

A package that is published built is taken from the pull request's continuous integration: the entry is
the one xim-pkgindex's branch of the name has, the archive is made of the artifact and found by its digest
(MCPP_ARCHIVES, which later steps have too). GitHub gives an artifact to who has a token (GITHUB_TOKEN).

`--okrun` unpacks into the directory the okrun the branch's pull request packed for this system, instead: for
a machine that runs images and builds nothing; or the one for another system, as `linux-aarch64`, which goes into a package.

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
import tarfile
import tempfile
import time
import urllib.error
import urllib.request
import zipfile

HOME = "https://github.com/"
RAW = "https://raw.githubusercontent.com/"
# The packages of each repository, by the manifest that states their versions.
PACKAGES = {f"openkal-org/{name}": ["mcpp.toml"] for name in (
    "openkal", "openkal-linux", "openkal-macos", "openkal-windows", "openkal-freebsd", "openkal-uefi", "openkal-dos",
    "openkal-svr4", "openkal-opensbi", "openkal-musl", "openkal-llvm-runtime", "openkal-platform")}
PACKAGES["openkal-org/openkal-image"] = [f"{part}/mcpp.toml" for part in ("ld", "run", "tools", "bind", "interface", "plugin")]
PACKAGES["openlifa/openidl"] = ["mcpp.toml", "gen/mcpp.toml"]
# What is published built: the artifact of the repository's continuous integration, and the packages in it, each a
# directory. An entry states sixty-four zeros for the digest of an archive that is not released.
BUILT = {"openkal-org/libokrt": ("dist", ("libokrt", "libokrt-dev"))}
NO_DIGEST = "0" * 64
# The namespace a manifest need not state; the index names the entry of a package of any other by both words.
OWN = "mcpplibs"


def fetch(url):
    """What the address answers, or None where there is nothing. A server that is busy is asked again, for a minute."""
    for attempt in range(6):
        if attempt:
            time.sleep(2 ** attempt)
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


def index(name):
    """The copy of an index mcpp reads, fetched where there is none yet."""
    for command in (["status"], ["update"], ["status"]):
        said = subprocess.run(["mcpp", "index", *command], capture_output=True, text=True, encoding="utf-8").stdout
        for line in said.splitlines():
            if line.split()[:1] == [name] and pathlib.Path(line.split()[-1], "pkgs").is_dir():
                return pathlib.Path(line.split()[-1])
    sys.exit(f"mcpp names no copy of the index {name}:\n" + said)


def read_again(at):
    """An index with a package it did not have: what was read of it is out of date."""
    (at / ".xlings-index-cache.json").unlink(missing_ok=True)


def head(repository, branch):
    """The commit of the repository's branch, or None."""
    heads = subprocess.run(["git", "ls-remote", "--heads", HOME + repository + ".git", branch],
                           check=True, capture_output=True, text=True).stdout.split()
    return heads[0] if heads else None


def on_branch(repository, branch):
    """(commit, [(package, version)]) of the repository's branch, or None."""
    commit = head(repository, branch)
    if commit is None:
        return None
    stated = []
    for manifest in PACKAGES[repository]:
        text = fetch(f"{RAW}{repository}/{commit}/{manifest}")
        # A package the branch does not have yet, or one that is a workspace.
        if text is None or not re.search(r"^\[package\]", text.decode("utf-8"), re.M):
            continue
        fields = {key: re.search(rf'^{key} *= *"([^"]*)"', text.decode("utf-8"), re.M) for key in ("namespace", "name", "version", "description")}
        package = {key: found.group(1) if found else "" for key, found in fields.items()} | {"manifest": manifest}
        package["namespace"] = package["namespace"] or OWN
        stated.append(package)
    return commit, stated


def new_entry(repository, package):
    """The entry of a package the index does not have yet: it is in the archive where the repository has it."""
    where = package["manifest"].rpartition("/")[0]
    systems = "\n".join(f"        {system} = {{\n        }}," for system in ("linux", "macosx", "windows"))
    return (f'package = {{\n    spec = "1",\n    name = "{package["name"]}",\n    namespace = "{package["namespace"]}",\n'
            f'    description = "{package["description"]}",\n    repo = "{HOME}{repository}",\n    type = "package",\n\n'
            f"    xpm = {{\n{systems}\n    }},\n\n"
            f'    mcpp = "*{"/" + where if where else ""}/mcpp.toml",\n}}\n')


def unpack(archive, into):
    """The files of an archive, each with the mode it states."""
    for info in archive.infolist():
        path = pathlib.Path(archive.extract(info, into))
        mode = (info.external_attr >> 16) & 0o777
        if mode and path.is_file():
            path.chmod(mode)


def artifact(repository, name, branch):
    """(commit, archive) of the newest artifact of that name a pull request of the branch left."""
    authorized = {"Authorization": f"Bearer {os.environ['GITHUB_TOKEN']}"}
    api = f"https://api.github.com/repos/{repository}/actions/artifacts"
    with urllib.request.urlopen(urllib.request.Request(f"{api}?name={name}&per_page=100", headers=authorized)) as found:
        kept = [a for a in json.load(found)["artifacts"]
                if a["workflow_run"]["head_branch"] == branch and not a["expired"]]
    if not kept:
        sys.exit(f"{repository} keeps no {name} of the branch {branch}")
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
    return newest["workflow_run"]["head_sha"], zipfile.ZipFile(io.BytesIO(fetch(address)))


def okrun(branch, into, which=None):
    """The newest okrun a pull request of the branch packed for a system, this one where none is named, unpacked into `into`."""
    if which is None:
        machine = platform.machine().lower()
        system = {"Linux": "linux", "Darwin": "macos", "Windows": "windows"}[platform.system()]
        which = f"{system}-" + {'amd64': 'x86_64', 'arm64': 'aarch64'}.get(machine, machine)
    name = f"okrun-{which}"
    commit, archives = artifact("openkal-org/openkal-image", name, branch)
    for packed in archives.namelist():
        with zipfile.ZipFile(io.BytesIO(archives.read(packed))) as package:
            unpack(package, into)
    print(f"{name} of {commit[:7]} is in {into}")


def built(repository, branch):
    """The packages of a repository that are published built, as entries of the xim index. What was added."""
    source = head(repository, branch)
    if source is None or repository == os.environ.get("GITHUB_REPOSITORY"):    # no branch, or its own run asks
        return []
    version = re.search(r'^version *= *"([^"]*)"', fetch(f"{RAW}{repository}/{source}/mcpp.toml").decode("utf-8"), re.M).group(1)
    at = index("xim")
    entries = head("openxlings/xim-pkgindex", branch)
    name, packages = BUILT[repository]
    recipes = {}
    for package in packages:
        entry = at / "pkgs" / package[0] / f"{package}.lua"
        if entry.exists() and f'["{version}"]' in entry.read_text(encoding="utf-8"):
            continue
        recipe = entries and fetch(f"{RAW}openxlings/xim-pkgindex/{entries}/pkgs/{package[0]}/{package}.lua")
        if recipe is None or f'["{version}"]'.encode() not in recipe:
            sys.exit(f"xim-pkgindex's branch {branch} has no entry of {package} {version}")
        recipes[package] = (entry, recipe.decode("utf-8"))
    if not recipes:
        return []
    if not os.environ.get("GITHUB_TOKEN"):
        print(f"{' and '.join(recipes)} {version} of the branch {branch}: not listed, for want of a GITHUB_TOKEN to read them with")
        return []
    commit, made = artifact(repository, name, branch)
    archives = pathlib.Path(tempfile.gettempdir()).resolve() / "unreleased-archives"
    archives.mkdir(exist_ok=True)
    for package, (entry, recipe) in recipes.items():
        archive = archives / f"{package}-{version}.tar.gz"
        with tarfile.open(archive, "w:gz") as packed:
            for file in made.infolist():
                if file.filename.startswith(package + "/") and not file.is_dir():
                    member = tarfile.TarInfo(f"{package}-{version}/{file.filename[len(package) + 1:]}")
                    member.size, member.mode = file.file_size, 0o644
                    packed.addfile(member, io.BytesIO(made.read(file)))
        digest = hashlib.sha256(archive.read_bytes()).hexdigest()
        entry.parent.mkdir(exist_ok=True)
        entry.write_text(recipe.replace(NO_DIGEST, digest), encoding="utf-8", newline="\n")
    read_again(at)
    os.environ["MCPP_ARCHIVES"] = str(archives)
    if later := os.environ.get("GITHUB_ENV"):
        with open(later, "a", encoding="utf-8") as variables:
            variables.write(f"MCPP_ARCHIVES={archives}\n")
    return [f"{package} {version} ({commit[:7]})" for package in recipes]


def main(branch):
    listing = index("mcpplibs")
    at = listing / "pkgs"
    with concurrent.futures.ThreadPoolExecutor() as pool:
        found = dict(zip(PACKAGES, pool.map(lambda r: on_branch(r, branch), PACKAGES)))
    added = []
    for repository, state in found.items():
        for package in state[1] if state else []:
            name, version = package["name"], package["version"]
            file = f"{name}.lua" if package["namespace"] == OWN else f"{package['namespace']}.{name}.lua"
            entry = at / file[0] / file
            text = entry.read_text(encoding="utf-8") if entry.exists() else new_entry(repository, package)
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
    read_again(listing)
    for repository in BUILT:
        added += built(repository, branch)
    print(f"of the branch {branch}: " + (", ".join(added) if added else "nothing, the index lists what it holds"))


if __name__ == "__main__":
    if len(sys.argv) == 2:
        main(sys.argv[1])
    elif len(sys.argv) in (4, 5) and sys.argv[2] == "--okrun":
        okrun(sys.argv[1], *sys.argv[3:])
    else:
        sys.exit(__doc__)
