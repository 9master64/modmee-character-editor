# Check the editor offline

Run these checks from the project root with Python 3 and a C++20 compiler. The Linux tests use Clang and its AddressSanitizer and UndefinedBehaviorSanitizer runtimes.

```sh
python3 tools/check_editor.py
python3 tools/check_editor.py wheel palettes
```

The first command runs eleven checks covering wheel changes, wardrobe recovery, sleep outfits, garment and mask previews, Surprise me over a chosen piece, hair colour, NPC isolation, pose freeze, clothing presets and GLB colour exchange. It exits with a failure if any check fails. Use `-j 1` to run them sequentially.

The wheel replay checks equipped pieces, variants and character identity for both protagonists with male and female looks. It covers immediate and delayed outfit changes, missed callbacks and conditions that should leave the request to the game. The tests simulate the game's responses. Check actual animation, clipping and timing in the game before shipping.

# Edit imported materials

Use Python 3.10 or newer. Textured models need NumPy and Pillow. Start with a GLB 2.0 file containing embedded resources and explicit materials. List the material indices and their initial colour factors with this command.

```sh
python tools/material_colours.py outfit.glb
```

For F5, build and run the editor from this branch. Point the command at the same plugins folder as the loaded editor. Choose a new output filename.

```sh
python tools/material_colours.py outfit.glb edited.glb --plugins "path/to/plugins"
```

1. Leave the tool running. Open **F5 → Character → Imported materials** within 15 minutes.
2. Choose a material using **Next material** or **Previous material**. Adjust the wheel or the 0–255 RGB sliders. The swatch previews your colour. **Default** on the wheel discards the edit for that material.
3. Repeat for other materials, then choose **Export colours**. The tool writes the new GLB and leaves your source intact. Check the tool's output before importing the copy. The editor does not replace the current player or modify game textures.

The tool exchanges a short list of material names and colours with F5. One session can edit up to 96 materials. If a previous session was interrupted, close it and move any leftover `modmee_materials.tsv` out of the plugins folder before starting another.

You can also edit the GLB directly without the game. These examples assume the listed material indices match your file.

```sh
python tools/material_colours.py outfit.glb new-outfit.glb --set 3=7794D8 --set 4=E86507
python tools/material_colours.py head.glb new-eyes.glb --set 1=36B9DE --mask 1=iris.png
python tests/material_colours.py
```

Solid materials use the selected sRGB colour. For an embedded PNG or JPEG up to 4096 × 4096, the tool makes a new base map for the edited material, centres its brightness variation on the chosen colour and preserves alpha. Other materials using the original texture keep their original map. Lighting, vertex colours and other maps can affect the final appearance.

Every surface using one material changes together. For an iris or garment sharing an atlas, pass `--mask INDEX=FILE.png` with either mode and edit that material. Use a grayscale PNG the same size as the base map. Values of 128 and above select the area to colour. Leave the pupils and eye whites black in an iris mask. The tool cannot infer these boundaries from a model name.

### Several colours on one texture

Give each region on a shared base map a name and its own grayscale mask. For example, if material 0 covers the whole character, this gives F5 three separate selections.

```sh
python tools/material_colours.py model.glb edited.glb --plugins "path/to/plugins" --region 0:Iris=eyes.png --region 0:Shirt=shirt.png --region 0:Denim=jeans.png
```

Use **Next material** to move between the regions. Only the regions you edit are dyed. Masks for edited regions must not overlap on visible pixels. A region replaces the whole-material choice for that index. All other materials remain selectable. To use the command line, replace `--plugins "path/to/plugins"` with one or more choices such as `--set 0:Iris=20BAEB --set 0:Shirt=43AD4D`.

To replace an existing base map with your own PNG or JPEG, run the following command. The copy keeps the material's UV coordinates and sampler. The new image supplies its own alpha and RGB, with the original material opacity retained. Use a matching UV layout. Each image must be at most 32 MiB and 4096 pixels per side. When combined with regions, masks must match the new image dimensions.

```sh
python tools/material_colours.py model.glb new-texture.glb --texture 0=custom.png
```

# Prepare a character for offline fitting

This experimental command makes a new rest-pose GLB for a single humanoid. It supports embedded GLB 2.0 files with one scene, one skeleton and unique joints named Head and Chest. It was tested with the Mage and Knight from [Kay Lousberg's CC0 Adventurers pack](https://github.com/KayKit-Game-Assets/KayKit-Character-Pack-Adventures-1.0).

Use Python 3 with NumPy and SciPy installed. Choose an output filename that does not exist.

```sh
python tools/prepare_character.py Mage.glb Mage-rest.glb
python tests/prepare_character.py
```

- If the head connects directly to the chest and the rig has no neck, the tool splits that segment to add a neck. It keeps the existing bind pose and joint indices.
- It binds rigid meshes attached directly to Head or Chest, such as hats, helmets and capes. Accessories attached to HandSlot.L and HandSlot.R are left out of the scene. Check the printed list of changes.
- The prepared copy omits animations. Keep the original for animation work. The tool refuses to overwrite files and does not access the game.

This step prepares geometry only. The result still needs fitting, motion checks and an in-game importer. F5's character import accepts saved character text files. It cannot load the GLB.
