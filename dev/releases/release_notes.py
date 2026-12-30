#!/usr/bin/env python3
#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##

# Usage:
#     ./release_notes.py VERSION
#
# For example
#     ./release_notes.py 4.13.1
#
# A version ending in .0 is considered MAJOR, any other MINOR.
#
# Pre-releases such as 4.13.1-beta1 are supported, and are treated exactly like
# the release they lead up to: the notes always cover everything since the
# previous release. Hence writing the notes for 4.13.1-beta2 or for 4.13.1
# replaces the section of any earlier pre-release of 4.13.1.
#
# The tag marking the start of the release period must exist: v4.13dev for a
# major release 4.13.0, and v4.13.0 for a minor release 4.13.1.
#
# A major release 4.13.0 covers the PRs merged into master since v4.13dev. Once
# stable-4.13 has been branched off master, these are cut off at its branch
# point, the parent of the commit tagged v4.14dev, and the PRs labelled
# backport-to-4.13-DONE are added; those labelled backport-to-4.13 are reported
# as pending.
#
# The release notes are written directly into CHANGES.md, replacing any section
# for the same version that is already there. So the script can be run
# repeatedly while tweaking PR labels and titles:
#
#     git add CHANGES.md && ./release_notes.py 4.13.1 && git diff CHANGES.md
#
# Hand-written text is merged in from dev/releases/notes/4.13.1.md, if it
# exists; see README.release_notes.md.
#
# PRs which still need attention are reported on stderr, not written to a file.

import gzip
import io
import json
import os
import re
import subprocess
import sys
from datetime import datetime
from typing import Any, Dict, List, NamedTuple, Optional, Set, Tuple

import requests
from utils import (
    download_with_sha256,
    error,
    error_message,
    notice,
    verify_command_available,
    warning,
)

# heading of a release section in CHANGES.md, e.g. "## GAP 4.13.1 (June 2024)"
# or "## GAP 4.13.1-beta1 (May 2024)"
RELEASE_HEADING = re.compile(r"^## GAP (\d+)\.(\d+)\.(\d+)(-\S+)? ", re.MULTILINE)
PR_LINK = re.compile(r"github\.com/gap-system/gap/pull/(\d+)")
# end of the subject of a squash-merged PR, which cherry-picks keep
PR_SUBJECT = re.compile(r"\(#(\d+)\)$")

NOT_NEEDED = "release notes: not needed"
USE_TITLE = "release notes: use title"
USE_BODY = "release notes: use body"
TO_BE_ADDED = "release notes: to be added"
# a PR should carry exactly one of these
STATUS_LABELS = (NOT_NEEDED, USE_TITLE, USE_BODY, TO_BE_ADDED)

# heading of the PR body section holding the entries for a PR labelled USE_BODY;
# "## Release notes" is the form used by OSCAR
BODY_HEADING = re.compile(
    r"^##\s+(?:Text for )?release notes\s*$", re.IGNORECASE | re.MULTILINE
)
BODY_ITEM = re.compile(r"[-*]\s+(.*)")
# labels for a single entry, e.g. "- Speed up `Foo` {topic: performance}"
ENTRY_LABELS = re.compile(r"\s*\{([^{}]*)\}\s*$")

# subsection of a release section, e.g. "### New features"
SUBSECTION_HEADING = re.compile(r"^### (.+?)[ \t]*$", re.MULTILINE)
PACKAGE_HEADING = "Package distribution"


def usage(name: str) -> None:
    print(f"Usage: `{name} NEWVERSION`")
    sys.exit(1)


def parse_version(version: str) -> Tuple[int, int, int]:
    """Returns the numeric part of a version such as 4.13.1 or 4.13.1-beta1.

    A pre-release and the release it leads up to have the same numeric part, and
    thus share a single section in CHANGES.md."""
    base, _, prerelease = version.partition("-")
    try:
        major, minor, patchlevel = map(int, base.split("."))
    except ValueError:
        error(f"invalid version '{version}', expected something like '4.13.1'")
    if major != 4:
        error("unexpected GAP version, not starting with '4.'")
    if "-" in version and not re.fullmatch(r"[A-Za-z][A-Za-z0-9.]*", prerelease):
        error(f"invalid pre-release suffix '-{prerelease}', expected e.g. '-beta1'")
    return major, minor, patchlevel


