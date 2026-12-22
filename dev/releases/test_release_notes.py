import os
import subprocess

import pytest
import release_notes

CHANGES_MD = """# GAP - history of changes

## GAP 4.13.1 (June 2024)

- something

## GAP 4.13.0 (March 2024)

- something else
"""


def write_changes(tmp_path, content=CHANGES_MD):
    path = tmp_path / "CHANGES.md"
    path.write_text(content, encoding="utf-8")
    return str(path)


def test_update_changes_md_inserts_new_section(tmp_path):
    path = write_changes(tmp_path)
    release_notes.update_changes_md(
        path, "4.14.0", "## GAP 4.14.0 (May 2026)\n\n- new\n"
    )
    assert open(path, encoding="utf-8").read() == """# GAP - history of changes

## GAP 4.14.0 (May 2026)

- new

## GAP 4.13.1 (June 2024)

- something

## GAP 4.13.0 (March 2024)

- something else
"""


def test_update_changes_md_is_idempotent(tmp_path):
    path = write_changes(tmp_path)
    section = "## GAP 4.14.0 (May 2026)\n\n- new\n"
    release_notes.update_changes_md(path, "4.14.0", section)
    once = open(path, encoding="utf-8").read()
    release_notes.update_changes_md(path, "4.14.0", section)
    assert open(path, encoding="utf-8").read() == once


def test_update_changes_md_replaces_existing_section(tmp_path):
    path = write_changes(tmp_path)
    release_notes.update_changes_md(
        path, "4.13.1", "## GAP 4.13.1 (June 2024)\n\n- rewritten\n"
    )
    content = open(path, encoding="utf-8").read()
    assert "- rewritten\n" in content
    assert "- something\n" not in content
    assert "- something else\n" in content


def test_update_changes_md_inserts_in_the_middle(tmp_path):
    path = write_changes(
        tmp_path,
        "# GAP - history of changes\n\n## GAP 4.13.1 (June 2024)\n\n- a\n\n"
        "## GAP 4.12.2 (December 2022)\n\n- b\n",
    )
    release_notes.update_changes_md(
        path, "4.13.0", "## GAP 4.13.0 (March 2024)\n\n- c\n"
    )
    content = open(path, encoding="utf-8").read()
    assert (
        content.index("## GAP 4.13.1")
        < content.index("## GAP 4.13.0")
        < content.index("## GAP 4.12.2")
    )


def test_update_changes_md_appends_oldest_section(tmp_path):
    path = write_changes(tmp_path)
    release_notes.update_changes_md(
        path, "4.12.2", "## GAP 4.12.2 (December 2022)\n\n- old\n"
    )
    content = open(path, encoding="utf-8").read()
    assert content.endswith("## GAP 4.12.2 (December 2022)\n\n- old\n")
    assert content.index("## GAP 4.13.0") < content.index("## GAP 4.12.2")


def test_update_changes_md_supersedes_prereleases(tmp_path):
    path = write_changes(tmp_path)
    release_notes.update_changes_md(
        path, "4.14.0-beta1", "## GAP 4.14.0-beta1 (April 2026)\n\n- beta1\n"
    )
    release_notes.update_changes_md(
        path, "4.14.0-beta2", "## GAP 4.14.0-beta2 (April 2026)\n\n- beta2\n"
    )
    content = open(path, encoding="utf-8").read()
    assert "beta1" not in content
    assert content.count("## GAP 4.14.0") == 1

    release_notes.update_changes_md(
        path, "4.14.0", "## GAP 4.14.0 (May 2026)\n\n- final\n"
    )
    content = open(path, encoding="utf-8").read()
    assert "beta" not in content
    assert content == """# GAP - history of changes

## GAP 4.14.0 (May 2026)

- final

## GAP 4.13.1 (June 2024)

- something

## GAP 4.13.0 (March 2024)

- something else
"""


