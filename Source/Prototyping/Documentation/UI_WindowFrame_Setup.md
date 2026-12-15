# UI WindowFrame — reusable window base (S01)

Single source of truth for all popup windows. Content never redraws
frame / close / drag — it fills Top / Content / Bottom slots.

## Files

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
  world hooks in `WorldContexts.cpp`). Stack + `Register/Unregister/BringToFront/HasAnyOpen/HasModalOpen/GetTopWindow`.
- Frame windows (all inherit the base now): Inventory, VendorShop, Trade,
  Dialogue, Equipment, RepairShop, SkillShop, Titles, Reputation, EmoteList,
  Bestiary, BestiaryEntry, QuestJournal, PlayerStats, AvailableSkills,
  HarvestLoot, PlayerInspect, Settings, MessageBox.
- Deleted legacy: `FocusableWindowWidget.*`, `Utils/NetCore/WindowVisibilityRule.h`
  (+ old `MMO.UI.WindowVisibility` spec), per-window drag dupes
  (`bDragging/DragOffset/UpdateWindowDragPosition/Close_Button/DragHandle`),
  `UIManager` `b*Visible` flags + `BuildVisibilityMask` (cursor/modal/hover
  now read the live `WindowManager` stack + widget visibility).

## Behavior by kind (from `FWindowFrameRule`)

- `Modal`: blocks world, Esc closes, draggable, fixed size.
  (Dialogue, Trade, HarvestLoot, MessageBox)
- `Modeless`: draggable, resizable via `ResizeHandle`, toggled by its own key.
  (everything else incl. Inventory, VendorShop, Equipment, Stats, Journal)
- `Popup`: no X button, closes on Esc / focus loss, not draggable.
- `Screen`: centered, blocks world. Drag/resize off by default, opt-in per
  window via `bOverrideBehavior` (Settings drags). (Settings)

## Z-order + placement (manager owns both)

- Click raises: `BringToFront` + deferred host re-add rewrite viewport
  `ZOrder` in ONE shared order for every kind (stack order = visual order:
  `ZOrderBase` 100 + position, pinned `bAlwaysOnTop` windows `ZPinnedBase`
  500 + position — designer opt-in per window, editor checkbox). Any window
  can be raised above or sunk below any other by click/show order. Kinds
  still own behavior only (Esc, dim, drag, world blocking), never Z.
  New windows register on top.
- First show places: `DefaultPlacement` (Center default, e.g. Inventory =
  BottomRight + `PlacementMargin` 100) then `FindCascadeStep` shifts down-right
  by 32px per occupied rect (`RectsOverlap`), clamped on-screen. The placement
  runs centrally in `UWindowFrameWidget::Raise()` on first show (guarded by
  `bPlacementDone`) — never in `NativeConstruct`, where pre-built windows are
  still hidden in a burst and the cascade sees no neighbours (step=0 for all).
  User drags afterwards are never overridden. No per-window position math.
- Dim is opt-in: `bDimBackground` (default off) + `DimOpacity` multiply the
  theme `DimColor` alpha (`ApplyDimOpacity`). The manager owns one shared
  fullscreen dim shown one Z below the topmost flagged window (`RefreshDim`
  on focus/close/register/show/hide). Enable per window in Class Defaults.

## Editor setup (manual, once — style in 1 place)

1. Create folder `Content/UI/Theme`, DataAsset `DA_WindowTheme_Main` (class `WindowTheme`).
   Set `BackgroundBrush` image + margin (9-slice), tints, `HeaderHeight=36`, pads.
2. Create `Content/Blueprints/UI/Window/WBP_WindowFrame` (parent `WindowFrameWidget`).
   Layout: `FrameSizeBox > FrameBorder > VerticalBox[ HeaderDragArea[ TitleText + CloseButton ], TopSlot, ContentSlot(ScrollBox), BottomSlot, ResizeHandle(bottom-right) ]`.
   Assign `Theme = DA_WindowTheme_Main`. Compile — canvas shows themed frame immediately.
3. Per window (all already reparented in C++; BP must match):
   reparent `WBP_*` to `WBP_WindowFrame` (or set parent class to the matching
   `U*Widget`), bind the frame parts from step 2, move catalogue/grid/list
   content into `ContentSlot`, tabs/search into `TopSlot`, confirm buttons into
   `BottomSlot`, set `WindowTitle, SizePreset, DefaultPlacement` in Details
   (`WindowId`/`WindowKind` are code-owned and read-only there),
   delete legacy `Close_Button/DragHandle/InventoryTitle` widgets.
   Per-instance tweaks only; style stays in the DataAsset.
4. Registration is automatic (`NativeConstruct` → `WindowManager->RegisterWindow`).