def heading_version(m: "re.Match[str]") -> Tuple[int, int, int]:
    return (int(m.group(1)), int(m.group(2)), int(m.group(3)))


def repo_root() -> str:
    res = subprocess.run(
        ["git", "rev-parse", "--show-toplevel"],
        check=False,
        capture_output=True,
        text=True,
    )
    if res.returncode != 0:
        error("not inside a git repository")
    return res.stdout.strip()


def is_existing_tag(tag: str) -> bool:
    res = subprocess.run(
        ["git", "show-ref", "--quiet", "--verify", "refs/tags/" + tag], check=False
    )
    return res.returncode == 0


def find_previous_version(version: str) -> str:
    major, minor, patchlevel = parse_version(version)
    if patchlevel != 0:
        patchlevel -= 1
        return f"{major}.{minor}.{patchlevel}"
    minor -= 1
    patchlevel = 0
    while True:
        v = f"{major}.{minor}.{patchlevel}"
        if not is_existing_tag("v" + v):
            break
        patchlevel += 1
    if patchlevel == 0:
        error("could not determine previous version")
    patchlevel -= 1
    return f"{major}.{minor}.{patchlevel}"


def package_infos_url(tag: str) -> str:
    return f"https://github.com/gap-system/PackageDistro/releases/download/{tag}/package-infos.json.gz"


def url_exists(url: str) -> bool:
    response = requests.head(url, allow_redirects=True)
    return response.status_code == 200


def package_updates(relnotes_file: io.StringIO, new_gap_version: str) -> None:
    # create tmp directory
    tmpdir = os.path.join(repo_root(), "tmp")
    notice(f"Files will be put in {tmpdir}")
    try:
        os.mkdir(tmpdir)
    except FileExistsError:
        pass

    old_gap_version = find_previous_version(new_gap_version)
    notice(
        f"generating package release notes for {old_gap_version} -> {new_gap_version}"
    )

    oldtag = "v" + old_gap_version
    newtag = "v" + new_gap_version
    if not url_exists(package_infos_url(newtag)):
        warning(
            f"no package infos found for {newtag} -- did you forget to tag "
            "gap-system/PackageDistro? Using latest instead"
        )
        newtag = "latest"

    # download package metadata
    old_json_file = f"{tmpdir}/package-infos-{oldtag}.json.gz"
    new_json_file = f"{tmpdir}/package-infos-{newtag}.json.gz"

    download_with_sha256(package_infos_url(oldtag), old_json_file)
    download_with_sha256(package_infos_url(newtag), new_json_file)

    # parse package metadata
    with gzip.open(old_json_file, "r") as f:
        old_json = json.load(f)

    with gzip.open(new_json_file, "r") as f:
        new_json = json.load(f)

    relnotes_file.write(f"### {PACKAGE_HEADING}\n\n")

    #
    # Detect new packages
    #
    added = new_json.keys() - old_json.keys()
    if len(added) > 0:
        relnotes_file.write("#### New packages redistributed with GAP\n\n")
        for p in sorted(added):
            pkg = new_json[p]
            name = pkg["PackageName"]
            home = pkg["PackageWWWHome"]
            desc = pkg["Subtitle"]
            vers = pkg["Version"]
            authors = ", ".join(
                [
                    x["FirstNames"] + " " + x["LastName"]
                    for x in pkg["Persons"]
                    if x["IsAuthor"]
                ]
            )
            relnotes_file.write(
                f"- [**{name}**]({home}) {vers}: {desc}, by {authors}\n"
            )
        relnotes_file.write("\n")

    #
    # Detect removed packages
    #
    removed = old_json.keys() - new_json.keys()
    if len(removed) > 0:
        relnotes_file.write("#### Packages no longer redistributed with GAP\n\n")
        for p in sorted(removed):
            name = old_json[p]["PackageName"]
            relnotes_file.write(f"- **{name}**: TODO\n")
        relnotes_file.write("\n")

    #
    # Detect updated packages
    #
    updated = new_json.keys() & old_json.keys()
    updated = [p for p in updated if old_json[p]["Version"] != new_json[p]["Version"]]
    if len(updated) > 0:
        relnotes_file.write(f"""
#### Updated packages redistributed with GAP

The GAP {new_gap_version} distribution contains {len(new_json)} packages, of which {len(updated)} have been
updated since GAP {old_gap_version}. The full list of updated packages is given below:

""".lstrip())
        for p in sorted(updated):
            old = old_json[p]
            new = new_json[p]
            name = new["PackageName"]
            home = new["PackageWWWHome"]
            oldversion = old["Version"]
            newversion = new["Version"]
            relnotes_file.write(
                f"- [**{name}**]({home}): {oldversion} -> {newversion}\n"
            )


