# Blue Goose Launcher

Blue Goose is a desktop launcher for **Minecraft Java Edition** on macOS, Windows and Linux. It pairs a visual modpack library with the account, instance, Java and mod management tools of [Prism Launcher](https://prismlauncher.org/). The interface is native C++ and Qt. You can switch between **Blue Goose home** and **Library** in the same window.

## Who it’s for

- **Players** can keep a favorite pack front and center, choose a different cover for each installation and still use Prism’s full instance editor.
- **Friends and server owners** can share one small file or a [repo link](#follow-a-modpack-repo) that automatically lists new packs. Each entry points to its own update source, so a patch doesn’t require another copy of the launcher.
- **Pack authors** can keep their existing packwiz project and host it on a web server they control. Blue Goose supplies the display name, artwork and links. Packwiz describes the game version, loader, mods and configuration.

**0.2.0 preview guide.** This guide covers the current source. Check [Releases](https://github.com/The-Blue-Goose/blue-goose-launcher/releases) for published builds and changelogs. The 0.1.x entries retain their release notes and source archives. Their installers have been retired. See the [release checklist](docs/0.2.0.md) and [build guide](docs/building.md) for testing and packaging.

<picture>
  <source media="(prefers-color-scheme: light)" srcset="docs/images/welcome-light.webp">
  <img src="docs/images/welcome.webp" alt="A fresh Blue Goose library on macOS with Add packs and Follow repo">
</picture>

## Try the library in two minutes

A fresh profile starts empty. Your existing Prism instances in this launcher’s data folder appear automatically. Switch to **Library** to create a regular instance, install a provider pack or manage accounts and mods. Click **Blue Goose home** to return.

1. Download the raw [preview.json](docs/examples/preview.json) file. Drag it onto Blue Goose home or the Prism instance list. You can also choose **Add packs → Open file…**.
2. Review the entries and click **Add selected**. Importing a collection only adds references. Blue Goose may download artwork, but installing mods takes a separate action. These two previews have no downloads or launch targets.
3. Use the arrows to feature either pack. Click **☆ Star** to put it first every time you return home. Star another to replace it, or click **★ Starred** to clear it. You can also right-click a row.
4. Open **Artwork…**, upload a picture and save. Change the other pack independently.
5. Choose **Export packs…**, check both entries, click **Export…**, name the list and save the JSON. Drop it back in. You should still have two entries and the same personal artwork.

To remove an uninstalled entry, right-click it and choose **Remove from library**. Installed instances stay under Prism’s management. Back up your saves before deleting or updating an instance.

## Install a pack from a provider

1. On **Blue Goose home**, choose **Add packs**. Choose **Modrinth**, **CurseForge**, **FTB**, **ATLauncher** or **Technic** to open that provider in **New Instance**. You can reach the same browser from **Library → Add Instance**, including the extra FTB import options.
2. Pick a project and a version, check the name and location, and click **OK**. Leave **Choose artwork after install** checked to open the picker when installation succeeds. Uncheck it to skip the picker. Either way, the installed instance appears on Home.
3. Choose a background and optional logo, or cancel to keep the defaults. You can change both later under [Artwork](#artwork-and-appearance).

Public builds ship without a shared CurseForge API key. To enable CurseForge, enter your own key in **Settings → Services** and restart the launcher. Modrinth works independently. Provider installs use the normal instance and update tools in **Library**. To share a collection that stays in sync with your server, use a packwiz source below.

The Library footer shows the installed Blue Goose version first and its Prism Launcher base second. **Update** appears only in builds with a configured Blue Goose updater. A new Prism release does not trigger a launcher update alert. Public macOS previews use [Sparkle](docs/building.md) without a GitHub login. If you used a private 0.1.x preview, install the first public DMG manually. Windows and Linux testers can check [Releases](https://github.com/The-Blue-Goose/blue-goose-launcher/releases) manually.

## Share a real pack without writing JSON

1. Publish the complete [packwiz project](#publish-a-packwiz-project). Choose **Add packs** and paste the direct HTTPS address of its `pack.toml` or `live.json`.
2. Set a readable **Name** and a stable **Pack ID**, such as `railway-survival`. You can also supply direct **Background URL** and **Logo URL** links and a **Server** address. Choose **Review → Add selected**. Repeat for any other packs.
3. Choose **Export packs…**, select one or more packs, and save the collection. Send that file to friends or put it on a web server. They can pick just the entries they want. They can also add their own packs and export a different mix.
4. For a single pack with just its update source, right-click it and choose **Copy update link**. To include its artwork, title and server, share the exported file or a link to the hosted collection with the pack ID.

A regular Prism instance needs a published packwiz or channel link when you export it this way. Blue Goose writes a reference to that source. It does not convert a local mods folder, upload files, copy saves or bundle third-party mods. Use Prism’s own instance export tools for an archive.

### What to send

These are fictional addresses. Replace the host and paths with yours. Paste a URL into **Add packs** or drag an HTTPS link into the launcher.

| What your friend should get | Example |
| --- | --- |
| The full list with artwork | `https://packs.example.org/club/collection.json` |
| One entry with its title, artwork and server | `https://packs.example.org/club/collection.json#pack=railway-survival` |
| One packwiz source | `https://packs.example.org/orchard/pack.toml#pack=orchard` |
| One server-controlled channel | `https://packs.example.org/railway-survival/live.json#pack=railway-survival` |

Blue Goose adds the full ID as `#pack=<id>` on exported update links and strips it before requesting the file. A hosted collection link with this suffix must match exactly one entry. A bare manifest or channel carries no artwork. Without a fragment or an explicit ID, the launcher uses the lowercased parent folder when valid, otherwise a deterministic `pack-` ID with 12 hexadecimal digits. Supply an ID explicitly to keep links predictable.

## Follow a modpack repo

A **repo** is a collection at a stable web address. Share the link once. When you add a new pack, followers see it in **My packs** and choose whether to install it. The repo supplies names, artwork and server addresses. Each pack’s own `pack.toml` or `live.json` supplies game updates, including when the repo itself is temporarily offline.

### For players

1. Open **Repos**, paste the link and choose **Follow repo…**. A new library also has a **Follow repo…** shortcut. Check the resolved file address and the update host for each pack.
2. Keep **Follow this repo** checked. Clear the checkboxes for any new packs you want hidden. Confirm with **Follow repo**. No game or mod installation runs during refresh.
3. Open a dimmed **Not installed** row and choose **Install and play**. Review the publisher prompt first. After installation, use **Update and play**, or **Join** if the author specified a server.
4. To check immediately, choose **Repos → Refresh all**. The list also refreshes at startup and hourly while the launcher is open. Open **Repos** to see changes or errors. **Copy link** copies the resolved index URL for a friend.

**Keep a one-time copy instead.** Drag in a local collection or import a hosted one with the follow box cleared. Reimport it to pick up future list changes. Links ending in `#pack=<id>` import just the specified entry. For a subscription, use the full list URL without that suffix.

### For publishers

The same [schema 1 file](#collection-format) works as an export, a snapshot and a repo. To try the flow before hosting any game files, use [preview.json](docs/examples/preview.json). The entries use `"source": null` and are safe to browse without installing anything.

| Where you host it | What you send |
| --- | --- |
| A public GitHub repository with `bluegoose.json` at the root of its default branch | `https://github.com/OWNER/REPO` |
| A file on a specific GitHub branch | `https://raw.githubusercontent.com/OWNER/REPO/main/club/list.json` |
| GitHub Pages or another static HTTPS host | `https://packs.example.org/club/collection.json` |

The GitHub shortcut resolves to `https://raw.githubusercontent.com/OWNER/REPO/HEAD/bluegoose.json`. Use a direct file URL for other locations. A GitHub browser page containing `/blob/`, a private repository requiring sign-in or a link to a folder won’t provide a usable index. Pick a branch or a stable address for a changing repo. A commit-pinned index will stay at that revision.

1. Create the list through **Export packs…** or edit the [example collection](docs/examples/collection.json). Keep its root `id` stable. Each entry needs a distinct pack ID within that repo. When exporting again, reuse the collection name or preserve the original ID in the file.
2. Publish the full packwiz trees and creator artwork first. Put the list at the shared address. Verify that it returns raw JSON when signed out.
3. To publish another pack, append an entry to `packs` and replace the list at the same address. To rename a pack or update its artwork, keep its ID and update link unchanged. Use a new URL when the image bytes change.
4. To ship a patch, update the packwiz project behind the stable manifest URL or move its [release channel](#coordinate-updates-with-a-server). You only need to republish the list if the listing itself changes. For a test, use **Refresh all** on a second profile after the host has finished publishing.

### Hide, uninstall or stop following

| Action | What happens |
| --- | --- |
| **Hide pack** on the detail page or right-click menu | Hides the entry on Blue Goose home. Installed files and the Prism instance remain available. The star and custom artwork survive. |
| **Hidden packs** | Check any entries and choose **Show selected**, or choose **Show all**. This section appears whenever there is a hidden entry, even if the entire library is hidden. |
| **Uninstall…** on a managed pack | After confirmation, moves its instance to the system Trash and keeps the listing. Reinstalling creates a fresh instance. Close the game and its editor first. Regular Prism instances stay under Prism’s own controls. |
| **Repos → Unfollow…** | Stops future list checks and keeps all entries and their individual update links, including hidden entries. |
| **Remove from library** | Removes an uninstalled entry that no followed repo lists. Use Hide for an entry that is still listed. |

**Back up your worlds before uninstalling.** The entire instance goes to Trash, including saves, screenshots, settings and additional mods. Reinstallation does not restore those files. If the system cannot move the instance to Trash, Blue Goose stops. Use **Hide pack** if you only want it off your home screen.

### What happens when a repo changes

- Matching uses the full pack ID and update source, including its type. The same pair appears once. When two repos share it, the first repo followed supplies its display information. Preview-only entries match by ID alone.
- A rename, artwork revision or changed server address updates the listing. Your personal artwork choices, star and hidden state stay local. Hidden entries stay out of **Export packs…** until restored.
- If an entry disappears, its saved reference stays in the library. A different update URL or source type creates a separate entry. An existing installation never silently changes its download source. A retained link still depends on its publisher keeping that address live.
- A failed request, malformed file, duplicate pack ID, unexpected root ID or invalid update link leaves the last good list intact. **Repos !** flags a failed check. Inspect the address, fix the index and refresh again. If a publisher intentionally changed the collection ID, verify the change before unfollowing and following again.
- A profile can follow up to 16 repo URLs. Two repo checks can run at once. The combined saved library supports 1,024 entries and 12 MiB, separate from ordinary Prism instances. Each published file is limited to 256 entries and 1 MiB.

## Artwork and appearance

Open **Artwork…** on Home or right-click a pack or banner and choose **Edit artwork…**. You can mix a publisher logo with your own screenshot, or use just a background.

- **Project images** shows up to 256 distinct usable images in provider order. Blue Goose reads Modrinth galleries, CurseForge screenshots and FTB splash, banner and screenshot art when a project is linked and its API is available. For new Technic installs, it saves the background and logo links returned while browsing. ATLauncher and packs without gallery data can use local files and screenshots.
- **My screenshots** appears for installed instances. Take a screenshot in Minecraft, then open or reopen the picker. It lists supported files directly inside that instance’s game `screenshots` folder, newest first. Thumbnails load as you scroll. The images stay on your computer.
- **Save** keeps a resized copy of a selected screenshot for this pack. Moving or deleting the original later leaves your artwork in place. New screenshots never replace a chosen background automatically.

| Action | Result |
| --- | --- |
| Click an image in either tab | Choose the background. Click another to switch or the same one again to clear it. |
| Right-click an image | Choose the logo independently. Right-click it again to clear it. |
| Use the buttons below the previews | Apply the current image, upload a file, remove a layer or reset that layer to its default. |
| Save | Keep the choices for this entry. Cancel discards changes. |

The creator’s background takes priority, followed by the first gallery image. The logo starts empty unless the creator supplied one. Missing artwork falls back to a blue panel and a text title. A transparent PNG works well as a logo. For backgrounds, use a wide landscape with the main subject toward the right.

Each instance has its own artwork. Prism keeps its existing icon and icon picker. Local uploads, removals, the star and personal gallery choices stay on that machine. Export includes only the creator’s links and project metadata. Accepted image types are PNG, JPEG, WebP and BMP, up to 12 MiB, 32 million pixels and 16,384 pixels on either edge. Use new filenames for revised hosted artwork because images are cached by URL.

In **Settings → Appearance**, **Blue Goose (System)** follows the system colors. **Material (Automatic)** adjusts icon contrast. For a fixed appearance, choose **Blue Goose Light**, **Blue Goose Dark** or a Prism theme. This fork also includes a macOS fix for missing list checkboxes.

The goose toolbar button toggles the Library mascot. **Goose Pack** includes the goose and the MultiMC Background Cat. To add your own pack, use **Open Folder**, place a pack with a `goosepack.json` or Prism-compatible `catpack.json` manifest inside, then choose **Reload All**.

## Collection format

Use UTF-8 JSON in a `.json` or `.bluegoose` file. Reserve the filename `live.json` on a server for a release channel. A single pack uses the same format with one entry. Download the [editable example](docs/examples/collection.json) or start with the [offline preview](docs/examples/preview.json).

```json
{
  "schema": 1,
  "id": "weekend-club",
  "name": "Weekend Club",
  "packs": [
    {
      "id": "orchard",
      "name": "Orchard",
      "source": { "manifest": "https://packs.example.org/orchard/pack.toml#pack=orchard" }
    },
    {
      "id": "railway-survival",
      "name": "Railway Survival",
      "source": { "channel": "https://packs.example.org/railway-survival/live.json#pack=railway-survival" },
      "background": "https://packs.example.org/railway-survival/art/station.webp",
      "logo": "https://packs.example.org/railway-survival/art/title.png",
      "server": "play.example.org:25565"
    }
  ]
}
```

| Field | Rules |
| --- | --- |
| Root `schema`, `id`, `name`, `packs` | All required. Use integer `1`, a collection ID, a name and an array of 1–256 objects. The collection file can be up to 1 MiB. |
| Collection and pack `id` | 1–64 lowercase ASCII letters, digits or hyphens, starting with a letter or digit. Followed repos require unique pack IDs. Single-entry links must identify exactly one pack. |
| Collection and pack `name` | Required, nonblank plain text up to 120 characters. |
| Pack `source` | Required. Use exactly one `manifest` pointing to `pack.toml`, one `channel` pointing to `live.json`, or `null` for a preview. If present, the link fragment must match the entry ID. |
| `description` | Optional plain text on the detail page, up to 600 characters. |
| `background`, `logo` | Optional direct HTTPS image URLs, independent of each other. |
| `server` | Optional hostname with an optional port from 1 to 65535. Omit protocols, paths and IPv6 literals. |
| `provider`, `project` | Optional pair for artwork. Use `"provider": "modrinth"` with a project ID or slug. For `"provider": "curseforge"` or `"provider": "ftb"`, supply the numeric project ID **as a string**. The packwiz source still controls updates. |

Unknown collection or pack fields, malformed entries and duplicate ID/source pairs invalidate the file before saving. Keep passwords, tokens and private addresses out of collections. Anyone who receives the file can read all included links.

## Publish a packwiz project

Blue Goose uses the existing [packwiz format](https://packwiz.infra.link/reference/pack-format/pack-toml/) and [installer](https://packwiz.infra.link/tutorials/installing/packwiz-installer/). Keep Minecraft and loader versions, mod sources, hashes, configs and client/server sides in packwiz. The launcher reads a nonempty `minecraft` string and at most one of `fabric`, `quilt`, `forge` or `neoforge` under `[versions]`. Other version fields are rejected.

1. Create a packwiz project or use an existing one. Add your own files and permitted dependencies, then run `packwiz refresh` from the pack directory. Check the generated index. Exclude worlds, user data and secrets.
2. Publish the whole tree with its relative paths intact. A typical directory contains `pack.toml`, `index.toml`, `mods/` and `config/`. Host optional artwork alongside the project and point to it from the collection. Avoid putting launcher-only artwork in the game file index.
3. Check the public URLs in a signed-out browser. A GitHub Pages site, raw GitHub URL such as `https://raw.githubusercontent.com/OWNER/REPO/BRANCH/orchard/pack.toml`, or a static HTTPS server can work. Use a commit in place of the branch to pin a release. A direct manifest on a fixed commit stays on that commit.
4. Test a clean client before sharing. For a simple rolling release, keep the manifest URL stable and publish matching updated files and hashes. For controlled multiplayer releases, use the channel below.

Blue Goose expects direct HTTPS files on a public DNS hostname, with an HTTP 200 response. Its collection, channel, manifest and artwork requests reject redirects, IP literals, embedded credentials, query strings and unrelated fragments. A GitHub file viewer, Dropbox preview page or share link that depends on redirects or query parameters will fail. A local collection can point at remote content. Local `pack.toml` files and relative artwork paths are unsupported. The Java installer handles the pack’s downstream downloads separately.

### Coordinate updates with a server

Use a stable `live.json` URL for each pack. The channel points at a versioned manifest on the same HTTPS host and port. An example with a **placeholder digest** follows.

```json
{
  "id": "railway-survival",
  "revision": "r17",
  "manifest": "https://packs.example.org/railway-survival/r17/pack.toml",
  "sha256": "0000000000000000000000000000000000000000000000000000000000000000"
}
```

1. Publish an immutable release directory. Compute the lowercase SHA-256 of the exact served `pack.toml` bytes with `shasum -a 256 pack.toml` on macOS, `sha256sum pack.toml` on Linux or `(Get-FileHash pack.toml -Algorithm SHA256).Hash.ToLowerInvariant()` in PowerShell.
2. Test a new client and a staging server against that release using the correct packwiz side. Back up the live world, deploy the server and verify it with authentication enabled.
3. Replace `live.json` last. Its required fields are a nonblank `revision` of up to 80 characters, the direct `manifest` URL and the 64-character lowercase `sha256`. The optional `id` must match the pack. Maximum sizes are 64 KiB for the channel and 1 MiB for the manifest.
4. Open the pack and use **Check again**. **Install and play**, **Update and play** and **Join** use the normal account flow. Join passes the configured server address to Minecraft. The launcher reads the publisher’s channel, so the operator is responsible for keeping it aligned with the running server.

On first install, Blue Goose asks you to trust the publisher and creates a Prism instance in **Blue Goose**. At launch it checks the source, synchronizes Minecraft and loader components, runs the bundled packwiz installer for the client and checks the manifest again. A fetch failure, digest mismatch, installer error or changed release interrupts the launch. **Manage mods** opens the Prism editor after the instance exists.

**Use trusted sources and keep backups.** Mods execute code. The installer can replace or remove managed files. The post-install check can stop Minecraft from starting, but cannot undo files already changed. The launcher does not patch the server, verify its live state or automatically restore a world. For rollback, restore a compatible backup and direct the channel to a tested prior release.

## Troubleshooting and development

- **No gallery** — Check the project ID, provider availability and build credentials. You can always choose a local image. Other Prism providers retain their normal import paths.
- **Library will not open** — Back up the launcher data folder. The private `bluegoose-library.json` stores entries, followed addresses and hidden choices. A local profile may contain extra fields that are invalid in a shared collection. Restore a known-good backup if the file is damaged. The star lives in `bluegoose-home.ini` and personal choices in `pack-art/`. Keep these local. Use **Export packs…** to share.
- **Sign-in** — Authenticated play requires a Microsoft account with access to Minecraft Java Edition. The last live browser redirect succeeded, but Minecraft Services returned HTTP 403 during token exchange. End-to-end sign-in, multiplayer and live provider downloads still require verification.
- **Contributing** — Start with [building and provider configuration](docs/building.md), [0.2.0 work and release checks](docs/0.2.0.md), the [collection reader](launcher/bluegoose/Collection.cpp) and [tests](tests/BlueGooseRelease_test.cpp).

## Credits and licensing

Blue Goose Launcher is an independent fork of [Prism Launcher](https://prismlauncher.org/), with no upstream endorsement. Preserve the upstream [license](LICENSE), [notices](COPYING.md) and corresponding source when distributing builds. The bundled [packwiz installer v0.5.14](https://github.com/packwiz/packwiz-installer/releases/tag/v0.5.14) is MIT-licensed. See [its license](launcher/bluegoose/packwiz-LICENSE). Its release JAR has SHA-256 `c9f646908d340d84773948a9a7d98bc1dae250d35e1016dc6e2b8459760b5598`. See [upstream project notes](UPSTREAM.md) for Prism contributors and dependencies.
