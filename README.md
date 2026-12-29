<p align="center">
  <img src="https://kirzo.dev/content/images/plugins/KzUI_banner.jpg" alt="KzUI Banner" width="512">
</p>

<h1 align="center">KzUI</h1>

<p align="center">
  <em>A lightweight UMG framework for Unreal Engine: semantic input per local player, gamepad navigation, themed button prompts, and ready-made kits for settings, splash screens and modal prompts.</em>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Unreal%20Engine-5.9-blue?logo=unrealengine" alt="Unreal Engine 5.9" />
  <img src="https://img.shields.io/badge/language-C%2B%2B20-00599C?logo=c%2B%2B" alt="C++20" />
  <img src="https://img.shields.io/badge/Blueprint-ready-orange" alt="Blueprint ready" />
  <img src="https://img.shields.io/badge/license-MIT-green.svg" alt="MIT License" />
  <img src="https://img.shields.io/github/stars/kirzo/KzUI?style=social" alt="GitHub stars" />
</p>

---

## Table of Contents

- [Overview](#overview)
- [Philosophy](#philosophy)
- [Modules](#modules)
- [Feature Tour](#feature-tour)
- [Requirements](#requirements)
- [Installation](#installation)
- [Tutorials](#tutorials)
  - [1. Project Setup](#1-project-setup)
  - [2. Your First Navigable Menu](#2-your-first-navigable-menu)
  - [3. Reacting to Options: Switch on Option](#3-reacting-to-options-switch-on-option)
  - [4. Text Styles and Widget States](#4-text-styles-and-widget-states)
  - [5. Button Prompts with Inline Icons](#5-button-prompts-with-inline-icons)
  - [6. Icon Variations and Hold Progress](#6-icon-variations-and-hold-progress)
  - [7. Sounds](#7-sounds)
  - [8. Input Triggers: Hold, Double Tap and Chords](#8-input-triggers-hold-double-tap-and-chords)
  - [9. Sub-Screens and Modals: Dynamic Children](#9-sub-screens-and-modals-dynamic-children)
  - [10. Modal Prompts](#10-modal-prompts)
  - [11. Screen Paging with KzWidgetSwitcher](#11-screen-paging-with-kzwidgetswitcher)
  - [12. A Complete Settings Screen](#12-a-complete-settings-screen)
  - [13. Splash Screens](#13-splash-screens)
  - [14. Local Multiplayer](#14-local-multiplayer)
  - [15. Layers and the HUD](#15-layers-and-the-hud)
  - [16. Placing Widgets per Camera](#16-placing-widgets-per-camera)
  - [17. UI Levels](#17-ui-levels)
  - [18. Text Crawls](#18-text-crawls)
- [Notes and Caveats](#notes-and-caveats)
- [Asset Naming](#asset-naming)
- [Repository Layout](#repository-layout)
- [Related Projects](#related-projects)
- [Contributing](#contributing)
- [License](#license)
- [Author](#author)

---

## Overview

**KzUI** is an open-source UMG plugin for **Unreal Engine 5** that replaces raw key handling with **semantic UI inputs** (Accept, Back, navigation, and friends), mapped per platform and resolved per local player. On top of that input core it provides gamepad-navigable widgets with **geometric navigation** (no per-widget wiring), a **class-based text style system**, **button prompt icons** that follow the active input device, sound and icon **themes**, and ready-made kits for the screens every game rebuilds from scratch: **settings**, **splash sequences**, and **modal prompts**.

Everything is driven from C++ base classes and project settings: your game supplies the Widget Blueprints and the art, KzUI supplies the behavior.

---

## Philosophy

A few deliberate design decisions shape the whole plugin; knowing them makes everything else predictable:

- **Semantic inputs, not keys.** Widgets react to *Accept* or *Back*, never to `Gamepad_FaceButton_Bottom`. The key mapping lives once in project settings, with overrides for the keyboard and for each pad layout that follow the controller each player is using.
- **One screen owns the focus.** A screen (`KzUserWidget`) keeps the user focus and manages an internal *hover* cursor between its options. Focus does not jump between buttons, which keeps local multiplayer routing sane.
- **Unhandled input bubbles.** A widget only consumes an input it actually acted on. Anything else falls through: to a parent screen first, then to the game. Dual-use buttons (UI *and* gameplay) work out of the box.
- **Hover is the cursor, Selected is the commit.** Navigation moves the hover; Accept commits the hovered option as the selection, which persists (a menu remembers its selected entry when you come back to it).
- **Per player everything.** Widget stack, focus policy, input device, themes: all resolved through a `ULocalPlayerSubsystem`, so four players with four gamepads get four independent UIs.
- **Plug and play.** Sensible automagic defaults (auto-collected options, auto-bound settings rows, auto-refreshed prompt icons) with explicit override points everywhere.

---

## Modules

| Module            | Type         | Purpose                                                                                     |
|-------------------|--------------|---------------------------------------------------------------------------------------------|
| **`KzUI`**        | Runtime      | Everything: input core, widgets, themes, kits, subsystem, settings.                         |
| **`KzUIUncooked`**| UncookedOnly | Custom K2 nodes (`Switch on Option`).                                                       |
| **`KzUIEditor`**  | Editor       | Asset factories (themes, flipbooks) and details customizations (Switch on Option toggles).  |

---

## Feature Tour

### Input core

- **`EKzUIInputType`**: the semantic inputs `Back`, `Accept`, `Down`, `Up`, `Left`, `Right`, `Previous`, `Next`, `Start`, `Select`.
- **`UKzUIInputSettings`**: project-wide key map per input, with a keyboard override and per-pad-family overrides (Xbox / PlayStation / Nintendo, picked by each player's last controller) in `Override`, `Additive` or `Subtractive` mode, a trigger config per input, device-name mappings, cursor policy, default themes and prompt class.
- **Input triggers**: `Press`, `DoubleTap`, `Chord` (Enhanced-Input-style: required inputs held first), `Hold` (with `GetInputHoldProgress` for progress bars).
- **`UKzUIInputSubsystem`** (per local player): widget stack, focus restore policy, input suspension (`SuspendInput` / solo-input screens), input device tracking with change broadcasts, per-player theme overrides.
- **`FKzUIInputPreprocessor`**: normalizes analog sticks into digital `Gamepad_*Stick_*` keys with hysteresis and key-repeat for **every** gamepad backend, including pads that GameInput treats as generic controllers and that never send those keys natively. It also keeps a press where it began: a key still held as a screen closes does nothing in the game until it is released.
- **Input display** (`kzui.InputDisplay 1`): each player's pad or keyboard drawn on screen, with their latest presses on a tape below it timed in frames at 30 fps, to debug input. It follows the device in use (Xbox, PlayStation and Switch layouts; the keyboard shows only the keys the game binds, plus the mouse). Anchor, Size, Offset, Opacity and Device Name are under Project Settings > KzUI > Input Display.

### Widgets

- **`UKzUserWidget`**: the screen base class, with semantic input events (`Triggered` / `Held` / `Released` per input, plus `CanHandleX` gates), input masks, per-widget sounds, a single-slot modal child system (`CreateDynamicChild`, `bHideWhileOpen`), `ShowPrompt`, and screen activation events.
- **`UKzNavigableWidget`**: navigable menu with options collected automatically from the tree (`GetOptions` / `GetOptionsUnder`), **geometric navigation** in any direction with designer-rule overrides, hover/selection state with sounds, edge events, loop option, and option-row helpers (`RevertOptions`, `HasChangedOptions`).
- **`IKzSelectableWidgetInterface`**: what makes a widget an option, providing hover/selection notifications, linked selectables (style propagation to inner widgets), `CanBeSelected` (hover-only rows), and input claiming (`WantsInput` / `HandleInput`) so a hovered row can consume Left/Right for itself.
- **`UKzTextBlock`**: TextBlock with per-state class-based styles that blend and loop, inline input icons parsed from tokens (`"Press {Accept} to join"`), per-word auto wrap, justification-aware spacing, auto icon sizing, and linked widgets that share its hover and selection.
- **`UKzImage` / `UKzInputIcon` / `UKzUIFlipbook`**: image with per-state looks, soft-texture streaming helpers, flipbook playback synced to a global clock, dynamic material parameter access; the input icon resolves itself from the icon theme and refreshes on device changes.
- **`UKzProgressBar`**: progress bar with per-state looks, so a slider row's bar reacts with its texts. When its percent drops, the part it lost stays for a moment in `LossColor` and then falls (`bShowLoss`, `LossHold`, `LossFall`), whoever set the percent; `SnapLoss` skips it for a drop that isn't a loss.
- **`UKzPlacementBox` / `UKzScreenPlacementComponent`**: a box that moves its content to where the player's current camera says, by tag, so a menu can sit somewhere else in each shot of a cinematic.
- **`UKzTextCrawl`**: paragraphs of text that scroll up as far as you tell them, such as a letter that follows the voice reading it or the credits, each kind of paragraph with its own style.
- **`UKzUILevelBox`**: a box that shows its content only from a UI level on, the one the player picks in the settings among the levels the project lists (None, Minimal, Full...).

### Themes and styles

- **`UKzWidgetStyle` / `UKzWidgetStyleSet`**: one look of any widget (transform, opacity, looping motions, and the transition that blends into it, optionally at a reduced frame rate) as a Blueprint-subclassable class; a style set maps looks to widget states (`Normal` / `Hovered` / `Selected` / `Disabled`).
- **`UKzTextStyle` / `UKzTextBlockStyle`**: a widget look plus font, color and shadow; its style set adds per-widget state overrides.
- **`UKzUISoundTheme`**: per-input sounds plus `HoverSound` and `SelectSound`.
- **`UKzUIIconTheme`**: button prompt icons per input and device (texture, material or flipbook), project-defined custom tokens, and **icon variations**: materials that wrap the device-resolved texture (`{Back:Hold}`) so one material serves every platform.

### Kits

- **Settings**: `UKzSpinner`, `UKzSlider`, `UKzToggle` option rows (look-free, `BindWidgetOptional` parts) with per-row snapshot/revert, deferred-apply mode, and **auto-binding to engine settings** (resolution, window mode, quality presets and individual scalability groups, VSync, resolution scale, UI level) through `UKzSettingsLibrary`.
- **Splash**: `UKzSplashWidget` plays `UKzSplashPage` containers (any content, per-page timing/sound/skippability) as a fade sequence, swallowing all input while alive; any button on any device skips.
- **Prompts**: `UKzPromptWidget` confirm/cancel modal with smart Back handling, spawned in one call with `ShowPrompt` using the project-settings prompt class.
- **HUD and layers**: `AKzHUD` puts widgets on screen layers named by gameplay tags and ordered in the settings, creates the game's widgets when each map starts, hides layers and pauses the game, both counted by source.
- **Paging**: `UKzWidgetSwitcher` + `UKzSwitcherPage`, switcher pages that plug into the input model (a screen used as a page registers/focuses on activation and its Back returns to the previous page), with per-page titles and change events.

### Blueprint tooling

- **`Switch on Option`** (K2 node): one exec pin per selectable widget of the Blueprint, enumerated from the widget tree. Renames orphan the pin visibly instead of failing silently; pins can be toggled off per node in the details panel.

---

## Requirements

- **Unreal Engine 5.9** with a C++-enabled project. The `5.7` branch keeps the version for 5.7.
- No other plugins: KzUI only depends on engine modules.

---

## Installation

```bash
cd <YourProject>/Plugins
git clone https://github.com/kirzo/KzUI.git
```

1. Right-click your `.uproject` → **Generate Visual Studio project files**.
2. Build and launch; enable via **Edit → Plugins → KzUI** if needed.
3. To use the C++ types from your game module, add `"KzUI"` to your `*.Build.cs` dependencies. Pure Blueprint usage needs no module changes.

---

## Tutorials

The tutorials build on each other and mirror how a real game front-end comes together: input setup, a menu, styles and prompts, then the full settings/splash kits.

### 1. Project Setup

Everything global lives in **Project Settings → Plugins → KzUI**:

1. **Input Map**: every semantic input ships with gamepad defaults (Accept = bottom face button, Back = right face button, navigation = left stick + dpad, Previous/Next = shoulders, Start/Select = specials) and additive keyboard keys (WASD/arrows, Space, BackSpace, Enter, Tab). Adjust keys per input in `Override`/`Additive`/`Subtractive` mode: the **Keyboard** override rewrites the keyboard and mouse keys, while **Xbox**, **Play Station** and **Nintendo** rewrite the gamepad keys whenever the player's last pad belongs to that family. The Nintendo entries demonstrate swapped Accept/Back.
2. **Device Mappings**: hardware device name → device family (`DualSense`, `DualShock`, `Xbox`, `Switch`, `Keyboard`...), used for both the icons and the pad overrides. The defaults cover XInput, WinDualShock, the common GameInput identifiers and [SDLGamepad](https://github.com/kirzo/SDLGamepad); add your own if your platform reports different names.
3. **Cursor Policy**: `Manual` (KzUI never touches the mouse cursor) or `ByDevice` (cursor visible only while a navigable screen, such as a menu or a prompt, is open and the player uses keyboard/mouse; in gameplay the mouse stays with the game).
4. **Sound Theme / Icon Theme / Prompt Class**: assign once; later tutorials create them.
5. **Gamepad Icons On Keyboard**: for games whose prompts are drawn for a pad. A player on the keyboard sees the icons of their last pad (the platform's own before they use one); only the icons change, the keyboard keeps working.

> Pad overrides follow the controller, not the platform: a Switch Pro Controller on PC gets the Nintendo entries. Each player starts on the pad the platform assigned to them when the input backend names the hardware on connection ([SDLGamepad](https://github.com/kirzo/SDLGamepad) does); otherwise the device is learned from the player's first input. For pads with no device mapping, the platform's own family applies (Xbox on desktop).

### 2. Your First Navigable Menu

Goal: a pause menu navigable with dpad or left stick, mouse included, in ~5 minutes.

1. Create `WBP_PauseMenu` with parent class **`KzNavigableWidget`**.
2. Add a `VerticalBox` and drop three **`KzTextBlock`** widgets in it: `Resume`, `Settings`, `Quit`. On each one, set **`Selectable = true`** (that is what turns a text into an option).
3. Class Defaults: check **`bStartWithInputEnabled`**. If this menu should own the whole screen in local multiplayer, also check **`bSoloInput`**: every other player's UI input is suspended while it lives.
4. Open it from gameplay: `Create Widget` → `Add to Viewport` (or `Add to Player Screen`). The widget registers itself on its player's stack and takes focus; no extra wiring.
5. Play: Up/Down moves the hover (geometrically, no navigation links to author), Accept commits, mouse hover and click work too. Back does nothing yet: a navigable widget only listens to Accept and the directions, so tick **Back** in Class Defaults → **Input Mask**, then override `Back Input Triggered` → `Remove From Stack`.

How options are found: the default `GetOptions` walks the widget tree and collects every widget implementing `IKzSelectableWidgetInterface` with `IsSelectable` on, in tree order, including your own UserWidget entries (implement the interface in their Blueprint; remember the auto-created `Is Selectable` stub returns **false** until you make it return true). To scope collection to one container, override `GetOptions` → `GetOptionsUnder(MyVerticalBox)`.

Navigation fine print, when you need it:

- Designer **Navigation rules** on a widget win over the geometric search, and a `Stop` rule is a hard wall.
- `bLoopNavigation` wraps around the edges; without it, `On Navigation Edge` fires when a direction has nowhere to go.
- `bPreviousNextNavigation` makes the shoulder inputs step through options in tree order (off by default).
- Hidden or disabled widgets are skipped and navigated *through*.

### 3. Reacting to Options: Switch on Option

Comparing option names by hand is fragile. The **Switch on Option** node (right-click menu, category *Kz UI*, only inside `KzNavigableWidget` Blueprints) generates **one exec pin per selectable widget** of your tree, plus an explicit `Option` input pin:

1. Add event **`On Option Accepted`**.
2. Add **Switch on Option** and connect the `Option` output into its input pin.
3. Wire each named pin (`Resume`, `Settings`, `Quit`) to its logic.

Pins refresh when the Blueprint compiles. If you rename a widget, its pin becomes a visible orphan (with the wire preserved) instead of silently misrouting. In the node's details panel, a checkbox per option lets you disable pins you do not care about in a particular switch.

### 4. Text Styles and Widget States

Styles are Blueprint **classes**, so they cascade through inheritance. Create them from Content Browser → *KzLib → UI → UI Style*, which asks for the parent class in a tree that also lists the styles already made:

1. Pick **`KzTextStyle`** (e.g. `TS_Menu`): font, color, shadow. For the hovered look, pick `TS_Menu` itself and change only the color (`TS_Menu_Hovered`).
2. Pick **`KzTextBlockStyle`** (e.g. `TSS_Menu`) and fill the state slots: `Normal`, `Hovered`, optionally `Selected` and `Disabled`. Empty slots fall back to `Normal`.
3. Assign `TSS_Menu` to the `Style` property of your option KzTextBlocks.

State resolution priority is `Disabled > Hovered > Selected > Normal`: the hover always shows while the cursor is on top, the selected look shows when the cursor is elsewhere. Per-instance `StateOverrides` swap individual states on one widget without a new style set. At runtime, **Set Look Override** shows one look over whatever the state is, blending in and out with the looks' transitions, for a situation the states do not cover (an interaction prompt that turns red while it is blocked); None gives the state back.

States propagate: a row widget (a UserWidget option) forwards its hover/selection to the widgets returned by `GetLinkedSelectables`, so its inner texts light up with it, regardless of their own `Selectable` flag. A host that is not a navigable widget (a list that marks its own rows) gives a text its hovered look with **Set Widget Hovered**.

#### Transitions and Motions

Every look is also a **`KzWidgetStyle`** (`KzTextStyle` derives from it), so besides font and colors it carries:

- **Transform**, **Pivot** and **Opacity**, applied inside the widget on top of its own Render Transform and Render Opacity, so UMG animations of those keep working. A hovered look can grow the text (`Scale 1.05`) without moving the layout.
- **Transition**: how a widget blends into this look. `Time`, `Easing` (or a float `Curve`, which may overshoot for a pop) and `FramesPerSecond` for a choppy, hand-animated feel. It belongs to the look being entered, so hovering in and out can take different times (`TS_Menu` 0.17 s, `TS_Menu_Hovered` 0.07 s). Color, shadow, transform and opacity blend; the font switches at once.
- **Motions**: loops played while the look is on, each a wave from rest to a peak pose (`Transform`, `Opacity`), with `Waveform` (Sine, Triangle, Sawtooth, Square), `Period`, `Rest` between cycles, `Phase` and `FramesPerSecond`. A pointer nudging right: Translation `(6, 0)`, Period `0.6`, Frames Per Second `8`.

Nothing ticks while a widget rests on a look without motions. **Preview State** on the widget shows any state in the designer, where motions play.

While a transform moves, the content draws without pixel snapping, so it glides instead of stepping a pixel at a time; at rest it snaps again for sharpness. Slate rasterizes glyphs at the font's own size, so scaled text blurs unless its font uses distance fields: enable **Project Settings → User Interface → Enable Distance Field Font Rasterization**, and **Enable Distance Field Rendering** on each Font Face that scales.

#### Animated Parts of an Option

Ornaments and pointers around an option follow its state too:

1. Create **`KzWidgetStyle`** looks from *KzLib → UI → UI Style* (`WS_Ornament`: Opacity 0, Translation `(8, 0)`, Transition 0.17 s; `WS_Ornament_Hovered`: Opacity 1, Translation `(0, 0)`, Transition 0.07 s) and a **`KzWidgetStyleSet`** (`WSS_Ornament`) mapping them to states, like a text style set.
2. Put **`KzImage`** widgets beside the option and give them `WSS_Ornament` as **Style**. Mirror the right one with Render Transform Scale X `-1`: the look's translation mirrors with it, so one set serves both sides.
3. Add the images to the **Linked Widgets** of the option's `KzTextBlock`. Inside a row widget (`KzOptionWidget`) this is automatic, as the row links every inner selectable.

A pointer made of text (`>`) is a non-selectable `KzTextBlock` with its own style set and a motion on its hovered look, linked the same way.

A text look can fill a widget style set too, and its color then tints a `KzImage` and fills a **`KzProgressBar`**, blending with the same transition. A slider row's bar follows its labels exactly with a `WSS_SliderBar` whose `Normal` and `Hovered` are `TS_Menu` and `TS_Menu_Hovered`: name the bar `Bar` and `KzSlider` drives it as usual.

### 5. Button Prompts with Inline Icons

1. Create an **Icon Theme** asset (Content Browser → *KzLib → UI → UI Icon Theme*, e.g. `IT_Default`). For each input, set a `Default` icon and per-device `Overrides` (Xbox / DualShock / DualSense / Switch / Keyboard). Icons can be textures, materials, or **flipbooks** for animated prompts.
2. Assign it in Project Settings → KzUI → Icon Theme.
3. In any **`KzTextBlock`**, just write tokens in the text:

   ```
   Press {Accept} to Join
   Hold {Back} to Leave
   ```

   Tokens become inline `KzInputIcon` widgets sized to the line height, wrapping correctly with the text, and **swapping automatically when the player's device changes** (plug a DualSense mid-game and the icons follow).
4. **Custom tokens**: add entries to the theme's `CustomIcons` map (`MoveTutorial` → per-device images) and use `{MoveTutorial}` anywhere. Unknown tokens render as literal text.
5. Runtime access: `GetIcon(Input)` / `GetCustomIcon(Token)` on the text block return the generated icon widgets (do not cache them across `SetText`, they are regenerated).

Standalone icons: drop a **`KzInputIcon`** widget directly (set `Input` or `CustomToken`), with a `PreviewDevice` property for designer preview.

### 6. Icon Variations and Hold Progress

A *variation* presents the same icon differently; the canonical case is a radial fill while holding a button. One material serves every device, because the theme injects the device-resolved texture at runtime:

1. Author a material (UI domain) with a texture parameter named `Icon` (configurable via the theme's `VariationTextureParameter`), a `Progress` scalar, and your fill effect. Pack shape masks into the icon texture's channels if the effect needs them.
2. Register it in the icon theme's **`IconVariations`** map under a name, e.g. `Hold`.
3. Use it with the extended token syntax:

   ```
   Hold {Back:Hold} to Leave
   ```

4. Drive it from the hold events (see the next tutorial for the Hold trigger):

   ```
   On Back Input Held  → GetIcon(Back) → SetMaterialScalarParameter("Progress", GetInputHoldProgress(Back))
   On Back Input Released → GetIcon(Back) → SetMaterialScalarParameter("Progress", 0.0)
   ```

The dynamic material instance persists across device changes (only the texture parameter moves), so a hold in progress survives a controller swap. Each icon widget owns its instance: four players get four independent fills from one material.

### 7. Sounds

1. Create a **Sound Theme** asset (`ST_Default`) and assign it in the settings.
2. Three layers of feedback, by intent:
   - **`HoverSound`**: the navigation tick (hover moves, spinner/slider steps).
   - **`SelectSound`**: the commit (Accept on an option, toggling a toggle, confirming a prompt).
   - **`InputSounds`** map: raw per-input feedback for everything else. `Back` is the usual entry (close/cancel). Leave `Accept` empty if you use `SelectSound`, or menus will double-fire.
3. Per-widget overrides: `HoverSoundOverride` / `SelectSoundOverride` on navigables, `InputSoundOverrides` map on any screen.

Sounds only play for inputs the widget actually handled (`bPlaySoundOnlyHandled`), and action feedback is gated on effect: stepping a spinner already at its end stays silent.

### 8. Input Triggers: Hold, Double Tap and Chords

Each input has a trigger in the settings (shared by all platforms), overridable per widget with `OverrideInputTrigger`:

- **`Press`**: fires on key down. The default.
- **`Hold`**: fires once after `HoldTime` seconds. The press is *not* consumed, so the same physical button keeps working for the game until the hold completes; releasing early cancels (and `Released` still fires so you can undo feedback animations). `GetInputHoldProgress` returns 0..1 for progress visuals.
- **`DoubleTap`**: fires on the second press within `TapInterval`. First taps bubble to the game.
- **`Chord`**: fires on its keys only while every `RequiredInputs` entry is already held (modifier-first, like Enhanced Input chords). Incomplete chords bubble.

This is the machinery behind dual-use buttons: a "Hold B to leave" lobby widget coexists with B dropping the axe in gameplay, because only the *completed* hold consumes anything.

### 9. Sub-Screens and Modals: Dynamic Children

A screen can open exactly one child screen at a time; while the child lives, the parent's input is suspended automatically:

- **Create Dynamic Child** (`CreateDynamicChild(Class, ZOrder, bHideWhileOpen)` in C++): creates the child and adds it to the viewport, always above the parent's screen, even when the parent opens it while constructing. With `bHideWhileOpen`, the parent collapses and restores its exact previous visibility when the child closes.
- **Create Slotted Dynamic Child** (`CreateSlottedDynamicChild(Panel, Class)` in C++): same, but places the child *inside* one of the parent's panels (a persistent frame around swappable content).
- Both Blueprint nodes work like **Create Widget**: the child's **Expose on Spawn** variables show up as pins and are set before its `Construct`, and the return value has the chosen class.
- The child closes itself with **`RemoveFromStack`**; the parent gets focus back and `On Child Removed` fires.
- To react to a *specific* child closing, bind to the instance: **Create Dynamic Child** → **Bind Event to On Removed From Parent**. Identification by binding, not by name comparison.

### 10. Modal Prompts

1. Create `WBP_Prompt` with parent class **`KzPromptWidget`**. Tree: a full-screen dimmer, a panel, and three **`KzTextBlock`** widgets named exactly **`MessageText`** (required), **`ConfirmText`** and **`CancelText`** (optional). Give the last two a style with a `Hovered` state; the prompt makes them selectable by itself. Do not name any widget `Options`: the navigable base class owns that name.

   ```
   Root            Canvas Panel
   ├── Dimmer      Border, full-screen anchors, Brush Color black at 0.6 alpha
   └── Panel       Border, centered, Size To Content, padding
       └── Body    Vertical Box
           ├── MessageText    KzTextBlock, centered, Wrap Text At set
           └── Buttons        Horizontal Box, centered
               ├── ConfirmText    KzTextBlock
               └── CancelText     KzTextBlock
   ```

2. Assign it in Project Settings → KzUI → **Prompt Class**.
3. Open it from any `KzUserWidget` with a single node:

   ```
   ShowPrompt("Apply changes?", "Apply", "Discard", OnResult(bConfirmed))
   ```

   `OnResult` is a plain event pin (drag → Create Event) called with `true` on Confirm and `false` on Cancel. The advanced pins: `bDefaultToCancel` starts the hover on Cancel, for destructive prompts; `AutoCancelTime` cancels the prompt after that many seconds, and a `{Seconds}` argument in the message counts down; `ClassOverride` swaps the prompt class for special cases. The prompt becomes the caller's modal child: the caller's input is suspended until it closes.

Built-in behavior: hover starts on Confirm (on Cancel with `bDefaultToCancel`); Left/Right navigates; Accept executes the hovered button; **Back on Confirm moves the hover to Cancel** instead of dismissing (an impulsive Back never discards invisibly), Back on Cancel cancels. Confirm sounds as `SelectSound`, Cancel as the `Back` input sound, whatever the physical key. A prompt answers once: it disables its input, removes itself, then fires `On Confirm` or `On Cancel` and `OnResult`.

- **One-button notices**: leave the cancel message empty. An option without a message is not on offer, and Back then cancels the notice. Its text block stays in the tree, empty; collapse it in `Event Construct` (`Is Empty (CancelMessage)` → `Set Visibility (Collapsed)`) if its padding would push the other option off center. With both messages empty, only `AutoCancelTime` closes the prompt.
- **Exit animations**: turn off **`bCloseOnResult`**, and call `RemoveFromStack` from `On Confirm` and `On Cancel` once the animation ends. `OnResult` still fires right away.
- **`bIsNavigable`** off: no options to move between; Accept confirms and Back cancels.
- **Without a screen**: for a notice with no KzUI screen open to own it, such as an error on arriving at a map, call **Show Prompt** on the HUD (`Get Kz HUD` → `Show Prompt`). Same pins, plus an advanced `Layer`, the menus' when empty. With no owner, closing it hands the focus to whichever KzUI screen is left.

### 11. Screen Paging with KzWidgetSwitcher

For a framed menu where sub-screens replace the content but the frame and title persist:

1. In `WBP_PauseMenu`, build: background frame + a title `KzTextBlock` + a **`KzWidgetSwitcher`**.
2. Fill the switcher with **`KzSwitcherPage`** containers (palette, *Kz UI*), each with its `Title` set:
   - Page 0: `KzSwitcherPage("Pause Menu")` containing your options VerticalBox.
   - Page 1: `KzSwitcherPage("Settings")` containing an instance of `WBP_Settings`.
3. Open a page from the Switch on Option: `PageSwitcher → Set Active Widget Index (1)`.
4. Title: bind **`On Active Page Changed`** → `TitleText.SetText(Title)`. The event also announces the initial page after construct, so one binding covers everything.

What the switcher does under the hood: a `KzUserWidget` page is registered on the player's stack when activated (taking focus and silencing the owning screen) and unregistered when it leaves; calling `RemoveFromStack` on it (its normal Back handling) returns the switcher to the previous page instead of destroying anything. **The same `WBP_Settings` works unchanged as a standalone screen or as a page.**

Contract: the default page must be plain content (not a `KzUserWidget`), and screen pages go as direct children of the switcher or wrapped in a `KzSwitcherPage`.

### 12. A Complete Settings Screen

The settings kit splits the problem in three: option **rows** (interaction), a **library** (engine settings plumbing), and your **screen** (assembly).

**Rows**: create one Widget Blueprint per row type, reusable across the whole game:

1. `WBP_SpinnerRow` (parent **`KzSpinner`**): a label, a `KzTextBlock` named exactly **`ValueText`**, optional arrows. While hovered, Left/Right cycles the values; `On Stepped (bForward)` is the hook for arrow pulse animations.
2. `WBP_SliderRow` (parent **`KzSlider`**): a `ProgressBar` named **`Bar`** and/or a `ValueText` (percent). Left/Right adjusts by `Step`.
3. `WBP_ToggleRow` (parent **`KzToggle`**): `ValueText` (On/Off texts) and/or an `Image` named **`ValueImage`** (checked/unchecked brushes). Accept flips it; for Left/Right semantics use a two-option spinner instead.

Rows are hover-only options (`CanBeSelected` = false): Accept never "selects" them, they act.

**Auto-binding**: set the row's `Setting` property and it populates, applies and saves by itself:

| Setting            | Row      | Notes                                                        |
|--------------------|----------|--------------------------------------------------------------|
| `Resolution`       | Spinner  | Supported fullscreen resolutions.                            |
| `WindowMode`       | Spinner  | Fullscreen / Borderless / Windowed.                          |
| `Quality`          | Spinner  | `QualitySetting` picks Overall or one scalability group (Shadows, Textures...). Mixed levels display as `CustomText` until the first step. |
| `VSync`            | Toggle or 2-option Spinner. |                                           |
| `ResolutionScale`  | Slider   |                                                              |
| `UILevel`          | Spinner  | The project's UI Levels, see [17](#17-ui-levels).            |

Custom settings (volumes, gameplay flags): leave `Setting = None` and wire `On Value Changed` to your systems; persistence is yours.

**The screen**: `WBP_Settings` (parent `KzNavigableWidget`):

1. A VerticalBox with row instances. Up/Down navigates rows, Left/Right adjusts the hovered one: the row *claims* those inputs through the selectable interface.
2. Instant-apply flow: done. Rows with `bApplyImmediately` (default) apply and save on every change.
3. Confirm-on-exit flow: set `bApplyImmediately = false` on the rows you want gated, then:

   ```
   Back Input Triggered
     → HasChangedOptions?
        false → RemoveFromStack
        true  → ShowPrompt("Apply changes?", "Apply", "Discard", OnResult(bConfirmed))
   bConfirmed → KzSettingsLibrary::ApplySettings → RemoveFromStack
   otherwise  → RevertOptions → RemoveFromStack
   ```

   `RevertOptions` restores every row to its value at screen activation *through its own setter*, so displays and custom `On Value Changed` wiring update too. Rows re-read their values and re-baseline on every screen activation (`Resync`), which keeps switcher-page settings honest across visits.

### 13. Splash Screens

1. Create `WBP_Splash` (parent **`KzSplashWidget`**): a black background and a `WidgetSwitcher` named exactly **`Pages`**.
2. Fill it with **`KzSplashPage`** containers, each wrapping any content (logo image, legal text, an animated widget) and carrying its own `Duration`, `FadeInTime` / `FadeOutTime`, `bSkippable` and `Sound`. Preview pages in the designer by changing the switcher's active index.
3. Bind **`On Finished`** → whatever comes next (`Remove from Parent`, open a level...). The widget decides nothing on its own.
4. Recommended setup: no boot map; create the splash **on top of your first level** (Level Blueprint or GameMode BeginPlay, `Add to Viewport` with a high Z-order). The level loads under the logos and the last fade reveals it seamlessly.

While the splash lives, **all input from every device is swallowed**: any key or click skips the current page (jumping to its fade-out, never cutting) if the page allows it, and nothing leaks to the game underneath. Per-page `OnShown` events cover sounds and page-local animations; pages all construct at once, so `Construct` is not the moment a page appears.

### 14. Local Multiplayer

Nothing extra to enable; it is the default model:

- Widgets belong to the player that created them (`CreateWidget` with an owning player, or `SetOwningLocalPlayer`); their input arrives through that player's focus, from that player's devices.
- Each player has an independent widget stack, focus restore policy, input device (and therefore prompt icons), and theme overrides via `UKzUIInputSubsystem::Get(LocalPlayer)`.
- A screen with **`bSoloInput`** suspends every *other* player's UI input while it lives: the player who paused owns the menus; the rest resume automatically when it closes.
- `Add to Player Screen` keeps per-player layouts clean in split-screen; for shared-screen games, `Add to Viewport` from the owning player works equally well.

### 15. Layers and the HUD

`AKzHUD` is a HUD actor, so the engine creates one per player controller in every map, with the class the GameMode names: its state never outlives the map.

1. **Layers**: **Project Settings → KzUI → Layers** gives each layer tag a ZOrder, higher drawing on top, and its **Fade In Time** and **Fade Out Time** (0, at once). KzUI declares the two almost every game has, `UI.Layer.HUD` (0) and `UI.Layer.Menu` (100). Add your own as gameplay tags under `UI.Layer` (`UI.Layer.Subtitle`...) with their ZOrder. A tag without an entry takes its closest parent's.
2. Create a Blueprint of **`KzHUD`**, fill **Widgets** with the widgets to create when the map starts and their layer, and set it as the GameMode's **HUD Class**.
3. From any Blueprint, **Get Kz HUD**:
   - **Add To Layer** puts any other widget on a layer.
   - **Push Layer Hidden** / **Remove Layer Hidden** hide a layer, for a cinematic or a menu. Hiding `UI.Layer.Gameplay` also hides `UI.Layer.Gameplay.HUD`. The layer shows again once every Source has removed its request, and each widget gets back the visibility it had.
   - **Push Pause** / **Remove Pause** pause the game with `SetGamePaused`, counted the same way, and across local players: the game resumes once no player's KzHUD has a request left, so one player's prompt closing never resumes another's pause menu. Pause only through these; `Set Game Paused` or the `pause` command skip the count. Only outside a networked game: there one player's menu cannot stop the others, so the world goes on and the requests are only counted. A screen with **`bPauseWhileOpen`** does it by itself: it pushes the pause on its player's KzHUD when it activates and removes it when it deactivates, however it closes. Ticked on the prompt class, every prompt pauses while open.
   - **Get Widget** returns the widget of a class on the HUD's layers, such as one it created at the start.

Whoever pushes removes, with the same Source (Self by default in Blueprint). A hidden layer's widgets fade their render opacity out and are then collapsed: do not hide a layer whose widgets must keep ticking mid-animation. Showing it again fades them back in to the opacity they had, from wherever a fade left them. Fades run in real time, also paused or in slow motion.

### 16. Placing Widgets per Camera

A dialogue menu over a campfire scene may belong at the right in a wide shot and at the left in a close-up. The camera decides:

1. Add gameplay tags under `UI.Placement` for what moves, such as `UI.Placement.Choices`.
2. In the widget, put what moves inside a **Kz Placement Box** (Palette → Kz UI), directly in a Canvas Panel and anchored to a point, and set its **Placement** tag. Lay it out where it should be when no camera says otherwise.
3. On each camera that should move it, such as every Cine Camera Actor of a Level Sequence, add a **Kz Screen Placement** component. In **Placements**, add the tag with a **Position** (0, 0 is the top left of the box's Canvas Panel, 1, 1 its bottom right) and the **Alignment** of the box that lands there.

While that camera is the player's view target, the box sits there; a camera cut moves it in the same frame, and a blend moves it once the blend ends. With a view target that has no entry for its tag, the box goes back to its layout. The size stays as laid out.

**The frame is the Canvas Panel.** Position sets the box's anchors in its Canvas Panel, so it is a fraction of that panel, not of the screen. The widget decides what it is measured against:

- **A Canvas Panel filling the screen**: a fraction of the screen. On a screen wider than the shot, the box drifts away from what it was placed next to.
- **A Canvas Panel inside an aspect-locked Size Box**: a fraction of the shot, on any screen. The Size Box fills the screen with **Min Aspect Ratio** and **Max Aspect Ratio** set, and the Canvas Panel inside keeps its default Fill alignment; Slate fits the largest rectangle within that range and centers it. For cameras composed at 16:9 that also run on 16:10 tablets, Min `1.6` and Max `1.7778`:

```
Size Box (Min Aspect Ratio 1.6, Max Aspect Ratio 1.7778)
└─ Canvas Panel
   └─ Kz Placement Box
      └─ the menu
```

The frame matches what each camera shows as long as the cameras render the same range: with **Constrain Aspect Ratio** on at 16:9, a 16:10 screen shows the shot between bars, while the frame takes the whole 16:10, so placements shift slightly in height there.

To frame it without playing, pilot the camera or preview the sequence through its Camera Cuts: the editor viewport draws each entry as a cross on its Position and a rectangle of its editor-only **Preview Size** (pixels of a 1080p screen) placed by its Alignment, with its tag. The preview is measured against the camera's image, which is the frame of the Size Box layout above.

### 17. UI Levels

Players choose how much UI they see, in steps the project defines: None, Minimal and Full, or any other list.

1. Add gameplay tags under `UI.Level` for each level, such as `UI.Level.None`, `UI.Level.Minimal` and `UI.Level.Full`.
2. In **Project Settings → KzUI → UI Levels**, list them in **UI Levels** from the least UI to the most, each with the **Display Name** the settings show, and pick the **Default UI Level** a new player starts at. Each level shows what the ones before it show.
3. In the settings screen, a spinner row with **Setting** `UI Level` lists the levels, applies and saves the player's pick.
4. In the HUD, wrap each element in a **Kz UI Level Box** (Palette → Kz UI) and set its **Level** to the first level it shows at. A health bar at `UI.Level.Minimal` shows at Minimal and Full; a combo counter at `UI.Level.Full` only at Full. Below its level the content collapses.

The box adds to whatever else hides the element: its own Visibility and the HUD's hidden layers still apply. A box with no Level, or one outside the list, always shows, and so does every box while the list is empty. The designer always shows the content.

Anything that is not a widget asks **Is UI Level Shown** with the level it belongs to; **Get UI Level** and **Set UI Level** read and change the pick. The pick is saved per machine, in the GameUserSettings ini, and takes effect as it changes.

### 18. Text Crawls

A **Kz Text Crawl** (Palette → Kz UI) scrolls paragraphs of text up through its area. It has no clock: your widget gives it the text and tells it how far along it is, and the text glides there.

1. Put it in your widget and give it a fixed area, such as a column of a Canvas Panel. The text wraps to its width and is cut at its edges.
2. Fill in **Paragraphs** for a fixed text, or call **Set Paragraphs** from the graph. Each paragraph has its **Text**, **Tags** that say what it is, not how it looks (`Text.Title`, `Text.Name`), and, for text that follows a voice, the **Duration** of its voice.
3. In **Default Style**, set the **Style** (a text block style, as in [4](#4-text-styles-and-widget-states)), **Justification** and **Padding** of an ordinary paragraph. In **Styles**, add the same for each tag that looks different. A tag not listed takes its parent's style.
4. While it plays, call one of these every tick:
   - **Set Paragraph Progress** (Index, Progress) for text that follows a voice: which paragraph is being read, and how far through it the voice is.
   - **Set Progress** for credits. 0 is all of the text below the bottom edge and 1 all of it past the top, so elapsed time over the length of the music makes both end together.

**Constant Speed** says how the text follows a voice:

- On, the default, the whole text goes at one speed, with its first line at **Reading Height** when the voice starts and its last when it ends. What is being said drifts a little above or below that height, as some paragraphs are read faster than others. It needs the Duration of the paragraphs; without them it works as if it were off.
- Off, each paragraph is held at **Reading Height**, its first line at 0 and its last at 1. The text goes at the pace of the voice, stops in its silences and crosses the space between two paragraphs in the **Smoothing Time**.

**Setting the current paragraph apart.** The paragraph being read takes the **Selected** look of its style, blending into it with that look's transition. To leave it like the rest, leave Selected empty. Change its color, opacity or scale rather than its font, which switches at once and can move the lines.

**Smoothing Time** evens out any change of pace; 0 follows the progress exactly. **Preview Progress** moves the text in the designer.

The crawl draws nothing but text. The background goes in the widget that holds it, and so does a fade at the edges: put the crawl in a **Retainer Box** with an effect material that lowers the alpha towards the top and the bottom.

---

## Notes and Caveats

- **`KzTextBlock` does not support property bindings on `Text`**: call `SetText` instead.
- **The engine console wins**: it takes the viewport focus for itself, so while it is open KzUI never restores focus to the stack, widgets stop consuming input and the stick synthesis stands down. `UKzUIInputSubsystem::IsConsoleActive` exposes the same check.
- **Blueprint-implemented `IKzSelectableWidgetInterface`**: the auto-generated `Is Selectable` stub returns `false`; open it and return your own flag or `true`, or the widget will never be an option.
- **`Switch on Option` enumerates the compiled widget tree**, statically. With a scoped `GetOptions` override, out-of-scope selectables still produce (harmless, never-firing) pins; disable them in the node's details if they bother you.
- **Custom icon token names must not contain `:`**, reserved for the `{Token:Variation}` syntax.
- **Pad overrides follow each player's last pad family**, also while that player is on keyboard. Unmapped pads count as the platform's own family; add their hardware id to Device Mappings to change it.
- **Theme assets referenced from settings**: config paths are not fixed up by redirectors; re-pick the asset in Project Settings if you rename it.
- **Mouse support** is positional (hover under cursor, click to accept) on navigables and prompts; the cursor itself follows the `CursorPolicy`.

---

## Asset Naming

Suggested prefixes, used throughout the docs:

| Prefix | Asset                          |
|--------|--------------------------------|
| `TS_`  | Text style (`KzTextStyle`)     |
| `TSS_` | Text style set (`KzTextBlockStyle`) |
| `WS_`  | Widget style (`KzWidgetStyle`) |
| `WSS_` | Widget style set (`KzWidgetStyleSet`) |
| `IT_`  | Icon theme                     |
| `ST_`  | Sound theme                    |
| `FB_`  | UI flipbook                    |
| `WBP_` | Widget Blueprints              |

---

## Repository Layout

```
KzUI/
├── Source/
│   ├── KzUI/                     # Runtime module
│   │   ├── Public/
│   │   │   ├── KzUITypes.h               # Inputs, devices, states, triggers, key definitions
│   │   │   ├── KzUIInputSettings.h       # Project settings (input map, themes, prompt class)
│   │   │   ├── KzUIInputSubsystem.h      # Per-player stack, focus policy, device tracking
│   │   │   ├── KzUserWidget.h            # Screen base: semantic input, dynamic children, prompts
│   │   │   ├── KzNavigableWidget.h       # Geometric navigation, hover/selection
│   │   │   ├── KzSelectableWidgetInterface.h
│   │   │   ├── KzTextBlock.h             # Styled text with inline icon tokens
│   │   │   ├── KzTextStyle.h             # Text styles and text style sets
│   │   │   ├── KzWidgetStyle.h           # Widget looks: transitions, motions, style sets
│   │   │   ├── KzImage.h / KzInputIcon.h / KzUIFlipbook.h
│   │   │   ├── KzProgressBar.h           # Progress bar with per-state looks
│   │   │   ├── KzUIIconTheme.h / KzUISoundTheme.h
│   │   │   ├── KzOptionWidgets.h         # Settings rows: spinner, slider, toggle
│   │   │   ├── KzSettingsLibrary.h       # GameUserSettings wrappers
│   │   │   ├── KzPromptWidget.h
│   │   │   ├── KzSplashWidget.h / KzSplashPage.h
│   │   │   ├── KzWidgetSwitcher.h / KzSwitcherPage.h
│   │   │   ├── KzHUD.h                   # Screen layers, hidden layers and pause, per player and map
│   │   │   ├── KzInputDeviceListener.h
│   │   │   └── KzUIFunctionLibrary.h
│   │   └── Private/                      # Implementations + FKzUIInputPreprocessor
│   ├── KzUIUncooked/             # K2 nodes (Switch on Option)
│   └── KzUIEditor/               # Factories and details customizations
├── KzUI.uplugin
├── LICENSE                       # MIT
└── README.md
```

---

## Related Projects

- **[KzLib](https://github.com/kirzo/KzLib)**: utility library from the same family. Its assets share the *KzLib* category of the Content Browser with KzUI's, but KzUI does not need it.
- **[ScriptableFramework](https://github.com/kirzo/ScriptableFramework)**: data-driven gameplay framework from the same family.

---

## Contributing

Contributions are welcome! If you'd like to help:

1. Fork the repository.
2. Create a feature branch: `git checkout -b feature/my-feature`.
3. Commit with clear messages and follow the existing code style (Unreal/Epic C++ conventions).
4. Open a Pull Request describing **what** changed and **why**.

For larger changes please open an issue first so we can align on direction before you invest time in the implementation.

---

## License

KzUI is released under the **MIT License**. See [LICENSE](LICENSE) for the full text.

You are free to use it in commercial and non-commercial projects.

---

## Author

Built and maintained by **[Kirzo](https://kirzo.dev/)**.

- 🌐 Website: [kirzo.dev](https://kirzo.dev/)
- 🐙 GitHub: [@kirzo](https://github.com/kirzo)

If KzUI helps your project, consider giving the repository a ⭐. It really helps visibility.