# the following is a list of pairs [LABEL, DESCRIPTION]; the first entry is the name of a GitHub label
# (be careful to match them precisely), the second is a headline for a section the release notes; any PR with
# the given label is put into the corresponding section; each PR is put into only one section, the first one
# one from this list it fits in.
# See also <https://github.com/gap-system/gap/issues/4257>.
prioritylist = [
    ["release notes: highlight", "Highlights"],
    ["kind: new feature", "New features"],
    ["topic: performance", "Performance improvements"],
    ["kind: enhancement", "Improved and extended functionality"],
    ["kind: removal or deprecation", "Removed or obsolete functionality"],
    ["topic: packages", "Changes related to handling of packages"],
    ["topic: gac", "Changes to the GAP compiler"],
    ["topic: documentation", "Changes in the documentation"],
    ["topic: build system", "Build system"],
    ["topic: julia", "Changes to the **Julia** integration"],
    ["topic: libgap", "Changes to the `libgap` interface"],
    ["topic: HPC-GAP", "Changes to HPC-GAP"],
    ["kind: bug: wrong result", "Fixed bugs that could lead to incorrect results"],
    ["kind: bug: crash", "Fixed bugs that could lead to crashes"],
    [
        "kind: bug: unexpected error",
        "Fixed bugs that could lead to unexpected errors",
    ],
    ["kind: bug", "Other fixed bugs"],
]


def get_tag_date(tag: str) -> str:
    if not is_existing_tag(tag):
        error(f"tag '{tag}' does not exist")
    res = subprocess.run(
        ["git", "for-each-ref", "--format=%(creatordate:short)", "refs/tags/" + tag],
        check=True,
        capture_output=True,
        text=True,
    )
    return res.stdout.strip()


def rev_parse(rev: str) -> str:
    res = subprocess.run(
        ["git", "rev-parse", "--verify", "--quiet", rev],
        check=False,
        capture_output=True,
        text=True,
    )
    if res.returncode != 0:
        error(f"cannot resolve '{rev}'")
    return res.stdout.strip()


def rev_list(revs: str) -> Set[str]:
    res = subprocess.run(
        ["git", "rev-list", revs], check=True, capture_output=True, text=True
    )
    return set(res.stdout.split())


class Contents(NamedTuple):
    """The commits reachable from a tag, and the PRs named in their subjects."""

    commits: Set[str]
    numbers: Set[int]

    def has(self, pr: Dict[str, Any]) -> bool:
        return merge_commit(pr) in self.commits or pr["number"] in self.numbers


def tag_contents(tag: str) -> Contents:
    res = subprocess.run(
        ["git", "log", "--format=%H %s", tag],
        check=True,
        capture_output=True,
        text=True,
    )
    contents = Contents(set(), set())
    for line in res.stdout.splitlines():
        commit, _, subject = line.partition(" ")
        contents.commits.add(commit)
        m = PR_SUBJECT.search(subject.rstrip())
        if m:
            contents.numbers.add(int(m.group(1)))
    return contents


def branch_point(major: int, minor: int) -> Optional[str]:
    """Returns the commit on master from which `stable-X.Y` was branched, or
    None if there is no such branch yet. create_stable_branch.py commits "Start
    work on GAP X.(Y+1)" right on top of it, tagged `vX.(Y+1)dev`."""

    tag = f"v{major}.{minor + 1}dev"
    if is_existing_tag(tag):
        return rev_parse(tag + "^{commit}^")

    branch = f"stable-{major}.{minor}"
    res = subprocess.run(
        ["git", "for-each-ref", f"refs/heads/{branch}", f"refs/remotes/*/{branch}"],
        check=True,
        capture_output=True,
        text=True,
    )
    if res.stdout.strip():
        error(f"{branch} exists, but tag {tag} does not; fetch the tags")
    return None


