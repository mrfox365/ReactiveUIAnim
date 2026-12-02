# ReactiveUIAnim — Procedural UI Animation Plugin for Unreal Engine 5.8

**ReactiveUIAnim** is a plug-and-play C++ plugin for **Unreal Engine 5.8** designed for responsive, interruptible procedural UI animations — from everyday buttons, borders, dropdowns, and modals to continuous multithreaded background simulations like a live interactive star-map network.

Built around an **Always-Forward** interpolation core with automatic reflection parameter discovery, L1-cached curve LUTs, live **HotSwap** mid-flight parameter updates, a **Theme DataAsset** styling system, and a native **UMG Designer Timeline Animator**.

---

## Key Features

### Dual-Mode Multithreaded Core (`UUIAnimSubsystem`)
- **Timeline Mode (`FUIAnimEngine`)** — Always-Forward `[0..1]` curve transitions with zero-snap reversal, **HotSwap** (change colors, targets, duration, or curves mid-animation without restarting), and automatic reflection discovery of `FUIAnimParamBase` fields (`FUIAnimFloat`, `FUIAnimLinearColor`, `FUIAnimVector2D`, `FUIAnimWidgetTransform`).
- **Continuous Simulation Mode (`FUIAnimSimulationController`)** — Infinite `DeltaTime`-driven procedural simulations (such as `Anim Star Network`) sharing the same `UUIAnimSubsystem` tick pipeline with `Play / Pause / Reseed / Speed` controls.
- **Adaptive Multithreading** — Dispatches mathematical evaluation across Worker Threads via `ParallelFor` once active animations exceed `ParallelEvaluationThreshold` (configurable in Project Settings), then applies visuals synchronously on the Game Thread using GC-safe `TWeakObjectPtr` entries.
- **L1-Cached Curve LUT (`FUIAnimCurveLUT`)** — Bakes `UCurveFloat` assets into a 64-sample (256-byte) lookup table with sub-segment re-baking for thread-safe, zero-`UObject` evaluation.
- **Smart Hover Occlusion (`bBlockParentHover`)** — Prevents nested child hover widgets from leaving parent containers stuck in a hovered state, with automatic cleanup on destroy or disable.

### Global Theme System (`UUIAnimThemeDataAsset`)
- Assign a project-wide `Default Theme` in **Edit → Project Settings → Plugins → Reactive UI Animation**.
- Switch any widget between **Project Default Theme**, **Theme Preset Asset** (e.g., `DA_Theme_Danger`, `DA_Theme_Secondary`), or **Custom (Local Override)** directly from the top `Active Theme` row in Details.
- Switching from a Theme to **Custom (Local Override)** automatically snapshots all current Theme values into the widget's local config.
- Editing any property in a Theme DataAsset updates all open UMG Designer widgets live.

### Native UMG Designer Tooling (`ReactiveUIAnimEditor`)
- **Reactive UI Animator Tab** — Dockable Slate panel with interactive curve graph, live playhead, timeline scrubber, Loop & Ping-Pong toggles, and embedded Details with live HotSwap preview.
- **3-Mode Live Designer Hover** — Test hover animations directly inside the UMG Designer viewport without launching PIE (`Disabled`, `Per-Widget Opt-In`, or `All Widgets`).
- **Material Size Subsystem (`UAnimMaterialSizeSubsystem`)** — Automatically feeds `WidgetSize_X` and `WidgetSize_Y` into UI Dynamic Material Instances in both Runtime and UMG Designer.

---

## Included Widgets (`Reactive UI` Palette Category)