def test_update_changes_md_keeps_neighbours_of_a_prerelease(tmp_path):
    path = write_changes(
        tmp_path,
        "# GAP - history of changes\n\n## GAP 4.13.1-beta1 (May 2024)\n\n- beta\n\n"
        "## GAP 4.13.0 (March 2024)\n\n- older\n",
    )
    release_notes.update_changes_md(
        path, "4.13.1", "## GAP 4.13.1 (June 2024)\n\n- final\n"
    )
    content = open(path, encoding="utf-8").read()
    assert "- older\n" in content
    assert content.index("## GAP 4.13.1 (June 2024)") < content.index("## GAP 4.13.0")


def test_parse_version_accepts_prereleases():
    assert release_notes.parse_version("4.13.1") == (4, 13, 1)
    assert release_notes.parse_version("4.13.1-beta1") == (4, 13, 1)
    assert release_notes.parse_version("4.13.0-rc2") == (4, 13, 0)


def test_is_dependabot_pr_detects_dependabot_author():
    pr = {
        "author": {"is_bot": True, "login": "app/dependabot"},
        "labels": [
            {"name": "dependencies"},
            {"name": "github_actions"},
        ],
    }

    assert release_notes.is_dependabot_pr(pr)

    pr = {
        "author": {"is_bot": True, "login": "app/notdependabot"},
        "labels": [
            {"name": "dependencies"},
            {"name": "github_actions"},
        ],
    }

    assert release_notes.is_dependabot_pr(pr)

    pr = {
        "author": {"is_bot": False, "login": "app/dependabot"},
        "labels": [
            {"name": "dependencies"},
            {"name": "github_actions"},
        ],
    }

    assert release_notes.is_dependabot_pr(pr)

    pr = {
        "author": {"is_bot": False, "login": "app/notdependabot"},
        "labels": [
            {"name": "dependencies"},
            {"name": "github_actions"},
        ],
    }

    assert not release_notes.is_dependabot_pr(pr)

    pr = {
        "author": {"is_bot": False, "login": "app/dependabot"},
        "labels": [
            {"name": "github_actions"},
        ],
    }

    assert release_notes.is_dependabot_pr(pr)

    pr = {
        "author": {"is_bot": False, "login": "app/notdependabot"},
        "labels": [
            {"name": "github_actions"},
        ],
    }

    assert not release_notes.is_dependabot_pr(pr)

    pr = {
        "author": {"is_bot": True, "login": "app/notdependabot"},
        "labels": [
            {"name": "github_actions"},
        ],
    }

    assert not release_notes.is_dependabot_pr(pr)

    pr = {
        "author": {"is_bot": False, "login": "dependabot[bot]"},
        "labels": [
            {"name": "github_actions"},
        ],
    }

    assert release_notes.is_dependabot_pr(pr)

    pr = {
        "author": {"login": "dependabot[bot]"},
        "labels": [
            {"name": "github_actions"},
        ],
    }

    assert release_notes.is_dependabot_pr(pr)

    pr = {
        "author": {"login": "app/notdependabot"},
        "labels": [
            {"name": "github_actions"},
        ],
    }

    assert not release_notes.is_dependabot_pr(pr)

    pr = {
        "author": {"login": "app/notdependabot"},
        "labels": [
            {"name": "dependencies"},
            {"name": "github_actions"},
        ],
    }

    assert not release_notes.is_dependabot_pr(pr)


def make_pr(number, title="", labels=(), body=""):
    return {
        "number": number,
        "title": title,
        "labels": [{"name": x} for x in labels],
        "body": body,
    }


def entries_of(pr):
    return [
        (e["title"], [x["name"] for x in e["labels"]])
        for e in release_notes.release_notes_entries(pr)
    ]


def test_release_notes_entries_use_title():
    pr = make_pr(1, "Fix `Foo`", ["release notes: use title", "kind: bug"])
    assert entries_of(pr) == [("Fix `Foo`", ["release notes: use title", "kind: bug"])]
    assert entries_of(make_pr(1, "Fix `Foo`", ["kind: bug"])) == []


