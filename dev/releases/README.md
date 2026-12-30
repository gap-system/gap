# How to release GAP version X.Y.Z

**These instructions assume the following**
- It has been agreed to make a release called `X.Y.Z` from the `stable-X.Y` branch.
    - Note that most likely `X=4` for the foreseeable future.
- All changes to be included in the release are now present in the `stable-X.Y` branch.
    - This includes the release notes for version `X.Y.Z` being included in `CHANGES.md`;
      see [`README.release_notes.md`](README.release_notes.md) for how to produce them.

If there is no `stable-X.Y` branch yet (i.e. you are trying to release version `X.Y.0`),
see the next section.

## Releasing `X.Y.0` and its betas

Betas of `X.Y.0`, such as `X.Y.0-beta1`, can be tagged in two ways:

- On `master`, before `stable-X.Y` exists; 4.16.0-beta1 and 4.16.0-beta2 were
  made this way. In the steps below, use `master` in place of `stable-X.Y`.
- On `stable-X.Y`; 4.17.0-beta1 was made this way, right after branching.

A beta stays a pre-release on GitHub, so stop after step 5 of the quick guide.

Either way, create `stable-X.Y` with `dev/releases/create_stable_branch.py Y` before
the final `X.Y.0`. From then on, changes reach `X.Y.0` only by backporting:
label their pull requests `backport-to-X.Y`, and `backport-to-X.Y-DONE` once
they are on `stable-X.Y`.

`release_notes.py X.Y.0` (or `X.Y.0-betaN`) follows this. Before branching, it
lists the pull requests merged into `master` since the tag `vX.Ydev`. Afterwards,
it lists those merged up to the branch point (the parent of the commit tagged
`vX.(Y+1)dev` by `create_stable_branch.py`) plus those labelled
`backport-to-X.Y-DONE`, and reports those still labelled `backport-to-X.Y` as
pending.

## The release process for GAP -- the quick guide

This is the way the process should happen in practice, with the help of GitHub Actions. Instructions for achieving the same without GitHub Actions are given later (in case GitHub Actions breaks or disappears).

1. In the `gap-system/PackageDistro` GitHub repository, create an annotated and signed tag `vX.Y.Z` based on its latest `main` branch (this determines which packages get into the release) and push the tag. For example:
    ```
    VER=X.Y.Z      # to avoid typing
    git checkout main
    git pull
    git tag -s -m "Version ${VER}" v${VER} main
    git push origin v${VER}
    ```
