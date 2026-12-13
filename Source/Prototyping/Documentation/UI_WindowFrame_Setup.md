# UI WindowFrame — reusable window base (S01)

Single source of truth for all popup windows. Content never redraws
frame / close / drag — it fills Top / Content / Bottom slots.

## Files (slice 1, additive — legacy untouched)

- `Public/Utils/NetCore/WindowFrameRule.h` — pure predicates:
  `EWindowKind (Modal/Modeless/Popup/Screen)`, `EWindowSizePreset`,
  `FWindowFrameRule::IsModal/BlocksWorldInteraction/ClosesOnEsc/IsDraggable/HasDimBackground/DefaultSizeFor/DimOpacityFor`.
  Pinned by `MMO.UI.WindowFrame`.
- `Public/UI/Window/WindowTheme.h` — `UWindowTheme : UDataAsset`.
  One instance `Content/UI/Theme/DA_WindowTheme_Main` (create in editor).
  Background 9-slice, tints, corner, pads S/M/L, dim color.
- `Public/UI/Window/WindowFrameWidget.h` — `UWindowFrameWidget : UUserWidget`.
  Binds: `FrameBorder, TitleText, CloseButton, TopSlot/ContentSlot/BottomSlot (UNamedSlot), FrameSizeBox, HeaderDragArea, ResizeHandle?`.
  Props: `WindowId, WindowKind, SizePreset/CustomSize, MinSize, WindowTitle, Theme, bShowHeader/Top/Bottom, bOverrideBehavior + bClosable/bDraggable/bResizable`.
  `ApplyTheme()` runs in `NativePreConstruct` (designer) + `NativeConstruct` (game).
- `Public/UI/Window/WindowManager.h` — `UWindowManager : UActorComponent`,
  owned by `UMyGameInstance` (`WindowManager = NewObject<UWindowManager>` in `Boot.cpp`,
  world hooks in `WorldContexts.cpp`). Stack + `BringToFront/HasAnyOpen/HasModalOpen/GetTopWindow`.

## Editor setup (manual, once)

1. Create folder `Content/UI/Theme`, DataAsset `DA_WindowTheme_Main` (class `WindowTheme`).
   Set `BackgroundBrush` image + margin (9-slice), tints, `HeaderHeight=36`, pads.
2. Create `Content/Blueprints/UI/Window/WBP_WindowFrame` (parent `WindowFrameWidget`).
   Layout: `FrameSizeBox > FrameBorder > VerticalBox[ HeaderDragArea[ TitleText + CloseButton ], TopSlot, ContentSlot(ScrollBox), BottomSlot, ResizeHandle(bottom-right) ]`.
   Assign `Theme = DA_WindowTheme_Main`. Compile — canvas shows themed frame immediately.
3. Content window: new BP with parent `WBP_WindowFrame` (or reparent existing),
   fill `ContentSlot` with your grid/list, set `WindowId, WindowKind, SizePreset, WindowTitle`.
   Per-instance tweaks only; style stays in the DataAsset.
4. At runtime the widget registers in `WindowManager` (slice 2 wires auto-register;
   slice 1: call `GetGameInstance()->GetWindowManager()->RegisterWindow(this)` in BP Construct
   if you smoke-test early).

## Behavior by kind (from `FWindowFrameRule`)

- `Modal`: dim, blocks world, Esc closes, draggable, fixed size.
- `Modeless`: no dim, draggable, resizable via `ResizeHandle`, toggled by its own key.
- `Popup`: no X button, closes on Esc / focus loss, not draggable.
- `Screen`: centered, blocks world, dim 0.7, not draggable/resizable.

## Migration (next slices, legacy removal)

1. Slice 2 VendorShop pilot: reparent to frame base, grids to `ContentSlot`.
   VendorShop code done (frame owns close/drag/resize/focus); BP rework manual.
2. Inventory + rest the same way, then delete `FocusableWindowWidget.*`,
   `WindowVisibilityRule.h` + old spec, `b*Visible` flags in `UIManager`.
3. `UIManager::HasModalWindowOpen/HasUIWindowOpen` delegate to `WindowManager`.
