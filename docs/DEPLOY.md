# Deploying the project website

The website is a single static HTML file at `docs/index.html`. GitHub Pages
can serve it directly from this folder — no build step, no framework, no
external dependencies.

## One-time setup: enable GitHub Pages

1. Push this repo to GitHub if you haven't already.
2. In the browser, go to the repo on GitHub.
3. Click **Settings** (top of the repo, far right).
4. In the left sidebar, click **Pages**.
5. Under **Build and deployment**:
   - **Source:** Deploy from a branch
   - **Branch:** `main`  (or whatever your default branch is called)
   - **Folder:** `/docs`
6. Click **Save**.
7. Wait ~1 minute. Refresh the Pages settings page — a green box at the top
   will show the live URL, something like
   `https://justinsso.github.io/elec-327-pico-balloon-project/`.
8. Add that URL to the top of `README.md` (replacing the "coming soon"
   placeholder) so graders see it immediately.

## Updating the site

Any push to `main` that changes files under `docs/` will republish the
site within ~30 seconds. There's no manual deploy step.

```bash
# Edit docs/index.html, then:
git add docs/
git commit -m "site: add board photo + WSPR reception screenshot"
git push
```

## Adding images

The site uses placeholder blocks (the diagonal-stripe boxes labeled "PCB
top", "Assembled board photo", etc.) wherever an image will go. To replace
a placeholder with a real image:

1. Drop the image into `docs/img/` (create the folder if it doesn't exist).
   Keep filenames short and lowercase, e.g. `pcb-top.png`,
   `board-assembled.jpg`, `wspr-reception.png`.
2. Open `docs/index.html` and find the matching `<div class="placeholder">`
   block (search for "PCB top", "Assembled board", etc.).
3. Replace the entire `<div class="placeholder">…</div>` block with:

   ```html
   <img src="img/pcb-top.png" alt="Top side of the picoballoon transmitter PCB" />
   ```

   The surrounding `<div class="figure">` and `<div class="figure-caption">`
   should stay — only the placeholder block goes away. The CSS already
   styles `<img>` inside `.figure` correctly.

## Generating the assets you'll need

A short capture checklist for when assembly and bench work are done:

| Asset                        | How                                                                                  |
| ---------------------------- | ------------------------------------------------------------------------------------ |
| **PCB top render**           | KiCad PCB editor → View → 3D Viewer → File → Export Current View                     |
| **PCB bottom render**        | Same; in the 3D Viewer flip the board with the keyboard shortcut, then export       |
| **Assembled board photo**    | Phone camera, top-down on a clean (white) surface, even lighting                     |
| **Schematic PDF**            | KiCad schematic → File → Plot → output format PDF                                    |
| **Block diagram screenshot** | Already inline as SVG in `index.html` — no separate file needed                      |
| **Bench WSPR reception**     | Screenshot of WSJT-X showing your callsign decoded on a local SDR loopback           |
| **WSPRnet reception**        | Screenshot of `https://wsprnet.org/drupal/wsprnet/spotquery` filtered to your call   |
| **Demo video**               | Upload to YouTube unlisted, then embed via `<iframe src="https://www.youtube.com/embed/VIDEOID">` in place of the video placeholder |

## Updating the Results section as you go

The `Results` section in `index.html` uses an unordered list of metrics
with `TBD` pills. To fill in a measurement, find the `<li>` row and replace
the `<span class="value">TBD</span>` with the actual number, e.g.:

```html
<li><span class="metric">Sleep current draw …</span>
    <span class="value" style="background:#dcfce7;color:#166534;">7.2 µA</span></li>
```

(Swapping the inline `style` colors from the warning amber to the green
"good" tones gives a visual signal that this metric has been confirmed.
You can also remove the inline style and rely on the default amber if
you'd prefer consistency.)

## Local preview before pushing

Open `docs/index.html` directly in a browser — double-click the file or
drag it into a Chrome / Firefox window. There's no server required.

If you want a quick local server (so internal links and any future
relative paths behave exactly as they will on GitHub Pages):

```bash
# from the repo root
cd docs
python3 -m http.server 8000
# then visit http://localhost:8000 in your browser
```