def test_release_notes_entries_use_body():
    body = (
        "Summary\r\n\r\n## Text for release notes\r\n\r\n"
        "- Fix `Foo` {kind: bug}\r\n"
        "* Speed up `Bar` for\r\n"
        "  large groups {topic: performance, release notes: highlight}\r\n"
        "- Document `Baz`\r\n\r\n"
        "Not an entry\r\n\r\n"
        "## Further details\r\n\r\n- not an entry either\r\n"
    )
    pr = make_pr(7, "ignored", ["release notes: use body", "kind: bug"], body)
    assert entries_of(pr) == [
        ("Fix `Foo`", ["kind: bug"]),
        (
            "Speed up `Bar` for large groups",
            ["topic: performance", "release notes: highlight"],
        ),
        ("Document `Baz`", ["release notes: use body", "kind: bug"]),
    ]


def test_release_notes_entries_accepts_oscar_heading():
    pr = make_pr(7, "", ["release notes: use body"], "## Release Notes\n- Fix `Foo`\n")
    assert entries_of(pr) == [("Fix `Foo`", ["release notes: use body"])]


def test_release_notes_section_sorts_body_entries(monkeypatch):
    monkeypatch.setattr(release_notes, "package_updates", lambda out, version: None)
    body = (
        "## Text for release notes\n\n"
        "- Fix `Foo` {kind: bug}\n"
        "- Speed up `Bar` {topic: performance}\n"
    )
    prs = [
        make_pr(2, "Add `Qux`", ["release notes: use title", "kind: new feature"]),
        make_pr(1, "ignored", ["release notes: use body"], body),
    ]
    section = release_notes.release_notes_section(prs, "4.14.0")
    assert section.endswith("""### New features

- [#2](https://github.com/gap-system/gap/pull/2) Add `Qux`

### Performance improvements

- [#1](https://github.com/gap-system/gap/pull/1) Speed up `Bar`

### Other fixed bugs

- [#1](https://github.com/gap-system/gap/pull/1) Fix `Foo`
""")


def test_body_problem():
    labels = ["release notes: use body"]
    assert release_notes.body_problem(make_pr(1, "", labels, "")) == "no entries"
    body = "## Text for release notes\n\nsee title\n"
    assert release_notes.body_problem(make_pr(1, "", labels, body)) == "no entries"
    body = (
        "## Text for release notes\n\n- Fix `Foo` {kind: bug, kind:bug}\n- Fix `Bar`\n"
    )
    assert (
        release_notes.body_problem(make_pr(1, "", labels, body))
        == "labels not in prioritylist: kind:bug"
    )
    body = "## Text for release notes\n\n- Fix `Foo` {kind: bug}\n- Fix `Bar`\n"
    assert release_notes.body_problem(make_pr(1, "", labels, body)) == ""


def test_release_notes_section_merges_identical_entries(monkeypatch):
    monkeypatch.setattr(release_notes, "package_updates", lambda out, version: None)
    body = (
        "## Text for release notes\n\n"
        "- Speed up `Bar` {topic: performance}\n"
        "- Fix `Foo` {kind: bug}\n"
        "- Fix `Foo` {kind: bug}\n"
    )
    prs = [
        make_pr(3, "Fix `Foo`", ["release notes: use title", "kind: bug"]),
        make_pr(2, "Speed up `Bar`", ["release notes: use title", "kind: bug"]),
        make_pr(1, "ignored", ["release notes: use body"], body),
    ]
    section = release_notes.release_notes_section(prs, "4.14.0")
    assert section.endswith("""### Performance improvements

- [#1](https://github.com/gap-system/gap/pull/1), [#2](https://github.com/gap-system/gap/pull/2) Speed up `Bar`

### Other fixed bugs

- [#1](https://github.com/gap-system/gap/pull/1), [#3](https://github.com/gap-system/gap/pull/3) Fix `Foo`
""")


