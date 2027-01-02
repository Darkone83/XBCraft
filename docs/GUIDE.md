# XBCraft 2.0.2.2 guide

[**Play it now in your browser**](https://darkone83.dev/XBCraft) · [Xbox install instructions](../README.md#install-or-update) · [2.0.2.2 release notes](releases/2.0.2.2.md) · [Changelog](../CHANGELOG.md)

This guide covers the original Xbox version of [XBCraft](../README.md), built by Darkone83 and Team Resurgent from [Michael Fogleman’s Craft](https://github.com/fogleman/Craft). You can play offline on a stock 64 MB console set up for homebrew.

[Controls](#controls) · [First night](#survival-mode) · [Lands](#lands) · [Ruins](#ruins-on-the-surface) · [Farming](#farming) · [Furnace](#furnace) · [Workbench](#workbench) · [Recipes](#recipes) · [Settings](#settings) · [Worlds and backups](#save-system) · [Build from source](#building-from-source)

**Mob guide** · [Farm animals](#mobs) · [Night enemies](#enemies-and-survival-tips) · [Cave creatures](#cave-creatures) · [The Sentinel](#the-sentinel)

<p align="center">
  <img src="../img/guide/main.jpg" alt="XBCraft main menu with Worlds selected" width="400">
  <img src="../img/guide/worlds.jpg" alt="Worlds menu with two example saves and a free third slot" width="400">
</p>

Open **Worlds** and press **A** on a free slot. Choose **Creative** to fly and build with the full block palette or **Survival** to gather materials, farm, craft tools and explore ruins. You have three world slots and can set a seed for each new world.

*The menu and ruin images were rendered on Linux using the 2.0.2.2 game code. The save slots are examples. Each mob portrait uses the Xbox model and textures at its own scale. [View an Xbox gameplay screenshot](../img/game.jpg).*

## Features

- Procedurally generated worlds with terrain, caves, underground ruins, lakes, snow, trees, plants, and clouds
- Deserts, marshes, and highlands, with ruins on the surface and a guardian that wakes
- A mini map, a compass, and journal pages that lead to ruins
- Luminite, a glowing mineral, and a sounding hammer that listens through rock
- First-person block placement and destruction
- Day/night cycle with dynamic sky and fog
- Rain, regional snow, thunderstorms and morning mist by lakes
- Sunlight, torchlight, and soft corner shadows that update as you build
- Three named worlds with separate seeds, play times and backups
- Creative mode with every block and free flight
- Survival mode with health, hunger, mining, tools, and crafting
- Pines, birches, berry bushes, reeds, ferns, and cave mushrooms
- Butterflies, birds, and fireflies
- Farming, tree planting, flowing water, and swimming
- Doors, fences, gates, chests and bedrolls
- Stairs and slabs in 15 materials, furniture, rugs, shutters and campfires
- Animal breeding, sheep shearing, eggs and mossback milk
- Farm animals to hunt, enemies that come out in the dark, and creatures that live in caves
- Sound effects for footsteps, digging, building, fighting, and every mob
- 720p output with optional 2x anti-aliasing
- In-game settings for the world, mobs, tips, volume, and video
- View distance of up to 3 chunks on 64 MB consoles and 5 chunks on 128 MB consoles
- Full controller support

---

## Requirements

Use an original Xbox with a writable hard drive and support for homebrew. Allow at least 50 MB free to get started and leave additional space as your worlds grow. A backup or copy needs room for another complete world.

## Installation

1. Follow the [Xbox install instructions](../README.md#install-or-update). Before updating, copy the entire existing game folder to a separate location, including saves and backups.
2. Extract [XBCraft.rar](https://github.com/Darkone83/XBCraft/releases/download/2.0.2.2/XBCraft.rar) on your computer. The playable folder is `XBCraft`.
3. Transfer `default.xbe` and the matching `mobs`, `sfx`, `tex` and `tracks` folders together. A typical installation path is `E:\Games\XBCraft\`. Keep all save files and the `worlds` folder when updating.
4. Launch `default.xbe` from your dashboard and check for **v2.0.2.2** on the title screen. Read [Worlds from older versions](#worlds-from-older-versions) before opening an old save.

---

## Controls

| Button | Action |
|---|---|
| Left Stick | Move and strafe. Walk against a single block briefly to step up |
| Right Stick | Look |
| A | Jump / Swim up / Ascend (fly mode) |
| B | Toggle fly mode (Creative) |
| LT | Break a block or attack. Hold to mine in Survival |
| RT | Place, eat, fire a bow, strike with a hammer, use a bucket, or use the block you look at (door, gate, shutters, chest, bedroll, workbench, furnace, campfire). Aim at an animal to feed, shear or milk it |
| X | Open inventory, crafting and the Guide in Survival |
| D-Pad Left / Right | Cycle held block or hotbar slot. In the **Crafting** tab, switch groups |
| L3 (click) | Descend (fly mode) |
| R3 (click) | Zoom |
| BACK | Performance overlay |
| START | Pause, save, change settings or save and quit |

---

## Survival mode

Select **Worlds**, press **A** on a free slot and set **Mode** to **Survival**. Choose a name and optional seed, then select **Create the world**. Your starting point is random. If you start in a desert, look for trees beyond the sand.

1. Hold LT on a tree trunk to collect wood.
2. Press X, and then press RT to open the crafting tab. Craft planks, sticks, and a workbench.
3. Place the workbench, and press RT on it to craft tools.
4. Use a wood pick to mine stone and coal, and a stone pick to mine iron ore.
5. Combine a stick and coal to make four torches. Light your shelter before nightfall.
6. Craft a furnace from eight cobble at the workbench. Press **RT** on the furnace to smelt iron, cook food or bake blocks.

| [Workbench](#workbench) | [Chest](#doors-fences-and-chests) | [Campfire](#campfires) | [Furnace](#furnace) |
|:---:|:---:|:---:|:---:|
| <img src="../img/guide/workbench.png" width="68" alt="Workbench with a grid on top"> | <img src="../img/guide/chest.png" width="68" alt="Chest with a metal latch"> | <img src="../img/guide/campfire.png" width="68" alt="Flame over crossed logs"> | <img src="../img/guide/furnace.png" width="68" alt="Unlit stone furnace"> <img src="../img/guide/burning.png" width="68" alt="Flames in the furnace opening"> |
| Make tools | Store stacks | Cook nearby | Smelt ore or cook food |

Caves are dark, and so is the surface at night. Place torches on the ground or on a wall for light. Burning furnaces also give off light. If you remove the block that holds a torch, the torch drops.

Food restores hunger, and you heal while hunger is high. A full bar lasts about half an hour if you stand still, and about 17 minutes if you keep moving. When it's empty, you stop healing. After two more minutes you slowly lose health, down to three hearts. Hunger alone never kills you. Long falls cause damage. If you die, you return to the spawn point and keep your items.

### Lands

| World icon | Land | What you find there |
|:---:|---|---|
| <img src="../img/guide/plains.png" width="80" alt="Oak beside a lake"> | **Plains** | Oaks, birches, lakes and grazing animals. Look for tall grass to start a farm. |
| <img src="../img/guide/cold-hills.png" width="80" alt="Snow-covered pines"> | **Cold hills** | Snow and pines. Pine saplings can grow on snow. |
| <img src="../img/guide/desert.png" width="80" alt="Cactus beside a stepped temple"> | **Desert** | Sandstone, clay, cactus, dead bushes and dry grass. It never rains here. Watch out for cactus spines. |
| <img src="../img/guide/marsh.png" width="80" alt="Lily pads and cattails in shallow water"> | **Marsh** | Mud, cattails, bamboo, vines and marsh mushrooms. Lily pads float on still water. You can grow crops on mud. |
| <img src="../img/guide/highlands.png" width="80" alt="Steep slate cliffs with pines"> | **Highlands** | Steep hills with slate, heather, thistles and pines. |

### Mini map

The corner map shows nearby land with north at the top and switches to cave view underground. Under **Settings → Mini map**, choose **Near**, **Far** or **Off**.

| Item | Marker | How to use it |
|:---:|---|---|
| <img src="../img/guide/compass.png" width="48" alt="Brass compass"> | Yellow square | Carry a **compass** to see your spawn point. |
| <img src="../img/guide/journal.png" width="48" alt="Torn journal page"> | Purple square | Read a **journal page** to mark a ruin. Its distance appears under the map. |
| <img src="../img/guide/deep-bell.png" width="48" alt="Bronze deep bell"> | Red dots | Carry a **deep bell** to spot nearby enemies. |

### Ruins on the surface

Hold a journal page and press **RT** to mark the closest ruin other than the one you're standing in. Look for the shapes below as you approach the marker. Search the chests for supplies, compasses and more journal pages.

| Ruined tower | Old camp |
|:---:|:---:|
| <img src="../img/guide/ruined-tower.jpg" width="400" alt="Tall mossy stone tower with a broken roofline on a grassy ridge"> | <img src="../img/guide/old-camp.jpg" width="400" alt="Low straw shelters beside a chest on a hillside"> |
| **Desert temple** | **Sunken marsh village** |
| <img src="../img/guide/desert-temple.jpg" width="400" alt="Stepped sandstone temple with carved corners and a low entrance"> | <img src="../img/guide/marsh-village.jpg" width="400" alt="Partly flooded wooden houses with straw roofs among cattails"> |

### The Sentinel

| Sentinel | Before you open the chest |
|:---:|---|
| <img src="../img/guide/sentinel.png" width="210" alt="Stone guardian with amber eyes, heavy fists and a sun carved into its chest"> | Look for a stone statue with a **sun on its chest** in desert temples, marsh villages and sanctuaries. It wakes if it sees you within about three blocks, if you hit it or if you open a nearby chest.<br><br>Wear [iron armor](#armor) and use a **pick** for the most damage. To escape, get 20 blocks from its pedestal or stay out of sight for eight seconds. It heals when it returns to its post. |

In Survival, a defeated Sentinel drops 2–5 iron ingots, 1–2 luminite and a relic you haven't collected. Once you have all three relics, you get three extra luminite instead of a relic. Carry a relic to use its effect.

| Icon | Relic | Effect |
|:---:|---|---|
| <img src="../img/guide/feather-charm.png" width="48" alt="White feather on a brown cord"> | Feather charm | Halves the damage from falls. |
| <img src="../img/guide/ember-stone.png" width="48" alt="Gray stone with an orange core"> | Ember stone | Press **RT** to light a campfire, even in the rain. Campfires don't burn you. |
| <img src="../img/guide/deep-bell.png" width="48" alt="Bronze bell"> | Deep bell | Chimes when enemies are near and shows them on the [map](#mini-map). |

### Mobs

Look for these four animals on grass. In Survival, hold food within about nine blocks to lead them home. They flee from enemies, rest together at night and seek cover in storms.

| Pig | Sheep |
|:---:|:---:|
| <img src="../img/guide/pig.png" width="184" alt="Pink pig with a brown patch and square snout"> | <img src="../img/guide/sheep.png" width="184" alt="Cream wool, dark face and dark legs"> |
| Pigs run when hit. Lead a pair into a fenced pen before you start breeding them. | Use **shears** on an adult for 2–3 wool. In seven minutes you can shear it again. |
| **Chicken** | **Mossback** |
| <img src="../img/guide/chicken.png" width="184" alt="Russet chicken with a red comb and yellow legs"> | <img src="../img/guide/mossback.png" width="184" alt="Brown grazer with wooden horns and a blue-green mossy back"> |
| Chickens fall slowly. Once you own an adult, look for eggs every few minutes while you're nearby. | Look near water. A calm adult gives **milk** and helps nearby plants grow. Hit one and it can charge for 12 seconds. |

If you're hunting, hold **LT** to attack and walk over the drops to collect them. Only adults drop meat. Cook it in a [furnace](#furnace) or at a [campfire](#campfires) to restore more hunger. See [Gathering](#gathering) for other drops.

### Your own animals

Press RT on a pig, sheep, chicken, or mossback with grain, seeds, carrots, potatoes, or hay. After the first meal, the animal is yours. The game keeps track of it when you travel, and it usually stays within about 12 blocks of its home. To move its home, lead it somewhere else with food.

- **Breeding** — feed two healthy adults of the same kind that you own. Keep them together and feed the second within 45 seconds of the first. An injured animal uses food to heal first.
- **Young animals** — the young one grows up in 10 minutes. Each meal while healthy cuts 90 seconds off that time. The parents rest for five minutes.
- **Milk** — press **RT** with an empty bucket on a calm adult mossback. It has more milk after five minutes.

You can keep up to 32 animals in a world, and up to 14 in one place.

### Enemies and survival tips

Ghouls, crawlers and spitters appear on the surface at night and in unlit mines at any time. They don't appear close to torches, and sunlight kills them. Craft a sword before the first night, and light the area around your base.

| Ghoul | Crawler | Spitter |
|:---:|:---:|:---:|
| <img src="../img/guide/ghoul.png" width="174" alt="Gray-violet humanoid in a torn teal tunic"> | <img src="../img/guide/crawler.png" width="174" alt="Low blue-black insect with six legs and orange markings"> | <img src="../img/guide/spitter.png" width="174" alt="Olive toad with wide-set eyes and a yellow throat"> |
| Swings at close range. Keep a fence between you and the ghoul or use a bow. | Leaps when you're 2–5 blocks away. Leave room to step sideways. | Spits from up to 10 blocks away. Duck behind a solid block, then close in between shots. |
| Drops 0–2 cloth | Drops 0–2 silk | Drops 0–2 coal |

To play without enemies, set **Mobs** to **Friendly** in the settings. Creative mode has animals only.

The top of the screen shows your next goal, and then the tip fades. Your inventory always shows the current goal. To see how to get any item, press X and open the **Guide** tab, or select **Help** on the main menu and press A. In the **Crafting** tab, press Y to look up a missing ingredient.

### Caves

Caves run under the whole world. To find one, look for a sloped opening in dry ground, or dig. Cave air is dark, and you can see about 30 blocks. Bring torches, and mark your way back.

Tunnels connect many of the caves.

Underground ruins include mineshafts, small lit shrines and large dark halls. Their chests hold supplies.

Look for glowing green veins in dark rock deep underground. Mine **luminite ore** with an iron pick and smelt the raw mineral in a [furnace](#furnace). Use luminite to craft lanterns, glowing bricks and the sounding hammer. Lanterns stand on a floor or hang from a ceiling.

<img src="../img/guide/luminite.png" width="396" alt="Luminite ore, raw luminite, smelted luminite, sounding hammer and lantern">

*From left to right, the ore block, raw luminite, smelted luminite, sounding hammer and lantern.*

### Sounding hammer

Hold the hammer, aim at a wall and press **RT**. It checks a passage up to 14 blocks deep and five blocks across. Listen for the echo, feel the controller vibration or check the message and the color around the crosshair.

| Echo | Color | Meaning |
|---|---|---|
| Dull thud | Gray | Solid rock |
| Hollow echo | Blue | A cave or another open space |
| Crackle | Brown | Coal |
| Metallic ring | Pale orange | Iron |
| Clear chime | Green | Luminite |
| Three knocks | | A Knocker is nearby |

### Cave creatures

| Knocker | Chimeback |
|:---:|:---:|
| <img src="../img/guide/knocker.png" width="195" alt="Blind pale creature with a broad jaw and long arms"> | <img src="../img/guide/chimeback.png" width="195" alt="Small brown animal with bright green crystals in its armored shell"> |
| **Three knocks mean a Knocker is nearby.** It hunts by sound. Move toward bright light from a torch or lantern. | **Watch for the green shell.** This gentle animal sheds usable luminite when calm. It curls up when enemies approach. |

**To escape a Knocker**, strike a wall away from your path, then go quiet. It searches the last place it heard you for up to 12 seconds. It can still sense you within about two blocks. Knockers hear footsteps from six blocks, building from 11, mining from 13–16 and a hammer strike from 26. Thunder shortens those distances.

**To call a Chimeback**, strike a nearby wall with the [sounding hammer](#sounding-hammer). When it reaches the spot you hit, the wait for its next crystal drops by a minute. Keep a torch nearby in case a Knocker hears the same strike.

### Trees

Leaves drop saplings, apples, and sticks. When you cut the whole trunk, the leaves wither and drop the same things, so a felled tree gives about eight saplings. Pines grow where it's cold, and birches grow in groves. Any log makes ordinary planks. Pine and birch logs also have recipes for their own planks. At a workbench, mix four ordinary planks with one mud to get four bog oak planks. Plant a sapling on dirt or grass with open space above it. Pine saplings also grow on snow. It needs light, and it won't grow while you stand next to it.

### Farming

Tall grass drops seeds and sometimes carrots or potatoes. Plant them on dirt, grass or mud in a lit place. Crops grow about twice as fast in rain or within four blocks of water, and up to three times as fast on compost.

| Crop | Growth from left to right | When to harvest |
|---|---|---|
| Grain | <img src="../img/guide/grain.png" width="270" alt="Four stages from green shoots to golden heads of grain"> | Wait for the stalks to turn gold. Collect grain and seeds to replant. |
| Carrot | <img src="../img/guide/carrots.png" width="200" alt="Three stages ending with orange carrot tops"> | Look for orange just above the ground. A ripe plant gives 2–4 carrots. |
| Potato | <img src="../img/guide/potatoes.png" width="200" alt="Three stages ending with white flowers and tan potatoes"> | Look for white flowers and tan potatoes. A ripe plant gives 2–4 potatoes. |

With a carrot or potato in hand, aim at soil and press **RT** to plant it. Aim away from the soil to eat it.

Press RT on a ripe berry bush to pick it. New berries grow in a few minutes. If you break the bush, it's gone.

Hold a **Knocker bone** and press **RT** to advance a crop one stage, regrow berries on a bare bush or grow a sapling into a tree if there's room.

Brown mushrooms grow in caves, and make stew. Glowcaps light up the cave around them, and you can plant them anywhere.

Find bamboo in marshes. With enough light and space, it grows up to six blocks high. One bamboo makes two sticks. A tall sunflower gives three seeds through the Crafting tab.

Dirt next to grass turns into grass. Tall grass and flowers slowly return to land that you've changed.

### Water

Water from a lake flows up to five blocks and falls down holes. To move water, craft a bucket, and press RT at still water. Press RT again to pour it out. A gap between two still water blocks fills up by itself.

Hold A to swim up and to climb ashore. You can hold your breath for 12 seconds. Falling into water doesn't hurt.

### Weather

Rain and thunderstorms come every few minutes, and fall as snow in cold regions. Roofs and caves stay dry. Sleeping through the night clears the sky. To turn weather off, use the **Weather** setting.

### Dropped items

Withered leaves, animals, and enemies leave small turning models of their items on the ground. Walk over an item to pick it up. Items disappear after five minutes. If your inventory is full when you break a block, the block lands on the ground instead.

### Stairs, slabs, and furniture

At a workbench, open **Slabs and stairs**. Three matching blocks make six slabs. Six matching blocks make four stairs.

| Material | Blocks | From left to right |
|---|---|---|
| Planks | <img src="../img/guide/planks.png" width="175" alt="Four plank colors from light brown to nearly black"> | Ordinary, pine, birch, bog oak |
| Roofing | <img src="../img/guide/roofs.png" width="130" alt="Straw, terracotta and blue-gray roofs"> | Thatch, clay tiles, slate tiles |
| Masonry | <img src="../img/guide/masonry.png" width="355" alt="Eight masonry blocks from gray cobble to black brick"> | Cobble, stone, brick, mud brick, slate brick, sandstone brick, polished stone, black brick |

You can walk up stairs and slabs. Two slabs of the same kind make a whole block. Roofs made of stairs and slabs keep out light and rain.

Stairs rise away from you when you place them. Tables that touch become one large table. Aim at a wall to place shutters, then press **RT** to open or close them. The front of a furnace or chest faces you when you place it, and stays that way.

### Campfires

Craft a campfire by hand from 4 sticks and a lump of coal. Place it, and then hold a torch and press RT to light it. The torch isn't used up. Stand near a burning campfire to cook. It gives as much light as a torch, and it hurts to stand in.

- **Fuel** — a new campfire burns for 10 minutes. Hold fuel and press RT to add more. A log or charcoal burns for 5 minutes, coal for 10 and a plank for 1. A campfire holds up to 30 minutes of fuel, and burns only while you're in the area.
- **Rain** — in the open, a fire burns fuel three times as fast, smokes heavily, and gives about half as much light. With little fuel left, it goes out. A roof keeps it dry.
- **Water** — press RT with a full bucket to put a fire out. Water that flows up to it does the same.

A fire that goes out smokes for a while. You can add fuel and light it again.

### Armor

<img src="../img/guide/iron-armor.png" width="280" alt="Iron helmet, chestplate, leggings and boots in inventory order">

Craft an iron helmet, chestplate, leggings, and boots. Hold a piece and press RT to put it on, or press Y on it in the inventory. A full set blocks 60 percent of the damage from enemies. It doesn't help against falls, hunger, fire, or drowning. Each blow wears it down.

### Furnace

Press RT on a furnace to open it. It has a slot for what goes in, one for fuel, and one for what comes out. It keeps working while you do something else, including while you sleep.

Select an action at the top and press **A** to load matching ingredients and fuel from your inventory. The times below apply to one input item.

| Action | What goes in | What comes out | Seconds each |
|---|---|---|---|
| **Smelt ore** | Iron ore | Iron ingot | 8 |
| | Raw luminite | Luminite | 8 |
| **Cook food** | Raw meat | Cooked meat | 6 |
| | Potato | Baked potato | 6 |
| **Charcoal** | Any log | Charcoal | 6 |
| **Bake blocks** | Sand | Glass | 4 |
| | Clay or dirt | Brick | 4 |
| | Cobble | Stone | 4 |
| | Dark stone | Black stone | 4 |
| | Black brick | Cracked black brick | 4 |

You can also move stacks by hand. Press **A** to pick up and place a stack, or **Y** to send it across.

| Fuel | Burns for |
|---|---|
| Coal | 64 seconds |
| Charcoal | 32 seconds |
| Hay bale | 24 seconds |
| Log | 16 seconds |
| Planks, doors, and wooden furniture | 8 seconds |
| Sticks, saplings, bamboo, and reeds | 4 seconds |

Two pieces of charcoal can replace one coal in a recipe. Crafting uses coal first. Empty a furnace before you break it. In Creative mode, RT lights a furnace or puts it out.

### Workbench

Press RT on a workbench to open it. Use LT and RT to switch between its three tabs.

- **Workbench** — craft everything that needs a workbench. What you can make by hand is in the **Crafting** tab of your inventory (X).
- **Repair** — press **A** to use one plank, cobble, iron ingot or silk to restore a third of a worn tool, weapon, or piece of armor.
- **Take apart** — press **Y** to get back about half of what something was made from. Worn things give less.

### Doors, fences, and chests

Press RT to open or close a door or gate. Animals and enemies can't jump over fences and closed gates. Enemies don't open doors.

A chest holds 27 stacks. In the chest screen, press Y to send a stack across. Empty a chest before you break it. A world can have up to 64 chests with items in them. At that limit, ruin chests stay closed and keep their supplies until you empty another chest.

Press RT on a bedroll to set your spawn point. At night, with no enemies nearby, you also sleep until morning.

### Recipes

These tables cover common recipes. Press **X** and use the triggers to open the **Guide** tab and look up an item. For furnace recipes, see the [furnace table](#furnace).

| Item | Ingredients | Where |
|---|---|---|
| Plank ×4 | 1 wood, pine log, or birch log | Anywhere |
| Stick ×4 | 2 planks | Anywhere |
| Workbench | 4 planks | Anywhere |
| Torch ×4 | 1 coal, 1 stick | Anywhere |
| Bandage ×2 | 2 cloth | Anywhere |
| Grass | 1 dirt, 1 seed | Anywhere |
| Leaves ×4 | 1 sapling | Anywhere |
| Bread | 3 grain | Anywhere |
| Wood pick | 3 planks, 2 sticks | Workbench |
| Wood axe | 3 planks, 2 sticks | Workbench |
| Wood shovel | 1 plank, 2 sticks | Workbench |
| Wood sword | 2 planks, 1 stick | Workbench |
| Stone pick | 3 cobble, 2 sticks | Workbench |
| Stone axe | 3 cobble, 2 sticks | Workbench |
| Stone shovel | 1 cobble, 2 sticks | Workbench |
| Stone sword | 2 cobble, 1 stick | Workbench |
| Furnace | 8 cobble | Workbench |
| Cooked meat ×2 | 2 raw meat, 1 plank | Burning campfire |
| Iron pick | 3 iron ingots, 2 sticks | Workbench |
| Iron axe | 3 iron ingots, 2 sticks | Workbench |
| Iron shovel | 1 iron ingot, 2 sticks | Workbench |
| Iron sword | 2 iron ingots, 1 stick | Workbench |
| Cement ×4 | 2 sand, 2 cobble | Workbench |
| Light stone ×4 | 2 stone, 2 sand | Workbench |
| Dark stone ×4 | 4 stone, 1 coal | Workbench |
| Door | 4 planks | Workbench |
| Fence ×4 | 2 planks, 2 sticks | Workbench |
| Fence gate | 2 planks, 4 sticks | Workbench |
| Chest | 6 planks | Workbench |
| Bedroll | 3 wool, 2 planks | Workbench |
| Bucket | 3 iron ingots | Workbench |
| Bow | 3 silk, 3 sticks | Workbench |
| Arrow ×4 | 1 feather, 1 stick, 1 cobble | Workbench |
| Sounding hammer | 1 luminite, 2 iron ingots, 2 sticks | Workbench |
| Lantern ×2 | 1 luminite, 1 iron ingot | Workbench |
| Luminite brick ×4 | 1 luminite, 4 stone | Workbench |
| Mushroom stew | 2 mushrooms, 1 plank | Burning campfire |
| Iron helmet | 4 iron ingots | Workbench |
| Iron chestplate | 7 iron ingots | Workbench |
| Iron leggings | 6 iron ingots | Workbench |
| Iron boots | 3 iron ingots | Workbench |
| Charcoal | 1 log of any kind | Burning campfire |
| Campfire | 4 sticks, 1 coal | Anywhere |
| Baked potato ×2 | 2 potatoes, 1 plank | Burning campfire |
| Vegetable stew | 1 carrot, 1 potato, 1 plank | Burning campfire |
| Bread ×2 | 3 grain, and 1 egg or 1 bucket of milk | Anywhere |
| Shears | 2 iron ingots | Workbench |
| Compost ×2 | 2 dirt, and 4 leaves or 4 seeds | Anywhere |
| Hay bale | 4 grain | Anywhere |
| Grain ×4 | 1 hay bale | Anywhere |
| Thatch ×4 | 1 hay bale | Anywhere |
| Thatch ×2 | 2 reeds | Anywhere |
| Table | 2 planks, 4 sticks | Workbench |
| Chair | 2 planks, 2 sticks | Workbench |
| Bookshelf | 4 planks, 3 reeds | Workbench |
| Carved panel ×4 | 4 planks | Workbench |
| Shutters ×2 | 1 plank, 4 sticks | Workbench |
| Slab ×6 | 3 blocks of one [supported material](#stairs-slabs-and-furniture) | Workbench |
| Stairs ×4 | 6 blocks of one [supported material](#stairs-slabs-and-furniture) | Workbench |
| Red, blue, or green rug ×2 | 1 wool, and 1 red flower, blue flower, or leaves | Workbench |
| White rug ×2 | 1 wool | Workbench |
| Compass | 3 iron ingots, 1 luminite | Workbench |
| Sandstone ×2 | 4 sand | Anywhere |
| Carved sandstone ×4 | 4 sandstone | Workbench |
| Dark stone ×4 | 4 slate | Workbench |
| Compost ×2 | 2 mud, 2 dry grass | Anywhere |
| Hay bale | 6 dry grass | Anywhere |
| Reeds | 1 cattail | Anywhere |
| Silk | 4 vines | Anywhere |
| Moss poultice | 1 lily pad, 1 reed | Anywhere |
| Mushroom stew | 2 marsh mushrooms, 1 plank | Burning campfire |
| Moss poultice | 1 moss, 1 reed | Anywhere |
| Bedroll | 8 reeds, 2 planks | Workbench |
| Mossy stone ×4 | 1 moss, 4 stone | Workbench |
| Mossy cobble ×4 | 1 moss, 4 cobble | Workbench |
| Colored block ×4 | 1 wool, 1 or 2 dyes (flowers, coal, and so on) | Workbench |

#### Building and decoration

| Item | Ingredients | Where |
|---|---|---|
| Pine or birch planks ×4 | 1 matching log | Anywhere |
| Bog oak planks ×4 | 4 ordinary planks, 1 mud | Workbench |
| Plaster ×4 | 2 cement, 2 sand | Workbench |
| Timber frame ×4 | 2 plaster, 2 planks | Workbench |
| Clay roof tiles ×4 | 4 bricks | Workbench |
| Slate roof tiles ×4 | 4 slate, 1 stick | Workbench |
| Mud bricks ×4 | 4 mud, 1 reed | Workbench |
| Slate bricks ×4 | 2 slate, 2 cobble | Workbench |
| Sandstone bricks ×4 | 4 sandstone, 1 sand | Workbench |
| Polished stone ×4 | 4 light stone | Workbench |
| Cobble path ×4 | 2 cobble, 2 sand | Anywhere |
| Reed mat ×2 | 3 reeds | Anywhere |
| Iron plate ×4 | 1 iron ingot, 4 stone | Workbench |
| Iron grate ×4 | 2 iron ingots | Workbench |
| Checkered floor ×4 | 2 plaster, 2 bricks | Workbench |
| Black bricks ×4 | 4 dark stone, 1 cobble | Workbench |
| Mossy black bricks ×4 | 4 black bricks, 1 moss | Workbench |
| Black pillar ×2 | 2 black stone | Workbench |
| Carved black stone ×4 | 4 black stone | Workbench |
| Inlaid floor ×4 | 4 black stone, 1 brick | Workbench |
| Pots ×2 | 3 bricks | Workbench |
| Potted sprout or flower | 1 pot and 1 seed or red flower | Anywhere |
| Vase | 4 bricks | Workbench |
| Candles ×2 | 1 silk, 1 raw meat | Burning campfire |
| Chains ×4 | 1 iron ingot | Workbench |

In Creative, look for glowing runes, crystals, bronze lattice, sealed doors and stone faces in the block palette. The glowing variants are separate blocks.

### Gathering

| Item | Source | Tool |
|---|---|---|
| Wood | Tree trunks | Hand, or an axe for speed |
| Dirt, sand | Ground | Hand, or a shovel for speed |
| Cobble | Stone | Wood pick or better |
| Coal | Coal ore or a [Spitter](#enemies-and-survival-tips) | Wood pick or better for ore, sword for Spitters |
| Iron ore | Iron ore, deep underground | Stone pick or better |
| Sapling | Leaves (1 in 14) | Hand |
| Apple | Leaves (1 in 20) | Hand |
| Seeds | Tall grass (about 1 in 3), ripe crops | Hand |
| Grain | Ripe crops, tall grass (1 in 10) | Hand |
| Snow | Cold hills | Hand, or a shovel for speed |
| Water | Lakes | Bucket |
| Flowers (dyes) | Grass | Hand |
| Raw meat | Adult pigs, sheep, chickens and Mossbacks | Hand, or a sword for speed |
| Wool | Adult sheep | Press **RT** with shears for 2–3 wool, or hunt an unshorn sheep for 1–3 |
| Feather | Chickens | Hand, or a sword for speed |
| Cloth | Ghouls | Sword |
| Silk | Crawlers | Sword |
| Raw luminite | Deep ore, sometimes a Knocker or Chimeback | Mine with an iron pick or collect a drop |
| Luminite | Smelt raw luminite, wait for a calm Chimeback to shed a crystal or defeat a Sentinel | Furnace or collect a drop |
| Berries | Berry bushes | Press RT |
| Mushroom, glowcap | Cave floors | Hand |
| Reeds | Beaches | Hand |
| Bamboo | Marshes | Hand |
| Silk | Cobwebs in ruins, or four vines | Craft by hand |
| Moss | Mossbacks | Sword |
| Sandstone, clay | Deserts | Wood pick for sandstone, hand for clay |
| Cactus, dry grass | Deserts | Hand |
| Stick | Dead bushes in deserts | Hand |
| Mud, cattail, lily pad, vines, marsh mushroom | Marshes | Hand |
| Slate | Highlands | Wood pick or better |
| Heather | Highlands | Hand |
| Journal page, compass | Chests in ruins | Open the chest |
| Relics | Sentinels | Pick |
| Knocker bone | Knockers. Use it on [crops, berry bushes or saplings](#farming) | Sword |

In the inventory, press A to move a stack, Y to split it, and Black to discard it.

---

## Settings

Open **Settings** from the main menu or pause menu.

- **Plants** — toggle flowers and tall grass (Creative)
- **Trees** — toggle trees and leaves (Creative)
- **Clouds** — toggle cloud blocks
- **Weather** — toggle rain, snow, and storms
- **Mobs** — all, friendly only, or off
- **View Distance** — 2 to 3 chunks (64 MB consoles) or 2 to 5 chunks (128 MB consoles)
- **Tips** — fade out (default), always, or off. The next goal is always shown in the inventory
- **Music** and **Sound effects** — volume from 0 to 10
- **Mini map** — off, near, or far
- **Resolution** — Auto uses 720p if it's turned on in the Xbox dashboard. 480 is faster
- **Anti-aliasing** — off (default) or 2x. 2x looks smoother, but costs frame rate and memory

Press left or right to change a setting. Settings are saved automatically. Changes to the resolution and anti-aliasing apply the next time you start XBCraft.

---

## Save system

XBCraft starts an autosave about every 15 seconds during play. It writes edited terrain over several frames, then queues the other save files. Press **Start → Save** to save and resume, or **Start → Save and quit** to return to the main menu. Wait for disk activity to finish before switching off the console.

### Worlds

Select **Continue** to resume your last world. Open **Worlds** to see all three slots, including each world's name, game mode, day and play time.

| Press **A** on a free slot | Press **X** on an existing world |
|:---:|:---:|
| <img src="../img/guide/new-world.jpg" width="400" alt="Create a world with a name, Survival mode and a random seed"> | <img src="../img/guide/world-actions.jpg" width="400" alt="Example Farm actions menu with Save a backup selected"> |
| Leave the seed on **Random** or enter one to share the terrain with a friend. | Choose **Save a backup** before a risky trip. To keep two playable versions, choose **Copy to a free slot**. |

| Action | How it works |
|---|---|
| Play | Press **A** on an occupied slot. |
| Create | Press **A** on a free slot. Pick a name and mode. Type a seed or leave it blank for a random one. The same seed generates the same terrain, but you start in a random location. |
| View the seed or rename | Press **X** on an occupied slot to see its seed and actions. Choose **Rename** to change the name. Press **Start** to finish typing. |
| Copy to a free slot | Creates a separate playable world in the first free slot. |
| Save a backup | Keeps one snapshot for that slot. Making another backup replaces it. |
| Restore the backup | Replaces the active world with the snapshot. Progress since that backup is lost. |
| Delete | Removes the world and its backup. |

Select an action with **A**. For restore and delete, press **X** to confirm or **B** to cancel.

The game stores saves beside `default.xbe` under `worlds\1`, `worlds\2` and `worlds\3`. Each slot's `world.dat` holds the name and menu information. Terrain, inventory, chests, animals, dropped items, furnaces, campfires and player position use other files in that directory. The slot's snapshot lives in its `backup` subfolder.

### If a save looks wrong

> [!WARNING]
> If a world unexpectedly appears empty, a slot looks free or a chest has lost its contents, stop playing. **Do not create a world in that slot, copy a world into it or overwrite its backup.** Before trying a restore or launching again, preserve the entire XBCraft folder on another drive. Include all numbered slots, backups, temporary files, loose save files, `swap.dat` and any files ending in `.bad`, `.new` or `.cpy`.

Write down any filename or error shown on screen. Check the free space on the Xbox and the completeness of the transfer. Test recovery on a separate copy, keeping the original untouched. Restore a known-good backup only after preserving the current files. If the game reports unreadable terrain, changes to that area are not saved.

Version 2.0.2.2 writes small save files to temporary files before replacing the previous versions. It also improves how a failed rename is handled. These checks cannot recover data already lost or guarantee that all files represent the same moment after a power interruption.

### Worlds from older versions

Before your first launch, save a complete copy of your old installation somewhere else. For versions earlier than 2.0.2, keep the old world's files alongside `default.xbe` when you merge the update. At startup, XBCraft looks for that world and moves it into the first available slot as **My world**.

When you load a world that predates 1.12, the game tries to back up the slot before upgrading the terrain. For shallow worlds, the upgrade raises existing builds by 24 blocks to make room for deep caves. It regenerates untouched terrain with the newer biomes and ruins and blends it into edited areas.

Allow space for the backup and leave the console on during the move. Verify your buildings, chests, inventory and animals before discarding any external backup. If anything is missing, follow [If a save looks wrong](#if-a-save-looks-wrong).

---

## Building from source

The Xbox project uses C/C++, Direct3D 8 and RXDK. Build on Windows with the Visual C++ Win32 tools and Windows 10 SDK installed.

1. Set `RXDK_LIBS` to the RXDK root, including the trailing backslash. The project expects `include`, `lib` and `bin` inside it.
2. Open [XBCraft.vcxproj](../src/XBCraft/XBCraft.vcxproj) in Visual Studio, or open [XBCraft.slnx](../src/XBCraft.slnx) if your version supports that solution format. The project selects the v142, v143 or v145 toolset according to your Visual Studio version.
3. Choose **Release | Win32** in the project. The solution labels the platform **x86**. Build the project.
4. Look in `src/XBCraft/Release/Build/XBCraft/` for `default.xbe` and its media. The post-build step also packs `src/XBCraft/Release/XISO/XBCraft.iso`. For saved worlds, deploy the folder to a writable drive.

The build copies [Media](../src/XBCraft/Media) to the output directory. The playable release also includes a `tracks` folder with the music. Keep that folder when replacing a release executable with a local build.

### Asset tools

| Asset | How to update it |
|---|---|
| Mob models | The [mob tools](../tools/mobs/README.md) pack PNG skins and JSON models into `.mob` files and let you preview animations. |
| Block textures | After changing `texture.png`, run `python tools/atlas/embed.py` from the repository root and rebuild. The [embedding script](../tools/atlas/embed.py) refreshes the copy used when the disk atlas is missing or outdated. |
| World menu | Run [worlds.py](../tools/atlas/worlds.py) to build `worlds.png` for the save slot screen. |
| Sound effects | The [sound packer](../tools/sfx/README.md) builds `sfx.bin` from the included CC0 recordings. The same page lists the sources. |
| Font | [bakefont.py](../tools/font/bakefont.py) turns DejaVu Sans Bold into `font_data.h`. |

### Project structure

Most game code is in [src/XBCraft](../src/XBCraft). Related headers sit beside their implementation files.

| Area | Files and responsibilities |
|---|---|
| Game loop | `main.cpp` handles game states and player movement. `game.h` defines the modes. `config.h` sets limits and defaults. |
| World generation | `world.cpp` and `noise.cpp` generate terrain. `ruins.cpp` handles structures and loot. `sonar.cpp` interprets sounding hammer echoes. |
| Terrain rendering | `chunks.cpp` builds and draws chunk meshes. `grid.cpp` holds block data. `light.cpp` calculates sunlight and local lighting. |
| Blocks and items | `item.cpp` defines block properties. `cube.cpp` and `shape.cpp` build geometry. `voxel.cpp` draws item models. |
| Simulation | `weather.cpp`, `water.cpp`, `grow.cpp`, `fire.cpp` and `ambient.cpp` handle weather, flowing water, plants, campfires and ambient wildlife. |
| Mobs | `mob.cpp` controls spawning, behavior, combat and drawing. `mobdef.cpp` loads species files using the layout in `mobfmt.h`. |
| Survival | `survival.cpp` manages inventory, recipes and survival rules. `drops.cpp`, `chest.cpp` and `smelt.cpp` handle pickups, storage and furnaces. |
| Saves | `slot.cpp` manages slots and backups. `chunkcache.cpp` handles packed terrain and player state. `upgrade.cpp` and `db.cpp` handle older worlds. |
| Menus and HUD | `menu.cpp`, `hud.cpp` and `map.cpp` draw menus, inventory, crafting screens and the mini map. `font.cpp` uses the baked glyphs in `font_data.h`. |
| Graphics | `render.cpp`, `matrix.cpp` and `tex.cpp` manage the device, camera math and texture loading. `lodepng.c` decodes PNGs. |
| Audio and controls | `audio.cpp` streams music and plays effects. `sound.cpp` chooses effects. `minimp3.h` decodes MP3s. `input.cpp` reads the controller. |
| Background work | `stream.cpp` handles queued file operations. `trace.cpp` writes `xbcraft.log` when `TRACE_ON` is set in `config.h`. |
| Platform helpers | `ring.cpp`, `util.cpp`, `ftol2.cpp` and `windows.h` provide shared utilities and Xbox compatibility helpers. |

### Memory

On 64 MB consoles, memory is the main limit. Vertex buffers use the most.

- Only chunks next to the player get a fine mesh. See the comment at the top of `chunks.cpp` for what the coarse mesh leaves out.
- Chunks out of view keep their blocks in packed form, but no mesh.
- Test a change that adds geometry with the performance overlay, at view distance 3.

A chunk can hold up to 64 distinct block types from the expanded palette. Version 2.0.2.2 fixes a rendering issue where a mix of materials in neighboring chunks could make some of them look like ordinary stone. That visual issue alone requires no save conversion.

---

## Credits

Darkone83 and Team Resurgent develop XBCraft. The original game is [Michael Fogleman’s Craft](https://github.com/fogleman/Craft). Thanks to Lode Vandevenne for LodePNG, the minimp3 contributors and the [Xbox-Scene community](https://www.xbox-scene.info). The texture pipeline draws on Team Resurgent’s ScorchedXB.

## License

XBCraft is released for personal, non-commercial use. The original Craft game is MIT licensed — see [Craft's repository](https://github.com/fogleman/Craft) for details. XBCraft-specific code is © Team Resurgent / Darkone83.

<p align="center"><img src="../img/Darkone83.png" alt="Darkone83" width="230"></p>
