# Building Blue Goose Launcher

Clone with `git clone --recurse-submodules`. Build prerequisites and platform instructions are in [the Prism development wiki](https://prismlauncher.org/wiki/development/build-instructions/). This fork starts from upstream tag `12.0.0`, commit `9e44e925e7c8b16e2935de3e6878483afef8b032`, including its prerelease history. The 12.x maintenance branch is merged through [9119acc19](https://github.com/PrismLauncher/PrismLauncher/commit/9119acc1953716e4434e34e22bcb9f4a8d8d15e4). Additional upstream fixes cover package paths, backup filenames, duplicate resources and plain-text notes.

The private repository's **Build** workflow builds and tests Linux x86-64, Windows x64 and universal macOS (Intel and Apple Silicon), then packages the results as workflow artifacts. Dispatch with build type Release. Temporary workflow artifacts expire after seven days. Attach the exact installers to a GitHub Release before expiry for long-term testing. macOS previews support private in-app launcher updates. Pack updates run independently.

For a quick check, select one platform and enable **skip-packaging** to run the normal build and tests without producing installers or uploading artifacts. Leave it unchecked for tester builds. Keep **macos-26** for the Apple Silicon host. Both Mac hosts build the same universal package.

The job summary shows how many vcpkg archives were reusable. New toolchains and dependency updates can require a cold build. Linux also reports compiler cache statistics in **Show compiler cache usage**. The workflow checks the cached Qt SDK before running the installer and replaces it if the check fails. Each build job has a 90-minute limit, with a five-minute default timeout per test.

## Preview releases

Publish each tester build on the private GitHub Releases page as a tagged prerelease, even when a feature is pending or uses a placeholder. Include the changelog, attach the installers available for that version, and list any missing packages or placeholder features in the release notes.

Publish previews in version order and verify that the new entry appears above the previous one. Keep older releases, notes, and installers available so testers can compare builds and identify regressions.

For a private preview, add `.github/release-notes/<version>.md` on `main`. Run **Build** on that branch with **all**, **Release**, packaging enabled, a three-part **preview-version** and **publish-preview** checked. Only this opt-in run publishes a prerelease. It checks the four downloads after every platform passes, publishes them at the tested commit and signs and pushes the macOS feed. Leave publication unchecked for ordinary builds.

The workflow passes **preview-version** to all three platforms as `Launcher_PREVIEW_VERSION`. If omitted, CMake uses the Blue Goose source version. Keep `Launcher_PRISM_VERSION` in sync with the actual upstream base when merging Prism changes. Only the Blue Goose repository and its macOS appcast are eligible for launcher updates.

For a manual macOS preview, set **preview-version** in the Build workflow to the release's three-part version, such as `0.2.0`. The workflow embeds the public key from `SPARKLE_ED25519_PUBLIC_KEY` and signs update archives with the Actions secret `SPARKLE_ED25519_KEY`. Attach the exact workflow ZIP as `BlueGooseLauncher-macOS-universal.zip` and the DMG for manual installs. After publishing the `v<version>-preview` release, run `.github/scripts/make-macos-appcast.py` with Python 3.11 or later, the release tag, the local ZIP path, `--repo The-Blue-Goose/blue-goose-launcher` and `--sign-tool /path/to/Sparkle/bin/sign_update`. The script uses the `blue-goose-launcher` signing key in your macOS Keychain. Commit and push the generated `updates/macos.xml` to `main`.

Testers install their first updater-enabled macOS preview manually. Install GitHub CLI, sign in with `gh auth login --hostname github.com` using an account with access to the private repository, and reopen Blue Goose. The app can then check for and install signed updates. Unsigned-in testers can keep downloading from the release page with a signed-in browser. Apple Developer ID signing and notarization are separate from the Sparkle signatures.

## Provider configuration

Register the fork's Microsoft application for Minecraft sign-in and obtain its CurseForge API key. Set the Actions repository variable `LAUNCHER_MSA_CLIENT_ID` and secret `LAUNCHER_CURSEFORGE_API_KEY` before building for players. Pull request and merge queue builds omit the CurseForge credential. Local CMake builds accept the case-sensitive environment variables `Launcher_MSA_CLIENT_ID` and `Launcher_CURSEFORGE_API_KEY` on initial configuration, or explicit `-DLauncher_MSA_CLIENT_ID=...` and `-DLauncher_CURSEFORGE_API_KEY=...`. Upstream's client identifiers are excluded from these builds. Modrinth browsing is available independently.

## Working on the library

- [PackHome](../launcher/bluegoose/PackHome.cpp) owns navigation, drops, review, export and the star. [Artwork](../launcher/bluegoose/Artwork.cpp) keeps personal layer choices outside the collection.
- [Collection](../launcher/bluegoose/Collection.cpp) validates and saves the portable format. Change the [README](../README.md#collection-format), [examples](examples/) and [tests](../tests/BlueGooseRelease_test.cpp) in the same change as the reader.
- [Library](../launcher/bluegoose/Library.cpp) stores subscriptions, source identities and visibility in the local profile. [Repositories](../launcher/bluegoose/Repositories.cpp) handles polling, the management dialogs and uninstall. A remote catalog always goes through the stricter portable reader.
- [Fetch](../launcher/bluegoose/Fetch.cpp) handles the launcher’s HTTPS requests. [OfficialPack](../launcher/bluegoose/OfficialPack.cpp) resolves releases, creates managed instances and integrates the installer with Prism launch tasks.

With a configured build tree and testing enabled, run the following from the source directory. Substitute your build directory for `build`. These commands run locally.

```sh
cmake --build build --parallel
ctest --test-dir build -R BlueGooseRelease --output-on-failure
ctest --test-dir build --output-on-failure
```

Run the executable with `-d /path/to/empty/test-profile` for isolated manual tests. Start with [preview.json](examples/preview.json). The [0.2.0 checklist](0.2.0.md) tracks remaining platform and live-service checks.
