# Blue Goose Launcher

Blue Goose is a desktop launcher for **Minecraft Java Edition** on macOS, Windows and Linux. It pairs a visual modpack library with the account, instance, Java and mod management tools of [Prism Launcher](https://prismlauncher.org/). The interface is native C++ and Qt. You can switch between **Blue Goose home** and **Prism library** in the same window.

## Who it’s for

- **Players** can keep a favorite pack front and center, choose a different cover for each installation and still use Prism’s full instance editor.
- **Friends and server owners** can share one small file containing the packs they play together. Each entry points to its own update source, so a patch doesn’t require another copy of the launcher.
- **Pack authors** can keep their existing packwiz project and host it on a web server they control. Blue Goose supplies the display name, artwork and links. Packwiz describes the game version, loader, mods and configuration.

**0.2.0 is in development.** This guide covers the current source. Older [preview downloads](https://github.com/The-Blue-Goose/blue-goose-launcher/releases) have a different library. See the [release checklist](docs/0.2.0.md) and [build guide](docs/building.md) for testing and packaging.

![A new Blue Goose library on macOS with Add packs, Prism library, Accounts and Settings](docs/images/welcome.webp)

## Try the library in two minutes

A fresh profile starts empty. Your existing Prism instances in this launcher’s data folder appear automatically. Switch to **Prism library** to create a regular instance, install a provider pack or manage accounts and mods. Click **Blue Goose home** to return.

1. Download the raw [preview.json](docs/examples/preview.json) file. Drag it onto Blue Goose home or the Prism instance list. You can also choose **Add packs → Open file…**.
2. Review the entries and click **Add selected**. Importing a collection only adds references. Blue Goose may download artwork, but installing mods takes a separate action. These two previews have no downloads or launch targets.
3. Use the arrows to feature either pack. Click **☆ Star** to put it first every time you return home. Star another to replace it, or click **★ Starred** to clear it. You can also right-click a row.
4. Open **Artwork…**, upload a picture and save. Change the other pack independently.
5. Choose **Export packs…**, check both entries, click **Export…**, name the list and save the JSON. Drop it back in. You should still have two entries and the same personal artwork.

To remove an uninstalled entry, right-click it and choose **Remove from library**. Installed instances stay under Prism’s management. Back up your saves before deleting or updating an instance.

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

**Collection membership is a snapshot.** Import the file or link again to pick up title, server, artwork or list changes. Review marks existing and changed entries. The same ID and update source refresh the same entry, even across lists. Changing the source URL or type creates a separate entry. Preview entries match by ID alone. Omitting a pack from a later list leaves the player’s copy in place. Updates to the actual pack are checked at launch independently of the list.

## Artwork and appearance

New Modrinth and CurseForge instances open the artwork picker after creation. Open it again with **Artwork…** or right-click a row or banner and choose **Edit artwork…**. Blue Goose reads up to 256 usable images in the order the provider API returns them. This requires a linked project and access to its API.

| Action | Result |
| --- | --- |
| Click a gallery image | Choose the background. Click another to switch or the same one again to clear it. |
| Right-click an image | Choose the logo independently. Right-click it again to clear it. |
| Use the buttons below the previews | Apply the current image, upload a file, remove a layer or reset that layer to its default. |
| Save | Keep the choices for this entry. Cancel discards changes. |

The creator’s background takes priority, followed by the first gallery image. The logo starts empty unless the creator supplied one. Missing artwork falls back to a blue panel and a text title. A transparent PNG works well as a logo. For backgrounds, use a wide landscape with the main subject toward the right.

Each instance has its own artwork. Prism keeps its existing icon and icon picker. Local uploads, removals, the star and personal gallery choices stay on that machine. Export includes only the creator’s links and project metadata. Accepted image types are PNG, JPEG, WebP and BMP, up to 12 MiB, 32 million pixels and 16,384 pixels on either edge. Use new filenames for revised hosted artwork because images are cached by URL.

In **Settings → Appearance**, **Blue Goose (System)** follows the system colors. **Material (Automatic)** adjusts icon contrast. For a fixed appearance, choose **Blue Goose Light**, **Blue Goose Dark** or a Prism theme. This fork also includes a macOS fix for missing list checkboxes.

The goose toolbar button toggles the Prism library mascot. **Goose Pack** includes the goose and the MultiMC Background Cat. To add your own pack, use **Open Folder**, place a pack with a `goosepack.json` or Prism-compatible `catpack.json` manifest inside, then choose **Reload All**.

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
| Root `schema`, `id`, `name`, `packs` | All required. Use integer `1`, a collection ID, a name and an array of 1–256 objects. The collection and saved library each have a 1 MiB limit. |
| Collection and pack `id` | 1–64 lowercase ASCII letters, digits or hyphens, starting with a letter or digit. Use distinct pack IDs for shareable single-entry links. |
| Collection and pack `name` | Required, nonblank plain text up to 120 characters. |
| Pack `source` | Required. Use exactly one `manifest` pointing to `pack.toml`, one `channel` pointing to `live.json`, or `null` for a preview. If present, the link fragment must match the entry ID. |
| `description` | Optional plain text on the detail page, up to 600 characters. |
| `background`, `logo` | Optional direct HTTPS image URLs, independent of each other. |
| `server` | Optional hostname with an optional port from 1 to 65535. Omit protocols, paths and IPv6 literals. |
| `provider`, `project` | Optional pair for artwork. Use `"provider": "modrinth"` with a project ID or slug, or `"provider": "curseforge"` with a numeric project ID **as a string**. The packwiz source still controls updates. |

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
4. Open the pack and use **Check again**. **Update and play** and **Join** use the normal account flow. Join passes the configured server address to Minecraft. The launcher reads the publisher’s channel, so the operator is responsible for keeping it aligned with the running server.

On first install, Blue Goose asks you to trust the publisher and creates a Prism instance in **Blue Goose**. At launch it checks the source, synchronizes Minecraft and loader components, runs the bundled packwiz installer for the client and checks the manifest again. A fetch failure, digest mismatch, installer error or changed release interrupts the launch. **Manage mods** opens the Prism editor after the instance exists.

**Use trusted sources and keep backups.** Mods execute code. The installer can replace or remove managed files. The post-install check can stop Minecraft from starting, but cannot undo files already changed. The launcher does not patch the server, verify its live state or automatically restore a world. For rollback, restore a compatible backup and direct the channel to a tested prior release.

## Troubleshooting and development

- **No gallery** — Check the project ID, provider availability and build credentials. You can always choose a local image. Other Prism providers retain their normal import paths.
- **Library will not open** — Back up the launcher data folder. Inspect `bluegoose-library.json` against the format above. The star lives in `bluegoose-home.ini` and personal choices in `pack-art/`. Keep these local. Use **Export packs…** to share.
- **Sign-in** — Authenticated play requires a Microsoft account with access to Minecraft Java Edition. The last live browser redirect succeeded, but Minecraft Services returned HTTP 403 during token exchange. End-to-end sign-in, multiplayer and live provider downloads still require verification.
- **Contributing** — Start with [building and provider configuration](docs/building.md), [0.2.0 work and release checks](docs/0.2.0.md), the [collection reader](launcher/bluegoose/Collection.cpp) and [tests](tests/BlueGooseRelease_test.cpp).

## Credits and licensing

Blue Goose Launcher is an independent fork of [Prism Launcher](https://prismlauncher.org/), with no upstream endorsement. Preserve the upstream [license](LICENSE), [notices](COPYING.md) and corresponding source when distributing builds. The bundled [packwiz installer v0.5.14](https://github.com/packwiz/packwiz-installer/releases/tag/v0.5.14) is MIT-licensed. See [its license](launcher/bluegoose/packwiz-LICENSE). Its release JAR has SHA-256 `c9f646908d340d84773948a9a7d98bc1dae250d35e1016dc6e2b8459760b5598`. See [upstream project notes](UPSTREAM.md) for Prism contributors and dependencies.
