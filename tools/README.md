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
