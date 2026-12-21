---
title: In-game addon settings
description: Open ADDON SETTINGS in the F1 25 home menu to see what your profile turns on and change addon settings without leaving the game.
---

# In-game addon settings

To change an addon's settings without leaving the game, open **ADDON SETTINGS**. SwoftyMod adds this screen to the home menu, directly under **Career**.

## Open it

1. Press **Play** in the launcher to launch the game.
2. On the home menu, select **ADDON SETTINGS**, directly under **Career**. You can also press **F9** (**R3** on a controller).

You'll also see a panel on the home screen confirming you launched with Swofty Launcher.

## What's listed

**ADDON SETTINGS** lists a tile for every enabled addon, mod and track in the active profile, in a row per folder of the launcher's Addons page: **Built In**, the categories, such as **Tracks**, and your own folders, in the order the Addons page has them. Each row is labelled with its folder's name. Addons in no folder go in an **Addons** row, and mods in a **Mods** row. A track addon has one tile, which shows its track. Each tile shows its name and icon; the highlighted tile also shows its author, version and description, cut short with "..." when it runs past the tile.

Two rows fit on screen, with the next one showing below them. Moving down past them slides the rows up by one, and moving up slides them back. Three tiles of a row fit across: moving past the right edge slides that row along by a tile, and moving left slides it back. Moving up or down lands on the same column of the next row, or its last tile. Coming back from an addon's page returns to the tile you opened, with the rows slid to show it.

A page holds up to 24 tiles. With more, the list continues on further pages, and the title shows the page, such as **PAGE 1/3**. The last row of a page ends with **NEXT PAGE** and, from the second page on, **PREVIOUS PAGE**; each shows the first names on that page. **Back** on a later page returns to the page before it, with **NEXT PAGE** selected.

## Change a setting

1. On **ADDON SETTINGS**, select the tile for the addon you want to change.
2. Move to a setting row on the addon's page.
3. Press **Left** or **Right** to change the value.

An addon's page shows 18 rows. When it has more, moving past the bottom row slides the list up by a row, and moving past the top row slides it back down.

Only addons have settings. A mod's page shows its id, author and version; a track's page shows its track code, author and version. For an addon with no settings, you'll see its id and version. That makes **ADDON SETTINGS** the one place in game to see everything a profile turns on.

## Addon settings during a session

While a session is paused, the **Addon Settings** prompt (F9 or R3) opens a separate list of enabled addons with live settings available during the session. These settings are explicitly opted in by the addon author. Back returns to the pause menu, and changes are saved to the same active profile.

## When changes take effect

Your changes save to the active profile, but when they take effect depends on the setting: a live setting reaches the addon at once, while a database setting applies after you restart the game. You can also find these settings in the launcher, in each addon's row on the **Addons** page.

If the game build isn't recognised, the **ADDON SETTINGS** entry may be unavailable.

## Era picker

SwoftyMod splits the era picker of **Grand Prix** and **Time Trial** into two rows. The top row, **Built In**, holds the game's own eras, such as F1 2026 and F2 2026. The bottom row, **Addons**, holds the eras that addons add. Each row scrolls sideways on its own; press **Up** or **Down** to move between them.

Some addons, such as imported season mods, replace this menu with their own copy. When SwoftyMod can't edit that copy, the menu stays as the addon made it, without the Addons row, while the addon is on. The build shows a warning that names the addon.

## Career year in Grand Prix titles

Turn on **Career year in Grand Prix titles** in SwoftyMod's settings to advance the year in the race intro and starting grid. In an F1 2026 career, for example, the second season shows 2027 and the third shows 2028. The year follows the loaded save, including when you resume an existing career.

Season packages supply their own year. For example, a 2008 season on the F1 2025 career uses 2008. Progressive Career uses the year it reports for the current season and keeps the original title until that report arrives.