| Widget | C++ Class | Description |
| :--- | :--- | :--- |
| **Anim Border** | `UUIAnimBorderWidget` | Procedural animated `UBorder` with fill color, outline color, thickness, corner radii, and live HotSwap. |
| **Anim Content** | `UAnimContentWidget` | Multi-child transparent `UOverlay` container that smoothly animates content tint & opacity. |
| **Anim Transform** | `UAnimTransformWidget` | Multi-child `UOverlay` container animating `FWidgetTransform` (translation, scale, shear, angle) and opacity. |
| **Anim Material Effect** | `UAnimMaterialEffectWidget` | `UImage` wrapper animating any scalar material parameter with automatic `WidgetSize_X`/`WidgetSize_Y` updates. |
| **Anim Transition Box** | `UAnimTransitionBoxWidget` | Multi-child animated switcher (`SetActiveWidgetIndex`) with concurrent mid-flight tracks, `ClipToBounds`, and 4-side pixel gradient edge fade (`M_UI_EdgeFade`). |
| **Anim Button** | `UAnimButtonWidget` | Single-widget animated button combining rounded background/outline, content tint, hover scale, optional material effect, and smooth animated `Disabled` state. |
| **Anim Dropdown** | `UAnimDropdownWidget` | Collapsible accordion container with custom arrow icon brush, full header typography settings, configurable header-body spacing, auto-measured height, and automatic `Disabled` state when empty. |
| **Anim Modal Base** | `UAnimModalBase` | Base `UUserWidget` for modal dialogs with built-in full-screen `SBackgroundBlur` + dimming presets (`VeryLight`..`VeryHigh`, `Custom`), Escape & click-outside closing, and full visibility in UMG Designer. |
| **Anim Star Network** | `UAnimStarNetworkWidget` | Continuous procedural constellation / star-map background rendered in 2 batched Slate `MakeCustomVerts` draw calls, featuring Stratified Jittered Grid + Overscan, 2D Curl Noise flow field, momentum-weighted cell steering, soft repulsion + orbital swirl, switchable `DistanceKNearest` / `GabrielPlanar` (zero-crossing) topology, 2.5D depth layers, and 4 mouse "starship" modes. |

---

## Installation

1. Clone or copy this repository into your Unreal Engine 5.8 C++ project's `Plugins/` folder:
   ```text
   YourProject/
     Plugins/
       ReactiveUIAnim/
         ReactiveUIAnim.uplugin
         Source/
         Content/
   ```
2. Right-click your `.uproject` file and select **Generate Visual Studio project files**.
3. Open your solution in Visual Studio (`Development Editor` / `Win64`) and build the project.
4. Launch the Unreal Editor and confirm **Reactive UI Animation** is enabled under **Edit → Plugins → User Interface**.

---

## Quick Start

### Using Widgets in UMG
1. Open any Widget Blueprint and expand the **Reactive UI** category in the **Palette**.
2. Drag any widget (e.g., `Anim Button`, `Anim Dropdown`, `Anim Transition Box`, or `Anim Star Network`) into your hierarchy.
3. Use the **Preview Playback** controls and **Timeline Scrub** (or **Simulation Preview** for `Anim Star Network`) right at the top of the **Details** panel, or click **Open Animator** to dock the full curve timeline editor.

### Setting Up a Project Theme
1. In the Content Browser, right-click → **Miscellaneous → Data Asset** → choose **`UIAnimThemeDataAsset`** (e.g., `DA_GameUITheme`).
2. Open **Edit → Project Settings → Plugins → Reactive UI Animation** and assign `DA_GameUITheme` to **Default Theme**.
3. All widgets using `Project Default Theme` will inherit your colors, fonts, icons, and animation timings immediately and update live as you edit the DataAsset.

### Blueprint Control Library (`UUIAnimBlueprintLibrary`)
Any widget implementing `IUIAnimPlayableInterface` can be controlled from Blueprints using:
- `PlayUIAnim`, `PauseUIAnim`, `ReverseUIAnim`, `ForceUIAnim`, `ResetAndPlayUIAnimForward`, `SnapUIAnimToState`
- `HotSwapUIAnim` (`KeepRemainingTime`, `ProportionalToTimeline`, `FullDuration`, `CustomDuration`)
- `UpdateUIAnimBaseConfig`
- Pure state getters: `GetUIAnimAlpha`, `GetUIAnimLogicalTimelinePos`, `GetUIAnimIsPlaying`, `GetUIAnimDirection`, `GetUIAnimIsForced`

---

## Requirements

- **Unreal Engine:** 5.8 (C++ project)
- **Compiler:** Visual Studio 2022 (Windows `Win64`)
- **External Dependencies:** None (uses standard UE modules only: `Core`, `CoreUObject`, `Engine`, `DeveloperSettings`, `UMG`, `Slate`, `SlateCore`, `InputCore`).

---

## License

Released under the **MIT License**. See `LICENSE` for details.
