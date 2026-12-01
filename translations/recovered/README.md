# Recovered changes (2026-12-01)

The work done after the v0.4 commit (28 Nov to 1 Dec) lived in a build workspace that was lost.
The installed game files still had every fix, so the changes were pulled back out of them
and stored here. The build scripts apply these files automatically (set `NO_RECOVERED=1` to build without them).

Checked when recovered: v0.4 sources + these files rebuild the installed 1.0.4 and 1.0.1.1 files exactly
(WMM.DAT byte-identical, WP10_EN.bin identical record by record, code.bin same entries, WCM.DAT byte-identical).

| File | What it holds | Applied by |
|---|---|---|
| `wmm_recovered_104.json` / `_1011.json` | final dialogue messages that changed since v0.4, keyed `bank:msg` (PC index for that version), text as latin-1 | `tools/wmmapply_pc.py` (replaces the message at the end) |
| `en_recovered_104.json` / `_1011.json` | menu-text records that changed (`set`: type, address, data) and records removed (`drop`) | `tools/pcpatch.py` |
| `code_recovered_104.json` | code strings in `WP10_EN_code.bin` that changed / were removed | `tools/codebin.py` |
| `wcm_recovered_104.json` / `_1011.json` | Legends line breaks (7,574 spaces turned into newlines) | `tools/wcmwrap_pc.py` |
| `textures/` | the pictures inside the new texture packs 0xe7a1000a-c as PNG (+ the edited sprite list in 0xe7a10009 as .bin), see `manifest.json` | edit a PNG and rebuild it with a `uipatchN_pc.py` copy (template: `tools/uipatch6_pc.py`, using the PNG here as the `_orig`) |

`translations/pc/wmm_tbl.json` and `translations/v104/wmm_tbl.json` were refreshed to the installed WMM.DAT layout.

The exact installed files are also in `prebuilt/current/` (both versions, plus the shared texture packs).

## What was lost (outputs kept, code gone)
These scripts/tool changes are gone; their results are in the files above, but new text will not get them
until they are written again:
- `pcpatch.py`: short code relocs (`short_cr`), skipping code relocs for addresses in `extra_rva104`, legend title table, bubble padding switch (`BUBBLEPAD`), keeping ◎○△× in track-condition strings.
- `wmmapply_pc.py`: orphan-word balancing (`_balance`) and Koei Sports article flow (`_b8flow`).
- New entries added to `extra_rva104.json`, `pc/extra_rva.json`, `v104/extra_tr.json` and the trait seg_over file (their effect is in the recovered files).
- Texture art scripts (`make2.py`, `uipatch7-9_pc.py`, sprite finding helpers).
- The Switch original `WMM.DAT` needed as `translations/WMM.DAT` by `wmmapply_pc.py` is not on the PC any more - re-dump it from the Switch base game before rebuilding dialogue.

The add-on source in `addon/` was not affected (it rebuilds the installed DLLs exactly). The 1.0.4 word-wrap loader source is now in `addon/wordwrap/`.
