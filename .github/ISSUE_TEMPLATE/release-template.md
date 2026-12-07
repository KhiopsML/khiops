---
name: Release template
about: Track the preparation, testing, and finalization of a Khiops release.
title: 'Prepare release X.X.X'
labels: ''
assignees: ''

---

<!-- release-issue-checklist:start -->
- **Preparation**
  - [ ] Create a `prepare-release-x.y.z` branch based on the `main` (or `main-v10`) branch, then check it out
  - [ ] Update the `README.txt` and `WHATSNEW.txt` in the `packaging/common/khiops` directory
  - [ ] Update the [PDF documentation][pdf-docs]
  - [ ] Update the technical repository [khiops-win-install-assets][win-install-assets]
    - Update the versions of all assets that require an update, namely:
      - Khiops PDF Docs
      - Java JRE installer
      - MS MPI installer
  - [ ] Update the Windows assets tag/version in the Windows installer workflow (`pack-nsis.yml`)
  - [ ] Update the Khiops version to `x.y.z-(a|b|rc).w` in the `src/Learning/KWUtils/KWKhiopsVersion.h` header file
  - [ ] Create a PR from the `prepare-release-x.y.z` branch and have it reviewed
  - [ ] Once the PR is approved, merge it into the `main` branch
  - [ ] Create the `x.y.z-(a|b|rc).w` pre-release tag on the `main` branch (see [Versioning](https://github.com/KhiopsML/khiops/blob/main/doc/development/release-process.md#versioning))
    - Example: `git tag 10.2.1-a.1 main`
- **Full Test Loop**
  - [ ] Push the `x.y.z-(a|b|rc).w` pre-release tag
    - Example: `git push origin tag 10.2.1-a.1`
    - This will create a pre-release entry in the [Releases section][khiops-releases] containing all CI/CD-generated packages.
  - [ ] Publish the Conda packages `x.y.z` to the `conda-forge` Conda channel. [See the dedicated Conda section](#publish-the-conda-packages-xyz-to-the-conda-forge-conda-channel)
  - [ ] Publish the pip packages to TestPyPI:
    - Run the manual "pip packaging" action. Select the current tag as the `branch` input and `testpypi` as the Python repository.
  - [ ] Test the conda packages with the manual action `Test Conda Packages`.
  - [ ] Run the end-to-end tests (also known as `LearningTest`) in all supported environments
    - If you find major issues, create issues and PRs to address them, then return to "Create pre-release tag..."
  - [ ] Execute the [manual tests for the GUI packages][manual-tests]

- **Finalize the Release**
  - [ ] Update `src/Learning/KWUtils/KWKhiopsVersion.h` to the final release version, `x.y.z`
  - [ ] Create the final release tag (see also [Versioning](https://github.com/KhiopsML/khiops/blob/main/doc/development/release-process.md#versioning)):
      - Tag the `main` branch (`git tag x.y.z main` then `git push origin tag x.y.z`)
      - This will create an entry in the [Releases section][khiops-releases] containing all CI/CD-generated packages.
  - [ ] Sign the Windows installer:
    - Run the [Windows installer workflow][win-installer-wf] from the tag and select the "Sign installer and binaries" checkbox.
    - This will replace the Windows installer in the release with a signed version.
  - [ ] Copy the release notes from [packaging/common/khiops/WHATSNEW.txt](https://github.com/KhiopsML/khiops/blob/main/packaging/common/khiops/WHATSNEW.txt) to the new [GitHub release entry][khiops-releases].
  - [ ] Remove any packages that are not intended for release.
    - We create additional packages for testing purposes (for example, `kni-transfer`).
  - [ ] Publish the Conda packages `x.y.z` to the `conda-forge` Conda channel. [See the dedicated Conda section](#publish-the-conda-packages-xyz-to-the-conda-forge-conda-channel)
  - [ ] Publish the pip packages to PyPI with **signed** binaries:
    - Run the manual "pip packaging" action. Select the current tag as the `branch` input, `pypi` as the Python repository, and check the "Sign Windows binaries ..." box.
  - [ ] Publish the pip packages to TestPyPI to facilitate downstream CI/CD processes for enabler packaging and delivery:
    - Run the manual "pip packaging" action. Select the current tag as the `branch` input and `testpypi` as the Python repository.
  - [ ] Set the release as "latest" and unset its "pre-release" status.
  - [ ] Update the [KNI tutorial](https://github.com/KhiopsML/KNI-tutorial) repository by running the `update-kni-tutorial` workflow from the tag you just created.
  - [ ] Release the Linux packages on DCR with help from the GitLab repository `release_khiops_packages`.
  - [ ] Release the `khiops-python` enabler.
  - [ ] Release the `khiops-docker` enabler.
  - [ ] Release the `khiops-notebook` enabler.
    - **At this point the update of the website is unblocked**

### Publish the Conda packages `x.y.z` to the `conda-forge` Conda channel
  - [ ] Create a _personal_ fork of the GitHub repository `https://github.com/conda-forge/khiops-binaries-feedstock`.
  - [ ] Create a branch named `update-version-to-x-y-z` in your `khiops-binaries-feedstock` fork.
  - [ ] Update the following fields in `khiops-binaries-feedstock/recipe/meta.yaml` on the new branch:
    - Set `khiops_version` to `x.y.z`.
    - Set `source: sha256` to the SHA-256 checksum of the source tarball for the `x.y.z` GitHub release:
         ```bash
         curl -sL  https://github.com/KhiopsML/khiops/archive/refs/tags/x.y.z.tar.gz | openssl sha256 | awk '{print $NF}'
         ```
    - [ ] In `recipes/conda_build_config.yaml`, set the `channel_targets: - conda-forge <label>` value to `main` for official releases or `rc` for pre-releases.
    - [ ] Create a pull request from the new branch in the `khiops-binaries-feedstock` repository.
    - [ ] Request that the repository be re-rendered for the PR, following the instructions in the PR.

[khiops-releases]: https://github.com/KhiopsML/khiops/releases
[manual-tests]: https://github.com/KhiopsML/khiops/wiki/Release-Process#manual-testing-procedure
[pdf-docs]: https://github.com/khiopsml/khiops-pdf-docs
[win-install-assets]: https://github.com/khiopsml/khiops-win-install-assets
[win-installer-wf]: https://github.com/KhiopsML/khiops/actions/workflows/pack-nsis.yml
<!-- release-issue-checklist:end -->