GENERATED = """## GAP 4.14.0 (May 2026)

Intro.

### New features

- [#2](https://github.com/gap-system/gap/pull/2) Add `Qux`

### Package distribution

#### Updated packages redistributed with GAP

- [**foo**](https://example.org): 1.0 -> 1.1
"""


def test_add_notes_without_notes_keeps_section():
    assert release_notes.add_notes(GENERATED, "") == GENERATED


def test_add_notes_puts_preamble_after_intro():
    assert release_notes.add_notes(GENERATED, "Note that X.\n").startswith(
        "## GAP 4.14.0 (May 2026)\n\nIntro.\n\nNote that X.\n\n### New features\n"
    )


def test_add_notes_prepends_to_matching_section():
    notes = "### Package distribution\n\n#### Notable package updates\n\n- foo\n"
    assert release_notes.add_notes(GENERATED, notes).endswith(
        """### Package distribution

#### Notable package updates

- foo

#### Updated packages redistributed with GAP

- [**foo**](https://example.org): 1.0 -> 1.1
"""
    )


def test_add_notes_puts_new_sections_before_packages():
    notes = "### Removed functionality\n\n- `Bar`\n"
    assert """- [#2](https://github.com/gap-system/gap/pull/2) Add `Qux`

### Removed functionality

- `Bar`

### Package distribution
""" in release_notes.add_notes(GENERATED, notes)


def test_add_notes_is_idempotent_on_regeneration(tmp_path):
    path = write_changes(tmp_path)
    section = release_notes.add_notes(GENERATED, "Note that X.\n")
    release_notes.update_changes_md(path, "4.14.0", section)
    once = open(path, encoding="utf-8").read()
    release_notes.update_changes_md(path, "4.14.0", section)
    assert open(path, encoding="utf-8").read() == once


def test_notes_path_ignores_prerelease_suffix():
    assert release_notes.notes_path("/r", "4.17.0-beta1") == os.path.join(
        "/r", "dev", "releases", "notes", "4.17.0.md"
    )


def test_contradictory_labels():
    labels = ["release notes: not needed", "release notes: use title", "kind: bug"]
    assert release_notes.contradictory_labels(make_pr(1, "", labels)) == [
        "release notes: not needed",
        "release notes: use title",
    ]
    labels = ["release notes: use title", "release notes: highlight"]
    assert release_notes.contradictory_labels(make_pr(1, "", labels)) == []


def test_report_unsorted_prs(capsys):
    prs = [
        make_pr(4, "Both", ["release notes: not needed", "release notes: use title"]),
        make_pr(3, "Irrelevant", ["release notes: not needed"]),
        make_pr(2, "Unlabelled"),
        make_pr(1, "Fine", ["release notes: use title"]),
    ]
    pending = [
        make_pr(
            5,
            "Pending",
            [
                "release notes: not needed",
                "release notes: use title",
                "backport-to-4.17",
            ],
        )
    ]
    release_notes.report_unsorted_prs(prs, pending, "4.17.0")
    err = capsys.readouterr().err
    assert "2 PRs with contradictory release notes labels" in err
    assert "pull/4  Both  (release notes: not needed, release notes: use title)" in err
    assert "1 PRs without any release notes label" in err
    assert "pull/2  Unlabelled" in err
    assert "pull/3" not in err and "pull/1" not in err
    assert "1 PRs still labelled backport-to-4.17 are not listed" in err
    assert "pull/5  Pending" in err


def make_merged_pr(number, commit, labels=()):
    return {**make_pr(number, labels=labels), "mergeCommit": {"oid": commit}}


# PRs merged into master: "old" before v4.17dev, "early" before and "late"
# after the branch point of stable-4.17
EARLIER = release_notes.Contents({"old"}, set())
BRANCHED = {"early"}


def selected(prs, version, branched, earlier=EARLIER):
    return [
        pr["number"]
        for pr in prs
        if release_notes.in_release(pr, version, earlier, branched)
    ]