PR_LIMIT = 1000


def get_pr_list(query: str) -> List[Dict[str, Any]]:
    query = f"base:master is:merged {query}"
    print("query: ", query)
    res = subprocess.run(
        [
            "gh",
            "pr",
            "list",
            "--search",
            query,
            "--json",
            "number,title,body,closedAt,labels,mergedAt,mergeCommit,author",
            "--limit",
            str(PR_LIMIT),
        ],
        check=True,
        capture_output=True,
        text=True,
    )
    prs = json.loads(res.stdout.strip())
    if len(prs) >= PR_LIMIT:
        warning(f"hit the limit of {PR_LIMIT} PRs, some may be missing")
    # sort by PR number, newest first, so that re-runs produce identical output
    return sorted(prs, key=lambda pr: pr["number"], reverse=True)


def entry_to_md(entry: Dict[str, Any]) -> str:
    """Returns markdown string for an entry from `merge_entries`"""
    links = ", ".join(
        f"[#{k}](https://github.com/gap-system/gap/pull/{k})"
        for k in sorted(entry["numbers"])
    )
    return f"- {links} {entry['title']}\n"


def has_label(pr: Dict[str, Any], label: str) -> bool:
    return any(x["name"] == label for x in pr["labels"])


def merge_commit(pr: Dict[str, Any]) -> Optional[str]:
    return (pr.get("mergeCommit") or {}).get("oid")


def in_release(
    pr: Dict[str, Any],
    version: str,
    earlier: Contents,
    branched: Optional[Set[str]],
) -> bool:
    """Returns whether the master PR `pr` is part of `version`.

    `earlier` is the contents of the tag the release period starts at: vX.Ydev
    for X.Y.0, vX.Y.(Z-1) for X.Y.Z. For X.Y.0, `branched` holds the commits
    from vX.Ydev up to the branch point of stable-X.Y, or is None if there is
    no such branch yet."""

    if earlier.has(pr):
        return False

    major, minor, patchlevel = parse_version(version)
    done = f"backport-to-{major}.{minor}-DONE"
    if patchlevel != 0:
        return has_label(pr, done)

    return branched is None or merge_commit(pr) in branched or has_label(pr, done)


def pending_backports(
    prs: List[Dict[str, Any]],
    version: str,
    earlier: Contents,
    branched: Optional[Set[str]],
) -> List[Dict[str, Any]]:
    """Returns the PRs labelled for backporting to stable-X.Y which are not
    part of `version` yet."""

    major, minor, _ = parse_version(version)
    label = f"backport-to-{major}.{minor}"
    return [
        pr
        for pr in prs
        if has_label(pr, label) and not in_release(pr, version, earlier, branched)
    ]


def is_dependabot_pr(pr: Dict[str, Any]) -> bool:
    author = pr.get("author") or {}
    login = author.get("login")
    if login in ("app/dependabot", "dependabot[bot]"):
        return True
    return author.get("is_bot", False) and has_label(pr, "dependencies")


def body_entries(pr: Dict[str, Any]) -> List[Tuple[str, Optional[List[str]]]]:
    """Returns the items listed in the release notes section of the body of
    `pr`, as pairs (text, labels); labels is None if the item gives none."""

    body = pr.get("body") or ""
    m = BODY_HEADING.search(body)
    if not m:
        return []

    items: List[str] = []
    in_item = False
    for line in body[m.end() :].splitlines():
        if line.startswith("#"):
            break
        item = BODY_ITEM.match(line)
        if item:
            items.append(item.group(1).strip())
            in_item = True
        elif not line.strip():
            in_item = False
        elif in_item:
            # a wrapped item
            items[-1] += " " + line.strip()

    entries: List[Tuple[str, Optional[List[str]]]] = []
    for text in items:
        labels = ENTRY_LABELS.search(text)
        if not labels:
            entries.append((text, None))
            continue
        names = [x.strip() for x in labels.group(1).split(",") if x.strip()]
        entries.append((text[: labels.start()], names))
    return entries


