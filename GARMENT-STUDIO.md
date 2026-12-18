# Custom clothing (Garment Studio 0.40.1)

**F5 → Clothes → Custom clothing** imports your own garment, fits it to Lucia or Jason, lets you adjust and recolour it with a private preview, saves it by name and puts it on — all inside F5. Inspired by [Vice City Studio](https://github.com/DVS-code/Vice-City-Studio) by DVS-code ([notice](https://github.com/Modmee/modmee-character-editor/blob/v0.40.1/NOTICE-vicecitystudio.md)).

Fitting and saving have been tested offline. Live wear and rendering are unverified.

## Use it

1. Play as Lucia or Jason in free roam. Open **F5 → Clothes → Custom clothing**. Fitting, preview and saving work in any clothing mode. **Wearing** needs **Clothing fit: Layered**, the chip row at the top of the Clothes page, because Modmee adds an import as a layer. With Classic or Solo the studio says so and offers **Use Layered fit**. That button does the same as the chip and saves `layered_clothing=1` in `modmee.ini`.
2. **Import a garment file.** Browse Downloads, Documents, Desktop or a drive and choose a `.glb`, `.gltf`, `.vrm`, `.obj` or `.fbx`. The file is read where it is and never copied or changed. A self-contained GLB works best. A glTF or OBJ may use plainly named files in the same folder. An FBX needs a local Blender, which Modmee runs hidden.
3. **Meshes and type.** Tick the meshes that belong to the garment. Meshes that look like a body or mannequin start unticked. Choose the type (Top, Dress, Bottoms, Shoes, Hat, Glasses, Bag, Vest), the lead it is fitted to and up to eight fabric colours. Then **Fit to Lucia** or **Fit to Jason**.
4. **Adjust.** The preview shows the fitted garment in its colours on a grey body. Turn the preview, then change Size, Width, Depth, Length, Left/right, Up/down, Back/front, Turn, Tilt and Lean. The preview follows at once and the exact fit follows when the slider rests. **Undo** steps back, **Reset fit** returns to the automatic fit.
5. **Fabric colours.** Each region lists its share of the garment. Select a region to recolour it with the wheel or RGB sliders. **Use the file's colour** reverts it.
6. **Save as "…"** stores it under **Saved for Lucia** or **Saved for Jason**.
7. **Wear.** Choose the saved garment, then **Wear** and close F5. Only the lead it was fitted to can wear it. **Take off**, **Edit the fit**, **Delete** and **Put back the last deleted** are on the same row.

The converter runs hidden, below normal priority. Every step shows progress and can be cancelled. You can keep playing. Closing F5 does not stop it: its result is waiting when F5 opens again. If **Wear** has to build the kit first, the garment is queued once you open F5 after the build, so wait for **Kit ready** before closing F5. When F5 opens on the other lead, that lead's unsaved fit is closed and its fit, save or kit build is cancelled. Setting up the game files is not cancelled.

## Game files (one time)

Wearing an import needs three of the game's own garment files, called the carrier, and preferably the lead's body. Modmee ships no game data and cannot open the game's archives itself.

**Automatic with an existing AutoFit converter.** When `modmee.ini` has `import_conv=` pointing to an AutoFit converter (its `conv.exe` or its folder), opening Custom clothing looks in `fitsrc` beside it, or one folder up, and in its `bodysrc-fr1`. It checks the files and copies them into Modmee's own cache once, with progress and Cancel. The ini, the converter and its folder are only read. Nothing is asked of you.

Otherwise **Custom clothing → Game files** finds them in any of these places:

- **Look again** uses Modmee's cache, the AutoFit data beside `import_conv`, or an AutoFit folder at `plugins\modmee_conv\fitsrc`. All are read only.
- **Use a folder of decoded files** accepts a folder such as the character importer's rig folder.
- **Read them with my vicerpf.exe** runs your own `vicerpf.exe` hidden against the running game's `packs.rpf` and takes about a minute.

The carrier and Lucia's body are checked against the SHA-256 values the character importer already pins. Copies go to `plugins\modmee_garments\reference`. Without game files you can still fit, preview, recolour and save. The fit then uses Modmee's approximate body, which the preview indicates, and the kit is built when you first choose **Wear** after setup.

**Manual prerequisite.** On a machine with no AutoFit data and no rig folder you need your own `vicerpf.exe` once. No other setup is needed. Python, pip, a command line and a restart are not required.

## Settings and existing installs

Custom clothing adds no setting. With an existing `modmee.ini`:

| Key | 0.40.1 |
| --- | --- |
| `enabled=0` | The look switch: Lucia keeps her own look. Custom clothing does not use it. |
| `layered_clothing=0` | Classic. Custom clothing fits and saves. **Wear** asks for Layered, see step 1. `1` is Layered, `2` is Solo. |
| `additem=1` | The additem path is always on in this build. |
| `import_swap=1` | It has no effect. |
| `import_conv=…` | Custom clothing only reads it to find AutoFit's `fitsrc`. The existing AutoFit import still needs its own `plugins\modmee_conv` setup. |

The studio never writes `modmee.ini` on its own. The only write is **Use Layered fit**, at your request, through the editor's own setting.

## What happens to your garment

- **Reading.** Meshes, materials, base colours, textures (PNG including indexed and interlaced, baseline JPEG), skins and bones are read. Progressive JPEG, Draco or meshopt compression, sparse accessors and web addresses are refused with a reason. When a texture cannot be read, its material colour is used and F5 says so. Files are limited to 192 MiB and two million vertices, and textures to 16 megapixels.
- **Fitting.** With recognised bones (Mixamo, VRM, Unreal, Blender, Character Creator or game names) each part follows its bone onto the body's joints, in any pose. Without them the garment is placed by its type and size. Common units (m, cm, inches, mm) are detected. Long sleeves held straight out are lowered onto the arms. Points inside or within 3.5 mm of the body are pushed out, with the push spread over the garment. Hats and glasses move as one piece.
- **Colours.** Each triangle takes the colour its texture shows at seven points. Triangles where the texture changes are split. The colours are gathered into at most eight regions, as the eye tells them apart. The game paints each region one colour: prints, logos and fine detail do not transfer.
- **Binding.** Each point follows the joints of the nearest body points of the same limb, smoothed over the garment. Hats and glasses follow the head joint only.
- **Kit.** The fitted garment is written into the carrier's layout at all three detail levels, with at most 40,000 triangles. The kit includes a 72-joint table, weights summing to 255, region marks and grown bounds, and every file is read back before it is accepted. Kit names are `modmee_imp_gs<8 hex>_<m|f>`.
- **Wearing.** The kit is added through Modmee's existing additem path as a **new** wardrobe piece copied from a donor of the same kind and body. It is bound to a spare cutscene slot and put on the played lead after F5 closes. The lead, load and player are checked again first. The donor, anyone else wearing it and the game's files are not changed. Region colours are requested on the worn piece with Garment RGB's per-piece route.

## Files

Everything new lives in `plugins\modmee_garments`: `library\lucia|jason\<name>` (saved garments), `reference` (game files you set up), `live` (copies bound while the game runs), `jobs` (scratch, cleaned when Custom clothing next opens) and `trash` (deleted garments, restorable). The converter is `plugins\modmee_core\modmee_garment.exe`, beside a list of spare host slots, `additem-hosts.txt`. To remove the feature's data, close the game and delete `modmee_garments`.

**Install the complete Universal package**, all from the same build: `plugins\modmee.asi`, `plugins\modmee_core\modmee_core.dll` (it holds Custom clothing), `plugins\modmee_core\modmee_garment.exe` and `plugins\modmee_core\additem-hosts.txt`. `character.bin` and the shipped data files come with the same package. Without `modmee_garment.exe` the studio opens but says the converter is missing.

## Limits and live checks still needed

- **Not tested in the game.** Every check so far is offline: synthetic fixtures, the real F5 rows on a Windows panel and a replay of the F5 pages with the real converter.
- **Region colours in the game are a guess.** The kit marks regions as Vice City Studio does for garments that tell their materials by vertex. Whether the carrier's shader reads those marks, and whether Garment RGB's request reaches an imported piece, is unverified. If not, the piece shows the carrier's fabric and one colour. The F5 preview always shows the regions.
- The carrier's own textures (folds, seams) still shade the garment, sampled from one plain patch. Normal and roughness maps are not imported.
- The garment follows the body but does not simulate cloth. Fits can clip in motion. Very loose or long garments, capes and skirts work best with bones.
- Wearing requires Layered fit, free roam and an available host slot. Only one garment per wardrobe place can be worn. A piece added in one session must be worn again (from Custom clothing or My imports) after the game restarts.
- File paths with characters outside the system code page are passed as UTF-8 to the converter and the additem path. Other paths have not been tested on Windows.

## Offline checks

See [REBUILD.md](REBUILD.md#garment-studio) for the exact commands, the Windows panel mode and the package checks.