def test_in_release_major_before_branching():
    prs = [
        make_merged_pr(4, "late"),
        make_merged_pr(3, "early", ["backport-to-4.16-DONE"]),
        make_merged_pr(2, "early"),
        make_merged_pr(1, "old"),
    ]
    assert selected(prs, "4.17.0-beta1", None) == [4, 3, 2]


def test_in_release_major_after_branching():
    prs = [
        make_merged_pr(6, "late", ["backport-to-4.17"]),
        make_merged_pr(5, "late", ["backport-to-4.17-DONE"]),
        make_merged_pr(4, "late"),
        make_merged_pr(3, "early", ["backport-to-4.16-DONE"]),
        make_merged_pr(2, "early"),
        make_merged_pr(1, "old"),
    ]
    assert selected(prs, "4.17.0", BRANCHED) == [5, 3, 2]
    assert [
        pr["number"]
        for pr in release_notes.pending_backports(prs, "4.17.0", EARLIER, BRANCHED)
    ] == [6]


def test_in_release_minor():
    # v4.17.0 contains the master commits up to the branch point, and #4 as a
    # cherry-pick; #2 was merged before v4.17.0, but backported after it
    earlier = release_notes.Contents({"old", "early"}, {4})
    prs = [
        make_merged_pr(5, "early", ["backport-to-4.17-DONE"]),
        make_merged_pr(4, "late", ["backport-to-4.17-DONE"]),
        make_merged_pr(3, "late", ["backport-to-4.17"]),
        make_merged_pr(2, "late", ["backport-to-4.17-DONE"]),
        make_merged_pr(1, "early", ["backport-to-4.16-DONE"]),
    ]
    assert selected(prs, "4.17.1", None, earlier) == [2]
    assert [
        pr["number"]
        for pr in release_notes.pending_backports(prs, "4.17.1", earlier, None)
    ] == [3]


def git(*args):
    config = ["user.name=x", "user.email=x@example.org", "commit.gpgsign=false"]
    options = [x for c in config for x in ("-c", c)]
    subprocess.run(["git", *options, *args], check=True, capture_output=True)


def test_branch_point(tmp_path, monkeypatch):
    monkeypatch.chdir(tmp_path)
    git("init", "-q", "-b", "master")
    for name in ("base", "branch point", "Start work on GAP 4.18"):
        git("commit", "-q", "--allow-empty", "-m", name)
    assert release_notes.branch_point(4, 17) is None
    git("branch", "stable-4.17", "HEAD^")
    with pytest.raises(SystemExit):
        release_notes.branch_point(4, 17)
    git("tag", "v4.18dev")
    assert release_notes.branch_point(4, 17) == release_notes.rev_parse("HEAD^")


def test_listed_earlier():
    content = """## GAP 4.17.0-beta1 (December 2026)

- [#3](https://github.com/gap-system/gap/pull/3) Three

## GAP 4.16.1 (August 2026)

- [#1](https://github.com/gap-system/gap/pull/1), [#2](https://github.com/gap-system/gap/pull/2) One
"""
    assert release_notes.listed_earlier(content, "4.17.0") == {1, 2}
    assert release_notes.listed_earlier(content, "4.16.1") == set()
    # #1 and #2 may have been backported to stable-4.17 as well
    assert release_notes.listed_earlier(content, "4.17.1") == {3}


def test_tag_contents(tmp_path, monkeypatch):
    monkeypatch.chdir(tmp_path)
    git("init", "-q", "-b", "master")
    for name in ("Fix `Foo` (#1)", 'Revert "Fix `Foo` (#1)" (#2)', "No PR (#3) here"):
        git("commit", "-q", "--allow-empty", "-m", name)
    git("tag", "v4.17.0")
    contents = release_notes.tag_contents("v4.17.0")
    assert contents.numbers == {1, 2}
    assert release_notes.rev_parse("HEAD") in contents.commits
    assert len(contents.commits) == 3