def release_notes_entries(pr: Dict[str, Any]) -> List[Dict[str, Any]]:
    """Returns the release notes entries of `pr`, each shaped like a PR whose
    title is the text of the entry. The labels given for a body entry replace
    those of the PR, so that its entries can go into different sections."""

    if has_label(pr, USE_BODY):
        return [
            {
                **pr,
                "title": text,
                "labels": (
                    pr["labels"] if labels is None else [{"name": x} for x in labels]
                ),
            }
            for text, labels in body_entries(pr)
        ]
    if has_label(pr, USE_TITLE):
        return [pr]
    return []


def body_problem(pr: Dict[str, Any]) -> str:
    """Returns what is wrong with the body entries of `pr`, or "" if nothing."""

    entries = body_entries(pr)
    if not entries:
        return "no entries"
    known = {label for label, _ in prioritylist}
    unknown = sorted(
        {x for _, labels in entries for x in labels or [] if x not in known}
    )
    if unknown:
        return "labels not in prioritylist: " + ", ".join(unknown)
    return ""


def merge_entries(entries: List[Dict[str, Any]]) -> List[Dict[str, Any]]:
    """Merges entries with identical text into one listing all their PRs and
    carrying all their labels, so that several PRs can share an entry."""

    merged: Dict[str, Dict[str, Any]] = {}
    for entry in entries:
        m = merged.setdefault(
            entry["title"], {"title": entry["title"], "numbers": set(), "labels": []}
        )
        m["numbers"].add(entry["number"])
        m["labels"] += entry["labels"]
    return list(merged.values())


def release_notes_section(prs: List[Dict[str, Any]], new_version: str) -> str:
    """Returns the CHANGES.md section for the given release."""

    month = datetime.now().strftime("%B")
    year = datetime.now().year

    out = io.StringIO()
    entries = merge_entries([e for pr in prs for e in release_notes_entries(pr)])
    out.write(f"""## GAP {new_version} ({month} {year})

The following gives an overview of the changes compared to the previous
release. This list is not complete, many more internal or minor changes
were made, but we tried to only list those changes which we think might
affect some users directly.

""")

    for label, headline in prioritylist:
        matches = [entry for entry in entries if has_label(entry, label)]
        print(f"Entries with label '{label}': ", len(matches))
        if len(matches) == 0:
            continue
        out.write("### " + headline + "\n\n")
        for entry in matches:
            out.write(entry_to_md(entry))
            entries.remove(entry)
        out.write("\n")

    # The remaining entries have no "kind" or "topic" label from the priority list
    # (may have other "kind" or "topic" label outside the priority list).
    # Check their list in the release notes, and adjust labels if appropriate.
    if len(entries) > 0:
        out.write("### Other changes\n\n")
        for entry in entries:
            out.write(entry_to_md(entry))
        out.write("\n")

    package_updates(out, new_version)

    return out.getvalue().rstrip("\n") + "\n"


def notes_path(root: str, version: str) -> str:
    """Returns the path of the hand-written notes for `version`, which its
    pre-releases share."""

    major, minor, patchlevel = parse_version(version)
    return os.path.join(
        root, "dev", "releases", "notes", f"{major}.{minor}.{patchlevel}.md"
    )


def split_subsections(text: str) -> Tuple[str, List[Tuple[str, str]]]:
    """Splits Markdown into the text before its first `###` heading and a list
    of (heading, body) pairs."""

    headings = list(SUBSECTION_HEADING.finditer(text))
    if not headings:
        return text, []
    bodies = [
        text[m.end() : headings[i + 1].start() if i + 1 < len(headings) else len(text)]
        for i, m in enumerate(headings)
    ]
    return text[: headings[0].start()], [
        (m.group(1), body) for m, body in zip(headings, bodies)
    ]


