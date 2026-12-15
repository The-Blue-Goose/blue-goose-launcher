# Blue Goose Launcher

Blue Goose is an independent, native C++/Qt fork of [Prism Launcher](https://prismlauncher.org/) for players who build and share custom Minecraft Java Edition modpacks. Each pack gets a cover, a logo and a page of its own. The goal is to let a server owner send friends one collection file, then use packwiz to keep each installation on the release the server runs.

[Private previews](https://github.com/The-Blue-Goose/blue-goose-launcher/releases) · [0.2.0 design](docs/0.2.0.md) · [Milestone and tasks](https://github.com/The-Blue-Goose/blue-goose-launcher/milestone/1) · [Self-host the website](website/README.md)

![Preview of the Blue Goose pack library with four example packs](website/dist/assets/launcher.webp)

## What you can try in 0.1.6

- Browse four illustrated **placeholders** on the home carousel. Right-click a pack or its artwork to change or restore its logo. The cover and Prism icon remain separate. The packs await their first published manifests.
- Open **Prism library** for personal instances, settings, accounts and mod management. Return with **Blue Goose home**. Under **Settings → Appearance**, **Blue Goose (System)** follows the desktop while **Material (Automatic)** adjusts icon contrast. Choose **Blue Goose Light**, **Blue Goose Dark** or another Prism theme for a fixed look. This fork includes a native macOS fix for missing checkboxes in lists such as Mods.
- Click the goose in the library toolbar to show or hide the background. **Goose Pack** offers Blue Goose and the MultiMC Background Cat. Use **Open Folder** to add your own artwork or a pack with a `goosepack.json` or Prism-compatible `catpack.json` manifest, then click **Reload All**.
- The built-in **TBG Packs** path checks a GitHub release pointer and uses packwiz before launch. See [publishing a pack](#publishing-a-pack). Ordinary personal instances keep Prism’s launch path.

**Sign-in status.** Each player needs a Microsoft account with access to Minecraft Java Edition for authenticated play. Microsoft browser redirects have been tested. Minecraft Services returned HTTP 403 at token exchange. Game authentication, multiplayer and complete provider downloads still need verification. Keep server authentication enabled.

## Proposed for 0.2.0

Import a shared JSON collection or a single packwiz manifest. Keep personal additions alongside subscriptions. Customize backgrounds and logos independently, use permitted provider art when available and follow a server’s tested release. Only distribute files you own or have permission to share. The [sample collection](website/dist/blue-goose.example.json) references four pairs of local assets. Its null sources intentionally disable installation. The import format and UI are proposals.

## Developer guide

Keep the [design](docs/0.2.0.md), milestone, release notes and [website status](website/README.md) in sync when capabilities ship. The current catalog is in [OfficialPack.cpp](launcher/bluegoose/OfficialPack.cpp), the home screen in [PackHome.cpp](launcher/bluegoose/PackHome.cpp) and the embedded artwork in [packart.qrc](launcher/bluegoose/packart.qrc).

### Building and accounts

Clone with `git clone --recurse-submodules`. Build prerequisites and platform instructions are in [the Prism development wiki](https://prismlauncher.org/wiki/development/build-instructions/). This fork starts from upstream tag `12.0.0`, commit `9e44e925e7c8b16e2935de3e6878483afef8b032`, including its prerelease history. The 12.x maintenance branch is merged through [9119acc19](https://github.com/PrismLauncher/PrismLauncher/commit/9119acc1953716e4434e34e22bcb9f4a8d8d15e4). Additional upstream fixes cover package paths, backup filenames, duplicate resources and plain-text notes.

The private repository's **Build** workflow builds and tests Linux x86-64, Windows x64 and universal macOS (Intel and Apple Silicon), then packages the results as workflow artifacts. Dispatch with build type Release. Temporary workflow artifacts expire after seven days. Attach the exact installers to a GitHub Release before expiry for long-term testing. macOS previews support private in-app launcher updates. Pack updates run independently.

For a quick check, select one platform and enable **skip-packaging** to run the normal build and tests without producing installers or uploading artifacts. Leave it unchecked for tester builds. Keep **macos-26** for the Apple Silicon host. Both Mac hosts build the same universal package.

The job summary shows how many vcpkg archives were reusable. New toolchains and dependency updates can require a cold build. Linux also reports compiler cache statistics in **Show compiler cache usage**. The workflow checks the cached Qt SDK before running the installer and replaces it if the check fails. Each build job has a 90-minute limit, with a five-minute default timeout per test.

### Preview releases

Publish each tester build on the private GitHub Releases page as a tagged prerelease, even when a feature is pending or uses a placeholder. Include the changelog, attach the installers available for that version, and list any missing packages or placeholder features in the release notes.

Publish previews in version order and verify that the new entry appears above the previous one. Keep older releases, notes, and installers available so testers can compare builds and identify regressions.

For a private preview, add `.github/release-notes/<version>.md` on `main`. Run **Build** on that branch with **all**, **Release**, packaging enabled, a three-part **preview-version** and **publish-preview** checked. Only this opt-in run publishes a prerelease. It checks the four downloads after every platform passes, publishes them at the tested commit and signs and pushes the macOS feed. Leave publication unchecked for ordinary builds.

For a manual macOS preview, set **preview-version** in the Build workflow to the release's three-part version, such as `0.1.3`. The workflow embeds the public key from `SPARKLE_ED25519_PUBLIC_KEY` and signs update archives with the Actions secret `SPARKLE_ED25519_KEY`. Attach the exact workflow ZIP as `BlueGooseLauncher-macOS-universal.zip` and the DMG for manual installs. After publishing the `v<version>-preview` release, run `.github/scripts/make-macos-appcast.py` with Python 3.11 or later, the release tag, the local ZIP path, `--repo The-Blue-Goose/blue-goose-launcher` and `--sign-tool /path/to/Sparkle/bin/sign_update`. The script uses the `blue-goose-launcher` signing key in your macOS Keychain. Commit and push the generated `updates/macos.xml` to `main`.

Testers install their first updater-enabled macOS preview manually. Install GitHub CLI, sign in with `gh auth login --hostname github.com` using an account with access to the private repository, and reopen Blue Goose. The app can then check for and install signed updates. Unsigned-in testers can keep downloading from the release page with a signed-in browser. Apple Developer ID signing and notarization are separate from the Sparkle signatures.

Register the fork's Microsoft application for Minecraft sign-in and obtain its CurseForge API key. Set the Actions repository variable `LAUNCHER_MSA_CLIENT_ID` and secret `LAUNCHER_CURSEFORGE_API_KEY` before building for players. Pull request and merge queue builds omit the CurseForge credential. Local CMake builds accept the case-sensitive environment variables `Launcher_MSA_CLIENT_ID` and `Launcher_CURSEFORGE_API_KEY` on initial configuration, or explicit `-DLauncher_MSA_CLIENT_ID=...` and `-DLauncher_CURSEFORGE_API_KEY=...`. Upstream's client identifiers are excluded from these builds. Modrinth browsing is available independently.

## Publishing a pack

The default distribution origin is a **separate, anonymously readable** GitHub repository named `The-Blue-Goose/blue-goose-packs`. The launcher source stays private. No distribution repository or pack content is created by this fork. Until a pack is published its detail page shows that it is awaiting a server release. Clients do not need GitHub credentials for pack updates.

| Pack | Directory and channel ID |
| --- | --- |
| Create: Keep Creating | keep-creating |
| Cobblemon Refined | cobblemon-refined |
| Create: Cobblemon | create-cobblemon |
| Vanilla with Sprinkles | vanilla-with-sprinkles |

1. In the pack repository, commit the packwiz project under its directory above. Its root must contain `pack.toml` and the index. Set the actual Minecraft version and at most one of Fabric, Forge, NeoForge or Quilt in `[versions]`. Run `packwiz refresh` and push all tracked pack files. Record the **full 40-character commit SHA**.
2. During server maintenance, install the server side of that **exact commit** and the matching Minecraft/server loader. From the server game directory, use the bundled installer with `java -cp packwiz-installer.jar link.infra.packwiz.installer.Main -g -s server https://raw.githubusercontent.com/The-Blue-Goose/blue-goose-packs/COMMIT/PACK-ID/pack.toml` (substitute both uppercase placeholders). Keep saves and player-specific options outside the managed pack index.
3. On the pack repository's **live** branch, publish a plain text file at the root named `PACK-ID.txt`. Its entire content is the deployed SHA followed by a newline. Switch the pointer only after verifying the server. To roll back, restore the server and publish the matching earlier SHA. The launcher requests a fresh live pointer on every check. It can reuse the last valid manifest in memory for that exact commit. The installer still verifies the client files on each launch. Server-side version checks are needed if the server must reject stale or modified clients.
4. Open the pack page and select **Update and play**. The launcher reads the channel and pinned manifest before each official launch, sets the required Minecraft/loader components before Java selection, and runs the bundled packwiz installer with the client side after Java is ready. An unavailable channel, invalid manifest or installer failure stops the launch. Players can retry after a failed update.

Packwiz downloads and removes files it manages. Its headless installer enables optional files on first install. Personal additions outside its index can remain in an instance. The release pointer represents the operator's deployed revision. Running clients update on their next launch.

## Credits and licensing

Blue Goose Launcher is an independent fork of [Prism Launcher](https://prismlauncher.org/), with no upstream endorsement. Preserve the upstream [license](LICENSE), [notices](COPYING.md) and corresponding source when distributing builds. The bundled [packwiz installer v0.5.14](https://github.com/packwiz/packwiz-installer/releases/tag/v0.5.14) is MIT-licensed; see [its license](launcher/bluegoose/packwiz-LICENSE). Its release JAR has SHA-256 `c9f646908d340d84773948a9a7d98bc1dae250d35e1016dc6e2b8459760b5598`. See [upstream project notes](UPSTREAM.md) for Prism contributors and dependencies.