def test_main_major_after_branching(tmp_path, monkeypatch, capsys):
    path = write_changes(
        tmp_path,
        "# GAP - history of changes\n\n## GAP 4.16.1 (August 2026)\n\n"
        "- [#7](https://github.com/gap-system/gap/pull/7) Change 7\n",
    )
    queries = {
        "merged:>=2026-05-27": [
            make_merged_pr(7, "early", ["release notes: use title"]),
            make_merged_pr(
                5, "late", ["release notes: use title", "backport-to-4.17-DONE"]
            ),
            make_merged_pr(4, "late", ["release notes: use title"]),
            make_merged_pr(
                3, "early", ["release notes: not needed", "release notes: use title"]
            ),
            make_merged_pr(2, "early", ["release notes: use title"]),
        ],
        'label:"backport-to-4.17"': [
            make_merged_pr(6, "late", ["release notes: use title", "backport-to-4.17"])
        ],
    }
    for prs in queries.values():
        for pr in prs:
            pr["title"] = f"Change {pr['number']}"
    monkeypatch.setattr(release_notes, "verify_command_available", lambda cmd: None)
    monkeypatch.setattr(release_notes, "repo_root", lambda: str(tmp_path))
    monkeypatch.setattr(release_notes, "get_tag_date", lambda tag: "2026-05-27")
    monkeypatch.setattr(release_notes, "branch_point", lambda major, minor: "bp")
    monkeypatch.setattr(release_notes, "tag_contents", lambda tag: EARLIER)
    monkeypatch.setattr(
        release_notes, "rev_list", lambda revs: {"v4.17dev..bp": BRANCHED}[revs]
    )
    monkeypatch.setattr(release_notes, "get_pr_list", lambda query: queries[query])
    monkeypatch.setattr(release_notes, "package_updates", lambda out, version: None)

    release_notes.main("4.17.0")

    content = open(path, encoding="utf-8").read()
    assert "Change 5" in content and "Change 2" in content
    assert content.count("Change 7") == 1
    assert "Change 4" not in content and "Change 3" not in content
    err = capsys.readouterr().err
    assert "pull/3  Change 3" in err
    assert "pull/6  Change 6" in err


def test_main_minor(tmp_path, monkeypatch, capsys):
    path = write_changes(
        tmp_path,
        "# GAP - history of changes\n\n## GAP 4.17.0 (December 2026)\n\n- old\n\n"
        "## GAP 4.16.2 (December 2026)\n\n"
        "- [#2](https://github.com/gap-system/gap/pull/2) Change 2\n",
    )
    labels = ["release notes: use title", "backport-to-4.17-DONE"]
    queries = {
        'label:"backport-to-4.17-DONE"': [
            make_merged_pr(3, "late", labels),
            # also backported to stable-4.16, and released in 4.16.2
            make_merged_pr(2, "late", labels),
            make_merged_pr(1, "late", labels),
        ],
        'label:"backport-to-4.17"': [],
    }
    for pr in queries['label:"backport-to-4.17-DONE"']:
        pr["title"] = f"Change {pr['number']}"
    contents = {"v4.17.0": release_notes.Contents({"early"}, {1})}
    monkeypatch.setattr(release_notes, "verify_command_available", lambda cmd: None)
    monkeypatch.setattr(release_notes, "repo_root", lambda: str(tmp_path))
    monkeypatch.setattr(release_notes, "is_existing_tag", lambda tag: tag in contents)
    monkeypatch.setattr(release_notes, "tag_contents", lambda tag: contents[tag])
    monkeypatch.setattr(release_notes, "get_pr_list", lambda query: queries[query])
    monkeypatch.setattr(release_notes, "package_updates", lambda out, version: None)

    release_notes.main("4.17.1")

    content = open(path, encoding="utf-8").read()
    section = content[: content.index("## GAP 4.17.0")]
    assert "Change 3" in section and "Change 2" in section
    assert "Change 1" not in section