def add_notes(section: str, notes: str) -> str:
    """Adds hand-written `notes` to the generated `section`: their text before
    the first `###` heading goes after the introduction, each of their `###`
    subsections at the start of the generated one of the same name, or else as
    a new subsection before the package distribution."""

    if not notes.strip():
        return section

    intro, generated = split_subsections(section)
    preamble, curated = split_subsections(notes)
    curated_bodies = dict(curated)
    generated_headings = {heading for heading, _ in generated}

    out = intro.rstrip("\n") + "\n\n"
    if preamble.strip():
        out += preamble.strip("\n") + "\n\n"

    def block(heading: str, body: str) -> str:
        return f"### {heading}\n\n" + body.strip("\n") + "\n\n"

    new = [(h, b) for h, b in curated if h not in generated_headings]
    for heading, body in generated:
        if heading == PACKAGE_HEADING:
            out += "".join(block(h, b) for h, b in new)
            new = []
        if heading in curated_bodies:
            body = curated_bodies[heading].strip("\n") + "\n\n" + body.strip("\n")
        out += block(heading, body)
    out += "".join(block(h, b) for h, b in new)

    return out.rstrip("\n") + "\n"


def listed_earlier(content: str, version: str) -> Set[int]:
    """Returns the numbers of the PRs which the CHANGES.md `content` lists for
    releases leading up to `version`: all earlier ones for X.Y.0, but only
    those of the X.Y series for X.Y.Z, as a fix can be backported to several
    stable branches."""

    key = parse_version(version)
    first = (0, 0, 0) if key[2] == 0 else (key[0], key[1], 0)
    headings = list(RELEASE_HEADING.finditer(content))
    numbers: Set[int] = set()
    for i, m in enumerate(headings):
        if not first <= heading_version(m) < key:
            continue
        end = headings[i + 1].start() if i + 1 < len(headings) else len(content)
        numbers |= {int(n) for n in PR_LINK.findall(content, m.end(), end)}
    return numbers


def update_changes_md(path: str, new_version: str, section: str) -> None:
    """Insert `section` into the CHANGES.md file at `path`, replacing any existing
    sections for the same version -- including those of its pre-releases, which
    the new section supersedes. Running this repeatedly for one version is
    idempotent."""

    with open(path, "r", encoding="utf-8") as f:
        content = f.read()

    key = parse_version(new_version)
    section = section.rstrip("\n") + "\n\n"
    headings = list(RELEASE_HEADING.finditer(content))

    # byte ranges of the sections superseded by the new one
    obsolete = [
        (m.start(), headings[i + 1].start() if i + 1 < len(headings) else len(content))
        for i, m in enumerate(headings)
        if heading_version(m) == key
    ]

    if obsolete:
        replaced = [
            m.group(0).removeprefix("## ").strip()
            for m in headings
            if heading_version(m) == key
        ]
        # cut from the back, so that the offsets of earlier sections still apply
        for start, end in reversed(obsolete):
            content = content[:start] + content[end:]
        at = obsolete[0][0]
        content = content[:at] + section + content[at:]
        notice(f"Replaced in {path}: " + ", ".join(replaced))
    else:
        older = next(
            (m.start() for m in headings if heading_version(m) < key), len(content)
        )
        content = content[:older].rstrip("\n") + "\n\n" + section + content[older:]
        notice(f"Inserted a GAP {new_version} section into {path}")

    with open(path, "w", encoding="utf-8") as f:
        f.write(content.rstrip("\n") + "\n")


def pr_to_line(pr: Dict[str, Any]) -> str:
    k = pr["number"]
    return f"  https://github.com/gap-system/gap/pull/{k}  {pr['title']}"


def contradictory_labels(pr: Dict[str, Any]) -> List[str]:
    """Returns the release notes status labels of `pr` if there are several."""

    labels = [x for x in STATUS_LABELS if has_label(pr, x)]
    return labels if len(labels) > 1 else []


