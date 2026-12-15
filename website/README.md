# Blue Goose website

A self-hosted overview of the private launcher preview. The public page includes a pack gallery, a screenshot of the native launcher, the proposed 0.2.0 workflow, sign-in status and a sample collection. The sample contains no mods, installers or credentials.

## Preview and host

- Open [dist/index.html](dist/index.html) directly, or run `node server.mjs` with Node.js 20+ from this directory. Visit <http://127.0.0.1:4177/>. No packages, API keys, analytics or external font services are needed.
- For static hosting, publish **only the contents of dist/**. Keep the relative asset paths intact. The HTML works at a domain root or in a subdirectory.
- For Node hosting, run the server behind an HTTPS reverse proxy. Set `PORT` and, only if needed, `HOST`. It listens on loopback by default. It serves GET and HEAD. The read-only `/api/launcher` endpoint returns the same build metadata as `/launcher.json`. Static hosts can use the JSON file directly.
- Check the hosted URL in a signed-out browser before submitting it. The homepage, `#signin`, `#roadmap` and sample ZIP should be accessible without GitHub. The repository and release links require an invitation. Keep those private until a separate public repository is ready.

## Maintaining the page

1. After a release, update the preview labels, test results and release link in `dist/index.html`. Update `dist/launcher.json` to match the actual release assets. Use public URL paths only. Never include signed URLs, credentials or launcher account data.
2. Keep the four gallery buttons, `dist/blue-goose.example.json` and matching WebP covers and transparent logos in `dist/assets/` in sync. The four entries intentionally have null sources. Keep them illustrative until import and distribution are ready. Use artwork you have permission to publish.
3. After a sample edit, run `python3 check.py --rebuild-sample` to package the JSON and its eight images. Run `python3 check.py` to check the archive and release references without modifying files. Python is only needed for maintenance.
4. Check desktop and narrow mobile views. Switch packs by clicking each thumbnail and using the arrows and keyboard. Verify FAQ disclosures, the screenshot link, sample download and private GitHub destinations. Keep the public roadmap in line with [the proposal](../docs/0.2.0.md) and the launcher README.

DM Sans is bundled under the [SIL Open Font License](dist/assets/dm-sans-license.txt). The title and footer are local SVG artwork. Nothing in the site logs players in or installs a pack.