On a [custom track](/reference/mods/tracks#the-track-s-name), a Grand Prix title without a year gets one from the first season. For example, **Test Ring Grand Prix** becomes **Test Ring Grand Prix 2026** and then **Test Ring Grand Prix 2027**. The setting works with separate intro and grid translations and with a shared [Grand Prix name](/std/systems/tracks#names-and-cameras). A title that already contains 2025 or 2026 uses the career year in place of that date. Historical dates and keys shared with the circuit name or city are left alone.

This setting is off by default and takes effect the next time you press **Play**. It applies to single-player F1 2025 and F1 2026 Driver Career, My Team and Progressive Career. It changes the year in the title text only. The series logo, calendar and save stay the same.

## HUD editor

SwoftyMod adds mouse tools, a toolbox, preset layers and session tabs to the game's own HUD editor (**Settings**, **On-Screen Display**, then **OSD Customisation**). The game's controller and keyboard controls work as before.

- **Session tabs**: **PRACTICE**, **QUALIFYING**, **RACE**, **TIME TRIAL** and **ELIMINATION** each keep their own HUD. Click a tab to edit it; each session uses its own. The HUD behind the editor changes with the tab, so in a race you see the qualifying elements on **QUALIFYING**, and it goes back to the race's own when you leave. The game's **Layout** control (F9) switches the tab too. A tab lists only the elements that can show in that session: the pit window and an addon's race winner card are on **RACE** and **ELIMINATION**, not on **PRACTICE**.
- **Mouse**: click an element to select it, drag it to move it, drag a corner or scroll to resize it, and hold **Shift** while scrolling to change its opacity. Moving an element snaps it to the screen's centre lines and to other elements' edges; hold **Alt** to move it freely.
- **Toolbox**: lists the elements that are off the HUD. Drag one onto the HUD to place it where you drop it. Press **Delete**, click **Remove from HUD**, or drag an element onto the toolbox to take it off.
- **Hide**: click the eye at the top right of a selected element to hide it from the editor, so you can work on the elements under it. It stays on your HUD in sessions; only the editor stops showing it. Hidden elements are listed under **Hidden** in the toolbox; click one there to show it again. Each tab keeps its own hidden elements, and they stay hidden the next time you open the editor. Hiding isn't an edit: it doesn't count as an unsaved edit, go into presets or take an undo step.
- **Undo**: **Ctrl+Z** undoes the last change on the tab you are on, and **Ctrl+Y** or **Ctrl+Shift+Z** redoes it. The arrows at the right of the tabs do the same. A drag is one step, and each tab keeps its own history, so undoing on Practice leaves Race alone. The history clears when you leave the editor.
- **Layers**: the HUD you have saved sits at the bottom, with your presets above it; a higher layer wins. It reads **Game default**, or **Saved HUD** when you have moved elements without a preset, for example in the game's editor before SwoftyMod. Your changes since you opened the editor show as **Unsaved edits** at the top: **Save as preset** turns them into a new preset, and **Discard** undoes them. Use the eye to turn a preset off, the arrows to reorder, the pencil to rename it and the cross to remove it. **Add preset** puts a preset you saved on another tab onto this one, and **Copy from...** makes this tab look like another.

Leave the editor with **Back** and save as usual. Leaving without saving also puts the layers back as they were. The game stores the HUD itself; SwoftyMod keeps the presets in `hud/osd-layers.json` in the launcher's data folder, so they survive restores. The arrows on each panel fold it away to reach the elements under it.

## Loading waits

The game holds a track's loading screen, the story hub's loading screen and the change from one session to the next for at least 3 seconds. SwoftyMod skips that minimum, so each one ends as soon as its loading is done. A load that takes longer than 3 seconds takes as long as before.

To keep the waits, turn off **Shorter loading waits** in SwoftyMod's settings. It applies the next time you press **Play**.

## Next

- [Addons](/using/addons#change-its-settings): the same settings in the launcher.
- [Profiles](/using/profiles): keep different settings in different profiles.