2. Wait. Pushing the tag triggers the “[Assemble the package distribution](https://github.com/gap-system/PackageDistro/actions/workflows/assemble-distro.yml)” GitHub Actions workflow on `gap-system/PackageDistro`. This takes a few minutes.
3. In the `gap-system/gap` GitHub repository, create an annotated and signed tag `vX.Y.Z` at the appropriate commit in the `stable-X.Y` branch, and push the tag. For example:
    ```
    VER=X.Y.Z      # again, in case this is a fresh shell
    git checkout stable-${VER%.*}
    git pull
    git tag -s -m "Version ${VER}" v${VER} stable-${VER%.*}
    git push origin v${VER}
    ```
4. Wait. Pushing the tag triggers the “[Wrap releases](https://github.com/gap-system/gap/actions/workflows/release.yml)” GitHub Actions workflow on `gap-system/gap`, which wraps the release archives and Windows installers, and creates a release on GitHub with the archives and installers attached. This takes around 90 minutes.
5. Once the “Wrap releases” workflow has finished, check its log for obvious errors. Also visit the page of the release under <https://github.com/gap-system/gap/releases/> and check that everything looks right, and all files are present (including the Windows .exe installer), e.g. by comparing the asset list to the previous release. At the time of writing, a regular GAP release has 22 assets: 11 files, each with a matching `.sha256` file.
6. Edit the new release under <https://github.com/gap-system/gap/releases/> and
  change the release from "pre-release" to "latest release" (i.e., on <https://github.com/gap-system/gap/releases/edit/vX.Y.Z> disable "Set as a pre-release" and enable "Set as the latest release").
7. Next either manually dispatch the “[Sync](https://github.com/gap-system/GapWWW/actions/workflows/sync.yml)” GitHub Actions workflow on `gap-system/GapWWW`, or wait overnight for it to happen on schedule.
    - This workflow creates a pull request to `gap-system/GapWWW`, which updates the GAP website according to the release data hosted on `gap-system/gap`.  Check that the result is sensible.
8. When it is time to publicise the new GAP release, merge the pull request to GapWWW.
9. Nothing further is needed for the new manual to appear on <https://docs.gap-system.org>, or for the release files to appear on <https://files.gap-system.org>: both hosts mirror new releases by themselves, usually within an hour of step 6 above. See step 10 of the detailed guide below for how to check on them, or to trigger them early.


## The release process for GAP -- the more detailed guide

In practice, you should use the process described above. The following information is mostly relevant for people who may wish to maintain/update/upgrade the release system for GAP.

A GitHub access token is required for the scripts to interact with GitHub; see the [GitHub access token](#github-access-token) section below.

### Dependencies
Before starting the release process, make sure the following are available:
- All tools required to build GAP (as outlined in the GAP root `README.md`)
- The `git` command line tool
- The `gh` command line tool (only needed by `release_notes.py`)
- The `curl` command line tool
- Python (version >= 3.11, which is what our CI uses)
- The Python modules listed in `requirements.txt`, installed e.g. via
  `pip3 install -r dev/releases/requirements.txt`


### Steps

1. Access your local clone of the GAP repository.
2. Make sure that your clone is up to date with `gap-system/gap`.
3. Create an annotated and signed tag `vX.Y.Z` in your clone at the appropriate commit in the `stable-X.Y` branch, and push the tag to `gap-system/gap`. For example:
    ```
    git tag -s -m "Version X.Y.Z" vX.Y.Z stable-X.Y
    git push origin vX.Y.Z
    ```
4. Pushing the tag will trigger the “[Wrap releases](https://github.com/gap-system/gap/actions/workflows/release.yml)” GitHub Actions workflow on `gap-system/gap`. This does the following steps:
   1. Check out GAP at the appropriate commit.
   2. Run `make_archives.py` from the GAP root directory, which:
      - Exports the repository content into a new temporary directory `tmp/` via `git archive`.
      - Patches the release version and dates in `configure.ac`.
      - Builds GAP and HPC-GAP.
      - Fetches the appropriate GAP package tarballs.
      - Builds GAP's manuals.
      - Builds the json package.
      - Creates `package-infos.json.gz`, which contains JSON metadata of all distributed packages.
      - Creates `help-links.json.gz`, which contains JSON data for cross-referencing between manuals, and is used by the GAP website.
      - Cleans everything up.
      - Builds the tarballs and zips of GAP and its packages.
      - Writes a file `MANIFEST` which contains a list of all files to be uploaded.
   3. Run `make_github_release.py vX.Y.Z tmp/` from the GAP root directory; `tmp/` is the path to the temporary directory created by `make_archives.py`.
      - Creates the release on GitHub which matches the tag.
      - Uploads the archives listed in the `MANIFEST` file as assets, along with a corresponding `.sha256` file.
   4. Create some Windows installers and upload them to the GitHub release, too. A Windows computer is required for this step.
5. Access your local clone of the `GapWWW` repository.
6. Make sure that your clone is up to date with `gap-system/GapWWW`.
7. Check out the master branch.
8. Start website update: either as described above via a workflow in the `GapWWW` repository; or switch to the root directory of `GapWWW` and run `etc/update_website.py` there (see also `etc/update_website.py --help`). This:
   - Fetches the GitHub releases data from `gap-system/gap`.
   - Deletes, modifies, and adds various JSON and HTML files according to this data.
9. Inspect the changes, and commit and push them to the master branch to `gap-system/GapWWW`.
10. Nothing needs to be done for <https://docs.gap-system.org> and
    <https://files.gap-system.org>. Both hosts check GitHub hourly and pick up
    any release they do not have yet: the manuals are built and installed by
    `etc/mirror-manuals.py` from `gap-system/GapWWW`, and the release archives
    are mirrored by the scripts in <https://github.com/gap-system/gap-files>.

    Both only consider proper releases, so nothing happens until the release has
    been switched from "pre-release" to "latest release" in step 6 above. Once it
    has, allow an hour; building the manuals then takes about another ten
    minutes.

    To publish immediately rather than waiting for the next hourly run:
    ```
    # both assume the host aliases are set up in ~/.ssh/config

    ssh gap-docs
    systemctl --user start gap-docs-manuals.service
    journalctl --user -u gap-docs-manuals.service -n 20

    ssh gap-files
    systemctl --user start gap-files-releases.service
    journalctl --user -u gap-files-releases.service -n 20
    ```

    Should the automation be broken, the scripts that used to do this by hand,
    `./download_manuals.sh X.Y.Z` and `./download_release.sh X.Y.Z`, are still
    present in the home directory on the respective host.

11. Check that <https://docs.gap-system.org> shows the new manuals, and that
    <https://files.gap-system.org> has the new archives.


## Post-release instructions

Once all the above has been completed, do the following:

- Write a release announcement to the GAP Forum and GAP mailing list
- Update <https://www.wikidata.org/wiki/Q677161>
- Update <https://en.wikipedia.org/wiki/GAP_(computer_algebra_system)>
  (and possibly also translations)
- Copy the section for the release in `CHANGES.md` from `stable-X.Y` to `master`;
  `release_notes.py` relies on it to not list the same pull requests again
- Close the GitHub milestone for the release, if there is one, and move any
  issues still open in it to the next milestone
- Look for merged pull requests still labelled `backport-to-X.Y` which did not
  make it into the release, and decide for each whether it waits for the next
  patch release or loses the label


## GitHub access token

Various scripts in the same folder as this README need limited read/write access to the GAP repository in order to interact with the GitHub API, including to create a release and upload release archives. To do so, the scripts must authenticate with GitHub, which requires a so-called "personal access token".
You can generate such a token as follows (see also [the GitHub documentation](https://docs.github.com/en/github/authenticating-to-github/keeping-your-account-and-data-secure/creating-a-personal-access-token)):

1. Go to <https://github.com/settings/tokens>.
2. Click **Generate new token**, and choose the classic variant.
3. Select the scope "public_repo", and give your token a descriptive name.
4. Click **Generate token** at the bottom of the page.
5. Copy the token to your clipboard. For security reasons, after you navigate off the page, you will not be able to see the token again. You therefore should store the token somewhere, such as in the file mentioned in item 4 of the list below.

The scripts that require an access token look for one in the following places, with the following precedence:
1. The argument `--token`, if supported and given.
2. The environment variable `GITHUB_TOKEN`, if set.
3. The current git configuration, via `git config --get github.token`.
4. The contents of the file `~/.github_shell_token`, if existent and non-empty.
