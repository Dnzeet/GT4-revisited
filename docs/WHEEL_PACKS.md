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

## Shared GLB wheel packs

The shared engine already documents an authoring format using `wheels/<label>.ini`,
GLB rim models, an optional PNG shop tile, and a brand. See
[Wheel mods in the shared engine](../engine/gt3r/docs/MODDING.md#adding-wheels).
That format needs GT4R integration before it can supply the GT Auto wheel shop.
The integration needs to register each enabled `for_sale` wheel under a stable
database ID, merge catalog entries across enabled mods, use the supplied tile or
a generated fallback, and draw the GLB rim through GT4R's showroom and race
paths. The normal ZIP installer can distribute those files.
