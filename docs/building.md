# Building Blue Goose Launcher

Clone with `git clone --recurse-submodules`. Build prerequisites and platform instructions are in [the Prism development wiki](https://prismlauncher.org/wiki/development/build-instructions/). This fork starts from upstream tag `12.0.0`, commit `9e44e925e7c8b16e2935de3e6878483afef8b032`, including its prerelease history. The 12.x maintenance branch is merged through [9119acc19](https://github.com/PrismLauncher/PrismLauncher/commit/9119acc1953716e4434e34e22bcb9f4a8d8d15e4). Additional upstream fixes cover package paths, backup filenames, duplicate resources and plain-text notes.

The **Build** workflow builds and tests Linux x86-64, Windows x64 and universal macOS (Intel and Apple Silicon). Use **Release** for distribution. Temporary workflow artifacts expire after seven days. macOS launcher updates use Sparkle. Pack updates run independently.

For a quick check, select one platform and enable **skip-packaging** to run the normal build and tests without producing installers or uploading artifacts. Leave it unchecked for tester builds. Keep **macos-26** for the Apple Silicon host. Both Mac hosts build the same universal package.

The job summary shows how many vcpkg archives were reusable. New toolchains and dependency updates can require a cold build. Linux also reports compiler cache statistics in **Show compiler cache usage**. The workflow checks the cached Qt SDK before running the installer and replaces it if the check fails. Each build job has a 90-minute limit, with a five-minute default timeout per test.

## Preview releases

Publish tester builds as tagged GitHub prereleases. List missing functionality and placeholders in the changelog. Keep the repository visibility unchanged throughout the build and publication. The workflow verifies the Mac update mode against repository visibility and checks that the tested commit is still at the tip of main.

Keep the release notes and tags in version order for regression testing. The 0.1.x binary downloads were retired before the public preview. Check credentials before sharing any archived private build.

For a preview, add `.github/release-notes/<version>.md` on `main`. Run **Build** on that branch with **all**, **Release**, packaging enabled, a three-part **preview-version** and **publish-preview** checked. Only this opt-in run publishes a prerelease. It checks the four downloads after every platform passes, publishes them at the tested commit and signs and pushes the macOS feed. Leave publication unchecked for ordinary builds.

The workflow passes **preview-version** to all three platforms as `Launcher_PREVIEW_VERSION`. If omitted, CMake uses the Blue Goose source version. Keep `Launcher_PRISM_VERSION` in sync with the actual upstream base when merging Prism changes. Only the Blue Goose repository and its macOS appcast are eligible for launcher updates.

For a manual macOS preview, set **preview-version** in the Build workflow to the release's three-part version, such as `0.2.0`. The workflow embeds the public key from `SPARKLE_ED25519_PUBLIC_KEY` and signs update archives with the Actions secret `SPARKLE_ED25519_KEY`. Attach the exact workflow ZIP as `BlueGooseLauncher-macOS-universal.zip` and the DMG for manual installs. After publishing the `v<version>-preview` release, run `.github/scripts/make-macos-appcast.py` with Python 3.11 or later, the release tag, the local ZIP path, `--repo The-Blue-Goose/blue-goose-launcher` and `--sign-tool /path/to/Sparkle/bin/sign_update`. The script uses the `blue-goose-launcher` signing key in your macOS Keychain. Commit and push the generated `updates/macos.xml` to `main`.

Install the first public macOS preview from its DMG. A public build reads the signed feed and downloads the public release ZIP without looking up GitHub credentials. To switch from a private 0.1.x build, install the new DMG manually. Apple Developer ID signing and notarization are separate from Sparkle signatures.

For private previews the workflow sets `Launcher_MACOS_PRIVATE_UPDATES=ON`. To receive those updates, install GitHub CLI, sign in with `gh auth login --hostname github.com` using an account with access, and reopen Blue Goose. Local builds default to public update mode. Both modes need the configured Blue Goose feed URL and matching Sparkle public key to enable updates.

## Provider configuration

Register the fork's Microsoft application and set the Actions repository variable `LAUNCHER_MSA_CLIENT_ID`. Minecraft Services access still needs separate verification.

Public builds omit the shared CurseForge key. Players can enter their own in **Settings → Services** and restart the launcher. Only manual builds on a private repository's `main` branch receive the optional Actions secret `LAUNCHER_CURSEFORGE_API_KEY`. A key compiled into the application can be recovered from a download. Never redistribute a private build containing one. Modrinth browsing is available independently.

Local CMake builds accept the case-sensitive environment variables `Launcher_MSA_CLIENT_ID` and `Launcher_CURSEFORGE_API_KEY` on initial configuration. Use a clean build tree or explicitly clear `-DLauncher_CURSEFORGE_API_KEY:STRING=` when switching to a distributable build. Do not commit credentials or build caches.

## Launcher icon

Use the **Ripple** pixel goose for Blue Goose Launcher. Keep the gold star and cyan water on the same borderless blue gradient across platforms.

- The [default SVG](../program_info/io.github.TheBlueGoose.BlueGooseLauncher.svg) and [dark SVG](../program_info/bluegoose-dark.svg) supply the Qt interface. The window, Home and About dialog follow the active palette. Switch between Blue Goose Light and Blue Goose Dark with Home open to check the change.
- Windows uses `program_info/bluegoose.ico`. Linux installs the default SVG and the 256-pixel PNG. Both use the flat artwork. Keep the bundled [launcher symbol](../launcher/resources/multimc/scalable/launcher.svg) in sync with the default SVG.
- [BlueGooseLauncher.icon](../program_info/BlueGooseLauncher.icon) contains separate goose, star and ripple layers. Xcode 26 and later compile the default and dark background gradients for macOS. The system adds its own mask. Keep `program_info/bluegoose.icns` as the static fallback.

## Working on the library

- [PackHome](../launcher/bluegoose/PackHome.cpp) owns navigation, drops, review, export and the star. [Artwork](../launcher/bluegoose/Artwork.cpp) keeps personal layer choices outside the collection.
- [Collection](../launcher/bluegoose/Collection.cpp) validates and saves the portable format. Change the [README](../README.md#collection-format), [examples](examples/) and [tests](../tests/BlueGooseRelease_test.cpp) in the same change as the reader.
- [Library](../launcher/bluegoose/Library.cpp) stores subscriptions, source identities and visibility in the local profile. [Repositories](../launcher/bluegoose/Repositories.cpp) handles polling, the management dialogs and uninstall. A remote catalog always goes through the stricter portable reader.
- [Fetch](../launcher/bluegoose/Fetch.cpp) handles the launcher’s HTTPS requests. [OfficialPack](../launcher/bluegoose/OfficialPack.cpp) resolves releases, creates managed instances and integrates the installer with Prism launch tasks.

For a local release check, start with a configured build tree and testing enabled. Substitute your build directory for `build`. The first command enables the same warnings-as-errors setting as the GitHub Actions `ci` preset. Each platform still needs its own compiler check.

```sh
cmake -S . -B build -DLauncher_WARNING_AS_ERROR=ON
cmake --build build --parallel
ctest --test-dir build -R BlueGooseRelease --output-on-failure
ctest --test-dir build --output-on-failure
```

Run the executable with `-d /path/to/empty/test-profile` for isolated manual tests. Start with [preview.json](examples/preview.json). The [0.2.0 checklist](0.2.0.md) tracks remaining platform and live-service checks.
