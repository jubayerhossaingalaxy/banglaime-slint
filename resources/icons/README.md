# Icon provenance

## Suborno logo

`suborno.svg` is the master artwork (owner-supplied
`gemini-svg.svg`, 2026-12-28): a light (`#F4F5F6`) rounded square,
a thin red/green outer ring, a white ring, a circle split
vertically into a red (`#E51A22`) left half and a green
(`#006A4E`) right half, with a big white dental স (U+09B8)
centred on top. This is the only logo, everywhere: desktop icon,
exe/installer icon, tray, Top Bar, Settings, About, Welcome,
menu, uninstall, `.sbd` association and the per-layout
language-bar icons all use this same artwork.

`suborno.ico` is generated from it at build time by
`scripts/windows/generate_suborno_icon.ps1` (see
`cmake/SubornoIcon.cmake`). The script embeds base64 PNG renders
at 256/128/64/48/32/24/20/16 px and assembles the ICO; the same
renders are kept next to the SVG as `suborno-<size>.png` source
files. The in-app `DrawSubornoLogo` and the custom installer's
`drawLogo` draw the identical 512-unit geometry natively.

### Regenerating the renders

The PNGs were rendered with Python + Pillow from the SVG geometry
(supersampled 8x, then Lanczos-downscaled): rounded tile, outer
ring, white ring, split circle, then the স glyph from Noto Sans
Bengali Black at 230/512 of the tile, centred. After
re-rendering, replace the `$png<size>` base64 blocks in
`scripts/windows/generate_suborno_icon.ps1` (100 characters per
line, CRLF) and the `suborno-<size>.png` files, and verify each
decoded PNG's dimensions match its variable name.

| File | What it is | Origin | License |
|---|---|---|---|
| `suborno.svg`, `suborno-<size>.png` | Owner logo described above (light rounded square, red/green split circle, white স) | Owner-supplied artwork (`gemini-svg.svg`, 2026-12-28); স rendered from Noto Sans Bengali Black | `GPL-3.0-or-later`; glyph under SIL OFL 1.1 |
| `avro.ico`, `borno.ico`, `jatiyo.ico`, `khipro.ico`, `probhat.ico` | Per-layout language-bar icons — the same owner logo as `suborno.ico` (owner 2026-12-28: only this logo everywhere) | Generated from `suborno.svg` renders | `GPL-3.0-or-later`; glyph under SIL OFL 1.1 |

The former BornoTSF-derived per-layout icons (blue shield) are no
longer used or shipped: every icon surface now uses the owner
logo above.

## SVG icon set (2026-12-26)

`suborno.svg` is the primary app icon (512x512 owner logo:
#F4F5F6 rounded square, white ring, #E51A22/#006A4E split circle,
big white স), identical to the in-app DrawSubornoLogo on every
surface (owner 2026-12-28). Build-time PNG
renders `suborno-{16,20,24,32,48,64,128,256}.png` feed
`scripts/windows/generate_suborno_icon.ps1`, which packs the single
ICO used by EXE, shortcuts, tray, installer and uninstall. No
runtime SVG/WebView dependency.

`svg/` holds the 35 named Figma vector icons (settings, OSK, bug
report, contact, accessibility, privacy, update, uninstall,
export/import/reset, layout badges, wordmark, monochrome, ...).
They are native-geometry/resource sources: screens draw them with
Direct2D geometry or build-time renders, never as a whole-screen
image and never through a runtime SVG library. The 14 unnamed
source icons (svg_1..svg_14) are not copied until their real
names are proven from the Figma sheet/code; see the mapping audit.
