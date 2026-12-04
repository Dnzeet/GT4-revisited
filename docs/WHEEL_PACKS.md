# Wheel packs in GT4 Revisited

## Native GT4 wheel pack ZIPs

This format requires the GT4R Car Database OEM wheel feature. On a build with
that feature, a pack can list stock wheels already on the player's disc, or supply wheel models in
GT4's native MDLS wheel format. Package it as a Revisited mod and install it from
**Settings → Mods → Install a mod**. The wheels appear at the end of **GT Auto → Wheel
Shop → Today’s Specials** and use the usual 500-credit purchase. Re-enter GT Mode after
installing the pack so the shop rebuilds its stock list.

```text
my_wheel_pack/
  mod.ini
  files/
    wheel/
      oem-shop.ini
      menu/
        rimdemo1
      lod/
        rimdemo1
```

`mod.ini` names the pack.

```ini
[mod]
name = My Wheel Pack
version = 1.0
```

`files/wheel/oem-shop.ini` lists the wheels by persistent numeric slot.

```ini
[wheels]
2 = mits0029
3 = rimdemo1
```

- `mits0029` uses the existing disc files. A pack listing only disc wheels can omit
  the `menu/` and `lod/` directories and distribute just the two INI files.
- `rimdemo1` is an example label. Supply your own GT4-compatible MDLS wheel sets
  for both versions, with file names matching the label and no extension.
  Use eight lowercase letters, digits, or underscores. Keep labels unique to avoid
  replacing a disc wheel or a wheel supplied by another mod.
- Choose a separate slot from 2 to 65535 for each wheel and keep it assigned
  to the same wheel in updates. Slot 1 is reserved for the Evo wheel’s original save ID.
  Wheels with existing database records keep their original save IDs.
- GT4R reads the highest-priority `oem-shop.ini` in this build. To combine
  multiple packs, put their entries in one higher-priority mod with unique slots
  and leave the mods that supply the models enabled.
- A disc shop icon takes precedence where one exists. The shop can derive a tile
  from the showroom wheel's face texture using the shop's angled view. Wheels
  without a usable face texture show a text label.
- Test the wheel in the shop and on another car on track. Check both tire
  categories if your pack is intended for more than road tires, and save and reload
  the car before publishing. Share your original assets or a disc-referencing list.

## GLB wheel pack ZIPs

Use this format for original wheels exported as binary glTF from Blender or
another 3D editor. Enable a GT4R build with GLB wheel-pack support and install the
ZIP through **Settings → Mods → Install a mod**. The wheel appears for 500
credits in **GT Auto → Wheel Shop → Today’s Specials**. Re-enter GT Mode after
installing or changing the pack so GT Auto refreshes its catalog.

Put one definition in `wheels/` for each rim. Paths in the definition are relative
to the mod folder.

```text
my_glb_wheels/
  mod.ini
  wheels/
    mesh_racer.ini
  models/
    mesh_racer.glb
  pictures/
    mesh_racer.png
```

```ini
[wheel]
label = mesh_racer
brand = My Wheel Studio
model = models/mesh_racer.glb
picture = pictures/mesh_racer.png
for_sale = yes
```

- Keep the label unique and stable across releases. Use up to 32 lowercase
  letters, digits, and underscores. Saves use an ID derived from the label.
  If two enabled packs provide the same label, mod priority selects the model.
- `model` serves both views. Use `menu` and `race` to supply separate GLB models,
  for example to reduce detail on track. The shared loader also accepts the
  optional `[shape]` settings for depth, dish, and lip.
- Model the rim at unit radius, with the axle along X and the outside face at
  X = 0 facing +X in glTF coordinates. The game scales the rim and supplies
  the tire and brake components. Embed any textures as PNG.
- The optional `picture` is a transparent PNG shop icon. A 52 × 52 angled
  thumbnail fits the original artwork. The shop shows the label if no icon is
  supplied.
- A brand is required for a sale listing by the shared format. GT4R lists
  these wheels under **Today’s Specials**. `for_sale = no` keeps a definition
  out of that list.
- If a wheel pack is disabled, the car uses its original rims. Re-enable
  the pack with the same label to restore the fitted wheel. Use the same pack
  on machines that need to display the custom rim.

See [Wheel mods in the shared engine](../engine/gt3r/docs/MODDING.md#adding-wheels)
for material and rim-shape details. Use the native MDLS format above for GT4
disc wheels and native model sets.