def report_unsorted_prs(
    prs: List[Dict[str, Any]], pending: List[Dict[str, Any]], version: str
) -> None:
    """Report PRs which need manual attention on stderr. `prs` includes those
    labelled "release notes: not needed"."""

    contradictory = [
        (pr, labels) for pr in prs + pending if (labels := contradictory_labels(pr))
    ]
    prs = [pr for pr in prs if not has_label(pr, NOT_NEEDED)]
    to_be_added = [pr for pr in prs if has_label(pr, TO_BE_ADDED)]
    uncategorized = [
        pr
        for pr in prs
        if not any(has_label(pr, x) for x in (TO_BE_ADDED, USE_TITLE, USE_BODY))
    ]
    bad_body = [
        (pr, problem)
        for pr in prs
        if has_label(pr, USE_BODY) and (problem := body_problem(pr))
    ]

    if to_be_added:
        warning(f'{len(to_be_added)} PRs labelled "{TO_BE_ADDED}":')
        for pr in to_be_added:
            print(pr_to_line(pr), file=sys.stderr)
        warning(
            f'Check their title and labels, then relabel to "{USE_TITLE}"; or list '
            f'their entries under "## Text for release notes" and relabel to "{USE_BODY}".'
        )

    if uncategorized:
        warning(f"{len(uncategorized)} PRs without any release notes label:")
        for pr in uncategorized:
            print(pr_to_line(pr), file=sys.stderr)
        warning(
            'Apply the same steps as above, or label them "release notes: not needed".'
        )

    if bad_body:
        warning(f'{len(bad_body)} PRs labelled "{USE_BODY}" need their body fixed:')
        for pr, problem in bad_body:
            print(f"{pr_to_line(pr)}  ({problem})", file=sys.stderr)

    if contradictory:
        error_message(
            f"{len(contradictory)} PRs with contradictory release notes labels:"
        )
        for pr, labels in contradictory:
            print(f"{pr_to_line(pr)}  ({', '.join(labels)})", file=sys.stderr)
        error_message(f'Remove all but one of them. Until then, "{NOT_NEEDED}" wins.')

    if pending:
        major, minor, _ = parse_version(version)
        warning(
            f"{len(pending)} PRs still labelled backport-to-{major}.{minor} are "
            "not listed; if backported already, "
            f"relabel them to backport-to-{major}.{minor}-DONE:"
        )
        for pr in pending:
            print(pr_to_line(pr), file=sys.stderr)

    if not to_be_added and not uncategorized and not bad_body and not contradictory:
        notice("All PRs are categorized")


def main(new_version: str) -> None:
    verify_command_available("git")
    verify_command_available("gh")
    major, minor, patchlevel = parse_version(new_version)
    branched: Optional[Set[str]] = None
    if patchlevel == 0:
        # "major" GAP release which changes just the minor version: the PRs
        # merged into master since vX.Ydev, up to the branch point of
        # stable-X.Y if it exists, plus those backported to it
        basetag = f"v{major}.{minor}dev"
        branch = branch_point(major, minor)
        if branch:
            print(f"stable-{major}.{minor} was branched at {branch}")
            branched = rev_list(f"{basetag}..{branch}")
        startdate = get_tag_date(basetag)
        print("Base tag was created ", startdate)
        query = f"merged:>={startdate}"
    else:
        # "minor" GAP release which changes just the patchlevel: the PRs
        # backported to stable-X.Y since X.Y.(Z-1), whenever they were merged
        basetag = f"v{major}.{minor}.{patchlevel - 1}"
        if not is_existing_tag(basetag):
            error(f"tag '{basetag}' does not exist")
        query = f'label:"backport-to-{major}.{minor}-DONE"'

    print("Base tag is", basetag)
    earlier = tag_contents(basetag)

    # PRs released already, for X.Y.0 in an X.(Y-1).Z release
    changes_md = os.path.join(repo_root(), "CHANGES.md")
    with open(changes_md, "r", encoding="utf-8") as f:
        listed = listed_earlier(f.read(), new_version)

    print("Downloading PR lists")
    prs = [
        pr
        for pr in get_pr_list(query)
        if not is_dependabot_pr(pr)
        and pr["number"] not in listed
        and in_release(pr, new_version, earlier, branched)
    ]
    pending = pending_backports(
        get_pr_list(f'label:"backport-to-{major}.{minor}"'),
        new_version,
        earlier,
        branched,
    )

    section = release_notes_section(
        [pr for pr in prs if not has_label(pr, NOT_NEEDED)], new_version
    )
    notes_file = notes_path(repo_root(), new_version)
    if os.path.exists(notes_file):
        notice(f"Adding the notes in {notes_file}")
        with open(notes_file, "r", encoding="utf-8") as f:
            section = add_notes(section, f.read())

    update_changes_md(changes_md, new_version, section)
    report_unsorted_prs(prs, pending, new_version)


if __name__ == "__main__":
    # the argument is the new version
    if len(sys.argv) != 2:
        usage(sys.argv[0])

    main(sys.argv[1])
