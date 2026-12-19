# DegMill Architecture - 05. UI & Dual-Viewport System

## 1. Dual-Viewport Architecture Overview

DegMill features a dual-viewport workspace system:

| Viewport | Technology | Primary Purpose |
| :--- | :--- | :--- |
| **Viewport2D** | Qt QPainter / Canvas | Vector CAD editing, node manipulation, 2D toolpath verification & tool diameter footprint. |
| **Viewport3D** | OpenGL 3.3+ Core Profile | 3D relief inspection, full 3D rapid/cut trajectories, physical tool animation & Dexel 3D solid simulation. |

## 2. 2D Viewport Engine (`Viewport2D`)

- **Coordinate System Transformation:**
  - `worldToScreen(Point2D)` and `screenToWorld(QPointF)` handle zoom scale, panning offsets, and Y-axis flip (Cartesian Y-up to Screen Y-down).
- **CAD Vector Rendering:**
  - Distinct node glyphs: smooth Bézier nodes rendered as hollow circles, sharp CAD vertices as solid squares.
  - Segment selection highlights, bounding box handles, and vector direction arrows.
- **Two-Pass Toolpath Visualization:**
  - **Pass 1 (Lamp 2 - Tool Footprint Sweep):**
    - Rendered first with translucent antique gold (`#c5a059`, alpha 75-105).
    - Uses `QPainterPathStroker` with `Qt::RoundJoin` and `Qt::RoundCap` to show exact tool cut width.
  - **Pass 2 (Lamp 1 - Nominal Centerline):**
    - Rendered on top as crisp 1.0px cosmetic lines (crimson `#750000` / `#c70000`).
    - Yellow dots (`#ffd600`) for plunge points. Rapid moves ($G0$) are omitted in 2D to prevent clutter.
    - **Continuous Arc Drawing Invariant:** Arcs are deduplicated at the whole-arc level (`arcKey`), guaranteeing all angular subsegments render smoothly without gaps or cut lines.
    - **2D Toolpath Direction Arrows:** Periodic arrowheads along feed cuts are toggled via `Viewport2D::setShowToolpathDirectionArrows(bool)` (default `true`, connected to `Toolpaths -> Toolpath Drawing -> Show Toolpath Direction Arrows`); `Viewport3D` remains free of direction arrows.
- **2D Active Relief Depth Map Preview (`Relief Preview`):**
  - `Viewport2D::setReliefDepthMap()` converts the active visible `ReliefLayer` (`HeightfieldMatrix`) into `QImage::Format_ARGB32_Premultiplied` (Y-flipped `srcY = h - 1 - y`) with transparent `|Z| <= 1e-5 mm` zero level and Legacy .art / Reference 2.5D Brown→Gold→LightGold directional shading (`#6E4218`→`#C88A24`→`#F2D27A`), rendered inside `drawStock()` before borders/vectors/axes and controlled by the 2D toolbar toggle and opacity slider (`0%`–`100%`).

## 3. 3D Viewport Engine (`Viewport3D`)

- **OpenGL 3.3+ Pipeline & Shaders:**
  - Vertex & Fragment GLSL shaders implementing Blinn-Phong lighting model (ambient, diffuse, specular).
  - Color materials for stock block (wood, metal, plastic) with configurable glossiness and specular highlights.
- **ArcBall Orbital Camera:**
  - Pan: Middle-click drag.
  - Orbit / Rotate: Right-click drag (spherical quaternion pitch/yaw rotation).
  - Zoom: Mouse scroll wheel with smooth zoom interpolation.
  - Standard view presets: Top (Isometric), Front, Right, Bottom, Reset Camera.
- **3D Toolpath Visualization:**
  - Rapid moves ($G0$): Cyan dashed lines with safe Z clearance planes.
  - Cutting feeds ($G1, G2, G3$): Solid red lines.
  - Vertical Plunges vs. Ramps: Pure vertical plunges render in Yellow (`#ffd600`), while inclined/helical ramp entries render in Emerald Green (`#00d973`, excluding continuous `Relief3D`/`VCarve` descents).
  - Real-time spindle cutter model with spinning orientation during playback.

## 4. UI Dock System & Property Isolation

- **ToolpathDock (`src/ui/ToolpathDock.hpp`):**
  - Hierarchical tree displaying toolpaths, tool definitions, cut depths, and estimated cycle times.
  - Visibility toggles for Lamp 1 (centerline) and Lamp 2 (footprint).
- **Edit Trigger Invariant:**
  - Item tree uses `QAbstractItemView::NoEditTriggers` to prevent focus collisions between tree item renaming and double-click parameter dialog invocation.

## 5. Toolpath Settings & Relief Docks Architecture

- **ToolpathSettingsDock Lifecycle & Collision Invariant:**
  - Calculating a toolpath auto-transitions the settings dock into `Update Now` mode and selects the resulting toolpath in the tree.
  - Editing the name in `m_txtName` dynamically changes the action button back to `Calculate Now`.
  - Naming collisions are resolved via sequential suffixes (`getUniqueToolpathName`), locking the dock onto the created toolpath in `Update Now` mode to prevent duplicate accumulation.
- **Relief Layers & Direct Paste Architecture:**
  - New projects initialize with 1 Front layer and 1 Back layer (`Relief Layer 1`).
  - Active side selection auto-aligns active layer index, preventing cross-side targeting.
  - 3D Model paste writes directly to the active layer, busts composite cache (`invalidateComposite()`), and forces immediate 3D/2D viewport update.
  - `Shift+Delete` invokes `ReliefStack::resetActiveLayer()` to zero only the active layer's heightfield while preserving all other layers and `Ctrl+Z` Undo; origin/stock updates propagate through `MainWindow::applyStockMaterialSync()` to `Viewport3D`, rulers, docks, and any open `Paste3DModelDialog`.

## 6. Dual-Theme Presentation Architecture (Light & Dark)

- **Dock & Card Surface Invariants:**
  - **Dark Mode:** Docks and containers use `#18181B`, cards use `#18181B` with 3px `#D97724` left accent, inputs `#101013`.
  - **Light Mode:** Docks use pure white `#FFFFFF`, cards use `#FAFAFA` with `#CBD5E1` border and 3px `#D97724` left accent, inputs `#FFFFFF`. Buttons use transparent rest, `#EEEEEE` hover and checked states (`border: none`).
- **Toolbars & Chrome Integration:**
  - Context toolbars switch between `#212124` (Dark) and `#FFFFFF` (Light) with `#CBD5E1` border.
  - View tabs (`m_viewTabBar`) and dock tabs (`m_leftPrimaryTabs`, `m_rightTabs`) dynamically apply light stylesheets with active tab `#FFFFFF` and amber `#D97724` indicator.
  - Toolpath tree (`m_treeWidget`) alternates between `#18181B` and `#FAFAFA` with full theme propagation across all dock child widgets via `updateTheme(bool isLight)`.

## 7. Interactive Tree Headers & Layer Ergonomics Architecture

- **Interactive Header Standardization:**
  - Tree headers in `ToolpathDock`, `VectorLayersDock`, and `ReliefLayersDock` enforce clickable sections (`setSectionsClickable(true)`), pointing hand cursors (`Qt::PointingHandCursor`), and dynamic `:hover` / `:pressed` feedback across Dark and Light themes.
- **VectorLayersDock Header Interactivity:**
  - Column 0 (`Vis`): Master all-or-none toggle for vector layers. Inverts visibility across the entire layer stack and emits `layersModified`, seamlessly syncing Viewport2D, Viewport3D, and pushing undo snapshots.
  - Column 3 (`Layer Name`): Bidirectional sorting (A-Z / Z-A) with persistent sort indicator (`m_sortOrder`). Tracks active layer identity through the sort and restores index.
  - Moving layers manually (`Move Up` / `Move Down`) invalidates `m_hasSorted` and clears the indicator.
- **ReliefLayersDock Header Interactivity:**
  - Column 1 (`Vis`): Master all-or-none toggle for the active side relief layers with full `pushReliefUndo` registration and composite invalidation.
  - Mathematical Stack Preservation: Sorting on column 0 (`Layer Name`) is explicitly prevented to protect the constructive modeling hierarchy of `ReliefStack`.

## 8. Instant Theme Switching Architecture (< 50ms)

- **Persistent In-Memory Icon Caching (`ThemeIcon`):**
  - Rasterized light theme vector icons are cached in-memory (`s_lightIconCache`) and retained permanently across theme toggles via a non-destructive `clearCache()`.
  - All canonical icon sizes (`{16, 20, 24, 28, 30, 32, 40, 48, 60}`) are retained to guarantee pristine rendering across menus, toolbars, and context bars.
- **Single-Pass Stylesheet Application (`MainWindow::applyTheme`):**
  - All child components (`QTabBar`, `QTabWidget#leftPrimaryTabs`, `QTabWidget#rightTabs`, `QSplitter`, `#ResponsiveToolGrid QToolButton`, status bar labels, `#btnSnap`) are styled directly in `MainWindow::darkStyleSheet()` and `MainWindow::lightStyleSheet()`.
  - The unified stylesheet is applied in a single pass via `this->setStyleSheet(sheet)` on `MainWindow`, completely eliminating the multi-second global `qApp->setStyleSheet` and redundant child splitter/tab inline cascades.
- **In-Memory Tool Button Refresh:**
  - `ResponsiveToolGrid::updateTheme` only swaps cached `QIcon` handles in $O(1)$ memory, relying on `#ResponsiveToolGrid QToolButton` (`objectName` + `setAutoRaise(true)`) for unified `:hover`, `:pressed`, `:checked`, and `:disabled` feedback matching `m_contextToolBar`.

## 9. Crossing Selection, Bimodal Context Menus & Dialog Theme Architecture (Phases 77-78)

- **Boundary-Exact Crossing Selection (`Viewport2D`):**
  - Right-to-left crossing selection (`polylineIntersectsSelectionBox`) tests vertex containment inside the drag box and edge/segment intersection (line, arc, Bézier) against the 4 box sides, without polygon interior fill fallback (`containsPoint`), preventing accidental selection when dragging inside large closed vectors.
- **Centralized Bimodal Menus & Dialog Inheritance (`Viewport2D`, `RulerWidget`, `MainWindow`):**
  - `Viewport2D::contextMenuStyleSheet(bool isLight)` provides canonical Dark (`#18181B`) and Light (`#FFFFFF`) context menus across `Viewport2D` and `RulerWidget` synced via `CanvasContainer::setTheme`.
  - Global `MainWindow::darkStyleSheet()` and `lightStyleSheet()` define unified `:disabled`, `QSlider`, `QFrame#OriginFrame`, and `QComboBox QAbstractItemView` styles, allowing `ModelSizeDialog`, `ModelPositionDialog`, `MaterialSetupDialog`, `ToolEditorDialog`, `LegacyArtImportDialog`, and `ToolpathSummaryDialog` to adapt cleanly across Light and Dark themes.

## 10. Standardized CAM 3D Icons, Physical Tool SVGs & Bridge Controls (Phase 79)

- **Coherent 3D Toolpaths (`ToolpathDock` & `MainWindow` Menu):**
  - `create3DToolpathsCard()` and `CAM > New 3D Toolpath` follow the strict sequence `3D Machine Relief` (`3dtp_relief.svg`) → `3D Z-Level Roughing` (`3dtp_roughing.svg`) → `3D Feature Machining` (`3dtp_feature.svg`), with `3D Toolpath Wizard` retired.
- **Strategy Parent vs. Physical Cutter Child (`ToolpathDock` & `ToolDatabaseDialog`):**
  - Strategy rows render strategy SVGs; indented tool sub-items and `ToolDatabaseDialog` render physical cutter geometries (`tool_*.svg`) via `ThemeIcon`.
- **Dynamic Bimodal Bridge Icons (`ToolpathSettingsDock`):**
  - Holding-tab UI labels and `Edit Bridges` dynamically re-render `bridge_*.svg` assets on `updateTheme(bool isLight)` and `updateHoldingTabsUIState()`.

## 11. Stage 0 Interaction, View Links, Portable Layout & Form Tool Dialog (`0A`–`0F`)

- **Navigation, Menus & Recents:** Unified `recentProjects` (`QSettings("DegMill", "DegMill")`), exclusive `Ctrl+Y` Redo, deduplicated menus, and `Show()` synchronization on `Window` dock toggles.
- **Line-Exclusive Selection, Center Snap & Multi-Vector `Node Editing (N)` (`Viewport2D`):**
  - `Select` and `Transform` restrict selection/dragging to contour strokes and vertices (never BoundingBox interior/center); drag translations snap pointer and `initialBbox.center()` to guidelines/axes/origin with `#D97724` snap markers.
  - `Node Editing (N)` supports `Shift+click` multi-vector selection, synchronized multi-vector vertex/handle drag with single Undo, plain-click vector isolation, and empty-click deselection keeping `N` active.
- **Bidirectional View Links, Model Invert Z, Direction Arrows & Layout (`MainWindow` / `Viewport3D` / `WorkspaceLayout`):**
  - Synchronizes `View` actions ↔ 2D/3D toolbar toggles via `QSignalBlocker` + `QPointer<QAction>`, adds `Model -> Invert Model Z` across all `Front`/`Back` relief layers (`ActionDomain::WholeModel`), `View -> Save 3D View Image...`, `Viewport3D` feed direction chevrons (`#f28c1f`), and `WorkspaceLayoutData` JSON Save/Load/Reset.
- **`Roundover` & `Custom Form Tool` UI (`ToolDatabaseDialog`, `ToolEditorDialog`, `FormToolDialog`, `ToolpathSettingsDock`):**
  - `ToolDatabaseDialog` organizes `Roundover` and `Form Tools` folders; `ToolEditorDialog` preserves `FormTool` geometry read-only while allowing feeds/speeds/notes edits; `FormToolDialog` (`Toolpaths -> Create Custom Form Tool...`) validates a single open right half-profile with live revolved `QPainter` preview across Dark and Light themes.

## 12. 2D Reference Bitmap Infrastructure, Realign Pivot & Interactive Vectorization (Stages 1 & 2)

- **`BitmapLayersDock` & `BitmapImportDialog`:**
  - Registered as 3rd right tab (`Vector Layers`, `Relief Layers`, `Bitmap Layers`) with streamlined 6-button top stack (`Import`, `Paste`, `Duplicate`, `Delete`, `Up`, `Down`) and tree columns `Vis | Lock | Layer Name | Size`.
  - `BitmapImportDialog` inspects physical DPI (`dotsPerMeterX/Y`) vs `72/96 DPI` defaults for 1:1 physical scanner sizing (pre-selected when detected), proportional Fit-to-Model, or Custom DPI override across both `QFileDialog` import and Clipboard paste (`QClipboard` image + local URL fallback).
  - Independent per-layer `Contrast` (washout to `#FFFFFF`) and `Opacity` (alpha overlay) sliders plus `X/Y/W/H`, `Rot (°)` with configurable `Step (°)` box, `↺/↻ 90°`, and `Reset Pivot`.
- **Individual Lock/Unlock & Movable Rotation Pivot (`Viewport2D`):**
  - Outside `TransformBitmap`, bitmaps remain background-locked. Clicking a row's padlock unlocks that sheet (`CanvasTool::TransformBitmap`); multiple unlocked sheets support direct 1-click canvas switching, and `Esc`/right-click/tool switches re-lock padlocks.
  - Supports magnetic snap translation, rotated-axis 8-handle scaling, exterior corner rotation, and a free-drag cyan rotation pivot crosshair (`#00E5FF`, double-click resets to center) respected by both canvas corner rotation and numeric `Rot (°)` / `±90°` controls.
- **`Vectorize Bitmap` Panel (`ToolSettingsDock` & `Viewport2D`):**
  - Implements `ActivePanel::VectorizeBitmap` matching `docs/previews/bitmap_layers_vectorize_preview.html` in Dark & Light modes, offering **Active Bitmap Layer** or **All Visible Layers (Merged via `CompositionMode_Darken`)**, `Black & White` (`Auto Otsu` / `Threshold`), `Reduce Colors` (`2..16` clickable RGB swatches), `Speckle`/`Smooth`/`Corners`, live dashed canvas preview (`drawVectorizePreview`), and `Create Vectors` committing clean CAD contours onto the active vector layer with Undo/Redo.

## 13. CNC Halftone Panel, Live 2D Preview & Dense Toolpath Batching (Stage 3.5B)

- **Entry Points & Dock Integration (`BitmapLayersDock`, `ToolpathDock`, `MainWindow`):**
  - Exposed via `BitmapLayersDock` (`Halftone...` full-width action below `Vectorize...` and `To Relief...`), `&Bitmap -> CNC Halftone...`, and `&Toolpaths -> New 2D Toolpath -> CNC Halftone...`, using `:/icons/icons/bitmap/bitmap-halftone.svg` across buttons, menus, and `ToolpathDock` strategy rows.
  - `MainWindow::onEditToolpath()` opens `ActivePanel::Halftone` preloaded with the toolpath's persisted `extraParamsJson["halftone"]` configuration and tool ID; `onRecalculateSelectedToolpath()` and `onBatchCalculateToolpaths()` pass `&m_document.bitmapLayers()` and `activeBitmapLayerIndex()` into `CamEngine::recalculateToolpath()`.
- **Halftone Panel (`ToolSettingsDock` `ActivePanel::Halftone`):**
  - Implements the contractual Dark (`#18181B`) and Light (`#FFFFFF`) card layout (`docs/previews/halftone_engine_preview.html`) with explicit `:disabled` contrast styling (`QLineEdit:disabled` included) for `Grid Dots`, `Staggered Dots`, `Linear Grooves`, and `Sine Wave`, closed vector boundary clipping, `VBit`/`Engraving` selector showing Angle & `Tip Diameter`, auto-populated editable `Stepdown`, `Feed Rate`, `Plunge Rate`, and `Spindle Speed (RPM)` overrides (restored on `loadFromHalftoneToolpath()`), configurable `Safe Z` & `Max Cut Depth`, `Modulate Z Depth`, `Respect Tool Stepdown`, and live estimate readout.
  - `MainWindow::executeHalftone()` delegates composite bitmap resolution through `geometry::HalftoneEngine::resolveSourceBitmap()` and registers universal Undo/Redo (`m_viewport2D->pushUndoState()` for vectors, `pushToolpathUndo()` for toolpaths).
- **2D Preview & Dense Rendering (`Viewport2D`):**
  - `drawHalftonePreview()` renders `#D97724` preview geometry (up to `50,000` dots / `1,500` lines batched via `QPainterPath` and `QPainter::drawPoints`), cleared on `Esc`.
  - `drawToolpaths2D()` batches `ToolpathStrategy::Halftone` cutting moves into one `QPainterPath`, renders 100% of plunge dots via a single `QPainter::drawPoints()` (`Qt::RoundCap`, zero truncation cap), suppresses arrows on vertical plunges, uses `220 px` arrow spacing, and renders analytical conical V-Bit footprints for dots.

## 14. Shape Editor (F12), 3D Focus & Non-Destructive Preview Highlight (Stage 4B)

- **Entry Points & `3D View` Auto-Focus (`MainWindow`, `Viewport2D`, `AssistantDock`):**
  - Opened via `Relief -> Create -> Shape Editor... (F12)`, `AssistantAction::ShapeEditor`, or `Select`-mode double-click on non-text closed vectors (`Viewport2D::closedVectorDoubleClicked`, gated by `QSettings` `ui/doubleClickOpensShapeEditor`, default `true`).
  - Automatically switches `Tabbed` layout to `3D View` (`setViewCurrentIndex(1)`) while preserving `SideBySide` if already active, refreshes live preview on `Viewport2D::selectionChanged`, and cancels cleanly on `Close` / `Esc`.
- **Fully Parameterized Panel (`ToolSettingsDock` `ActivePanel::ShapeEditor`):**
  - Built to `docs/previews/shape_editor_preview.html` in Dark & Light themes with explicit `:disabled` styling across 3 cards (`TARGET & SHAPE PROFILE`, `SHAPE PARAMETERS`, `HEIGHT LIMIT & COMBINE MODE`): `Dome`/`Pyramid`/`Cone`/`Flat` SVG buttons, `Angle`, `Cone Height`, `Start Height`, `Draft Angle`, `Auto Radius`, `Auto Apex X/Y`, `No Limit`/`Limit To`/`Scale To` + `Limit Height`, 6 `BlendMode` buttons, `85 ms` debounced `Live Preview 3D`, and `Apply` / `Reset` / `Close`.
  - Clicking `Apply` records 1 `"Shape Editor"` Undo step, keeps the panel open for sequential vector modeling without double-previewing, reuses ready GPU buffers via `Viewport3D::commitPreviewHighlight()` (switching preview regions from `Paste 3D` silver-blue tint back to solid material in place), and defers `Viewport2D::setReliefDepthMap()` until 2D becomes visible.

## 15. Extrude Relief, Two-Rail Sweep & Universal `Esc`/`Close` -> `Assistant` (Stage 5)

- **Panels (`ToolSettingsDock` `ActivePanel::ExtrudeRelief`, `ActivePanel::TwoRailSweep`):**
  - Built to `docs/previews/extrude_tworail_preview.html` in Dark & Light modes using `#SlotCard` / `#SlotStatusPill` status indicators, closed-vector rejection on open profile/section slots, `Reset` full slot/section clearing, and `:disabled` styling (`Auto-Align Closed Seam` / `Seam Shift` disabled on open rails).
  - `TwoRailSweep` includes `Swap Rails 1 <-> 2`, `"CROSS SECTION PROFILES"` ordering list (`Add`, `Remove`, `Up`, `Down`, `Flip`, `Pos %`, plus contextual `"Rails OK — select an OPEN profile on 2D and click + Add"` hint), and 3-vector auto-fill when opened with 2 rails + 1 open section selected.
  - Both panels synchronize with `Viewport2D::setDirectionalToolsOverlay()` and drive asynchronous `ReliefPreviewSession` 3D preview + metallic preview highlight.
- **Universal `Esc` & `Close` Flow (`MainWindow::dismissActiveToolPanelToAssistant`):**
  - Pressing `Esc` in `ToolSettingsDock`, `Viewport2D`, or `Viewport3D` (or clicking panel `Close`) cancels active relief/halftone/vectorize previews, clears directional overlays and transient vector slots, resets `ToolSettingsDock` to `ActivePanel::Empty`, and returns `m_leftPrimaryTabs` focus to `m_assistantDock`.

## 16. Stage 6 Modeling Complement, Unified `Zero by Vector(s)`, Decoupled Controls & Auto-`F6 <-> 2D`

- **Panels & `AssistantDock` Integration (`SpinTurn`, `WeaveRelief`, `TextureRelief`, `OffsetRelief`, `EmbossRelief`, `ZeroRelief`):**
  - Implements Dark/Light panels matching `docs/previews/spin_weave_preview.html` and `docs/previews/relief_tools_complement_preview.html`, using `MainWindow::runReliefToolPreview()` and `commitReliefToolApply()` for unified asynchronous `ReliefPreviewSession` previewing, GPU buffer reuse (`a_previewWeight`), `selectionChanged` tracking, and single-Undo `Apply` commits.
  - Consolidates vector-based relief zeroing into a single `AssistantDock` button (`Zero by Vector(s)`) opening `ActivePanel::ZeroRelief` with `Zero Inside` / `Zero Outside` selection, `Feather Edge (mm)`, `Live Preview 3D`, `Apply`, `Reset`, and `Close`/`Esc`.
- **Ergonomic Stock-Scaled Sliders + Free Numeric Spinboxes:**
  - `ToolSettingsDock::addDoubleSliderSpinRow()` decouples `QSlider` tick bounds from `QDoubleSpinBox` bounds: `OffsetRelief` and `EmbossRelief` dynamically scale ergonomic `QSlider` limits to `m_document.stock().thickness` while `QDoubleSpinBox` accepts unrestricted numeric input (`-9999..9999 mm` / `0.05..9999 mm`) without truncating typed values.
- **Auto-`F6 <-> 2D` Workspace Switching (`MainWindow`):**
  - Opening `ExtrudeRelief`, `TwoRailSweep`, `SpinTurn`, `WeaveRelief`, `TextureRelief`, `OffsetRelief`, `EmbossRelief`, `ZeroRelief`, or `Sculpting` from `Tabbed` layout calls `enterSideBySideForModelingTool()` (`F6`); closing via `Close` or `Esc` restores `Tabbed` + `2D View`.

## 17. Interactive 3D Sculpting Panel, Dual-Ring Cursor & Stroke Undo (Stage 7)

- **Panel & Entries (`ActivePanel::Sculpting`, `AssistantDock`, `MainWindow`):**
  - Built to `docs/previews/sculpt_tools_preview.html` in Dark & Light modes, reachable from `Relief -> Sculpt -> Smooth/Deposit/Carve/Smudge/Eraser Brush` and `AssistantDock -> Sculpting`.
  - Exposes 5 checkable brush buttons (`Smooth`, `Deposit`, `Carve`, `Smudge`, `Eraser`), 6 `FalloffType` curves, paired sliders/spinboxes (`Radius`, `Strength`, `Max Rate`, `Filter Radius` disabled when brush != `Smooth`, `Stroke Spacing`), `Height Mode` (`Normal`, `Raise Only`, `Lower Only`), `Allow Negative Z`, `Clip to Selected Vectors`, `Reset Baseline`, `3D Material`, and `Sculpt Display` (`Native 1:1`, `Balanced 1024px`, `Fast 512px`).
- **3D Surface Cursor, Throttled Controls & Multi-Layer Stroke Undo (`Viewport3D`, `MainWindow`):**
  - `Viewport3D::renderSculptBrushCursor()` projects a dual-ring surface cursor (`#D97724` outer radius + `#38BDF8` dashed falloff core), throttles hover/drag at 60 Hz (`16 ms`), and binds `LMB` sculpt / `MMB` or `Alt+LMB` orbit / `RMB` pan / `[`/`]` or `Shift+Wheel` brush radius adjustment.
  - Multi-layer sculpting recomputes affected dirty regions via `ReliefCompositor::compositeRegion()`, commits exactly 1 `"Sculpt Stroke"` `Undo` step per modifying stroke, refreshes `Viewport2D` depth preview & `ReliefLayersDock` on release, and rebinds `SculptSession` cleanly across `Undo`/`Redo` and layer switches.

## 18. Centralized Preferences, Unit Boundary, Start Screen & Custom Shortcuts (Stage 8)

- **Centralized Persistence & Dialog (`core::AppSettings`, `ui::PreferencesDialog`):**
  - `AppSettings` manages `QSettings("DegMill", "DegMill")` persistence, value clamping (`sanitized()`), JSON portability (`degmill.preferences.v1`), factory defaults, `mmToUnit`/`unitToMm` conversion helpers, and the global keyboard shortcut registry (`shortcutDefinitions()`, `resolvedShortcut()`).
  - `PreferencesDialog` renders 6 bimodal Dark/Light categories (`General & Units`, `2D Canvas & Snap`, `Backup & Undo`, `3D View & Sim`, `CAM & Post`, `Keyboard Shortcuts`) matching `docs/previews/preferences_dialog_preview.html`. The footer contains `Restore Defaults`, `Cancel`, a dirty-state-aware `Apply` (disabled whenever `draftData() == m_savedDataSnapshot`), and `OK`; JSON export/import sits in `Backup & Undo -> SETTINGS PORTABILITY`.
- **Unit Boundary, Snap Filters, Recovery & OpenMP:**
  - All internal CAD/relief/CAM state stays strictly in millimeters (`mm`). Display unit (`mm`/`in`) and precision (`2–4` decimals) translate at UI boundaries: status bar, `RulerWidget`, `CanvasContainer`, `Viewport2D` grid, `ModelSetupDialog`, 2D creation/transform/node/measure spinboxes in `ToolSettingsDock`, and unitless DXF/SVG fallback (`CadFileIO`).
  - `Viewport2D` applies snap filters (`Endpoints`, `Midpoints`, `Centers`, `Guidelines`), tolerance (`6–16 px`), `FixedMm` vs `ZoomRelative` arrow nudge (supporting both single-layer and multi-layer selection), and configurable vector undo limits; `ProjectDocument` honors `maxRecentFiles`, `maxReliefUndoSteps`, and `saveRecoveryCopy()` (`AppDataLocation/autosave/`).
  - `MainWindow::applyAppSettings()` updates OpenMP thread caps (preserving initial `omp_get_max_threads()` for `Auto`), default `Viewport3D` material preset, `SimulationDialog` quality, `ToolSettingsDock` Sculpt Display default, and dynamic `QAction` shortcuts.
- **Start Screen Cleanup & Workspace Gating (`StartView`, `MainWindow`):**
  - `StartView` displays the header logo + `New Model` / `Open Existing Model` + `Recent Models` only; theme toggling resides on the workspace toolbar, `Quick Guide & Docs...` lives in `Help`, and `MainWindow::updateWorkspaceAvailability(bool)` hides `m_contextToolBar` and disables workspace-only menus (`View`, `Model`, `Vectors`, `Bitmap`, `Relief`, `Toolpaths`, `Window`) and document/edit actions until a model is opened.
- **Keyboard Shortcut Customization (`Tab 6`), Contextual Dispatch & Focus Protection (`S1` + `S2`):**
  - `AppSettings` defines `ShortcutContext` (`Global`, `NodeEdit2D`, `Sculpt3D`) across the expanded shortcut catalog (menu actions, vector creation/editing, simulation `Alt+1`–`6`, `2D Node Edit` keys `K`/`C`/`B`/`L`/`A`/`I`/`D`/`S`/`Y`/`M`/`X`, and `3D Sculpt` `[`/`]`), with `matchesKeyEvent()` and `matchesShortcutId()`.
  - `PreferencesDialog` (`PrefShortcutTable`) renders 5 columns (`Category`, `Context`, `Command`, `Current Shortcut`, `Default`), Category dropdown + `Modified Only` checkbox filters (excluded from `connectDirtySignals()` so filtering never dirties `Apply`), double-click focus editing, `isReservedShortcutSequence()` blocking, and separation between same-context conflict replacement and `findCrossContextOverlapAction()` informational warnings.
  - `MainWindow::eventFilter` intercepts `QEvent::ShortcutOverride` on editable widgets (`QLineEdit`, `QPlainTextEdit`, `QTextEdit`, `QAbstractSpinBox`, `QKeySequenceEdit`, editable `QComboBox`) to stop single-letter or `Shift` shortcuts from hijacking typing; `Viewport2D::event` and `Viewport3D::event` claim contextual tool keys (`NodeEdit2D`, `EditBridges`, `Sculpt3D`, numeric pad views).
  - **Smart `Del` Routing (`MainWindow::onDelete()`):** Dispatches `Del` according to focused dock/viewport: `ToolpathDock::onDeleteSelected()`, `VectorLayersDock::onDeleteLayer()` (deletes empty layers immediately, confirms non-empty), `ReliefLayersDock::onDeleteLayer()` (confirmed), `BitmapLayersDock::onDeleteLayer(true)` (confirmed via `QMessageBox`), or `Viewport2D::handleDeleteAction()`.
  - **UX Refinements:** `MainWindow::onMaterialSetupRequested()` enables 3D `Stock Block` (`setShowStockBlock(true)`) whenever `thickness > 1e-4`; `Viewport2D::alignSelected(AlignMode::Center)` (`Align Center (Mutual / Combined)`) requires `>= 3` entities (emitting `alignmentNoticeRequested` when `<= 2`) and translates non-anchor entities as a combined bounding box onto the last-selected anchor, while `AlignMode::CenterToAnchor` (`Shift+F9`) centers each item individually onto the anchor.

## 19. Cycle 2 UX & Workflow Refinements (Phases 1–3)

- **Menu Hygiene & Bitmap Color Inversion (Phase 1):** `CNC Halftone...` is exposed exclusively from `Bitmap -> CNC Halftone...` (`bmp.halftone`) and `BitmapLayersDock`; dead paint items and legacy relief placeholders are removed. `Bitmap -> Invert Colors` (`bmp.invertColors`) inverts RGB/16-bit grayscale pixels while preserving alpha under `ActionDomain::Bitmap` Undo.
- **16-Bit Heightfield & Unified 3D Mesh Export (Phase 2):** `Relief -> Export -> Heightfield Image...` writes `QImage::Format_Grayscale16` PNGs (`ImageReliefConverter::toGrayscale16Image`); `Relief -> Export -> 3D Mesh...` exports Wavefront `.obj` (shared grid vertices via `HeightfieldMatrix::exportObj` skipping flat `Z == 0`) or Binary/ASCII `.stl` strictly following the selected filter (`StlFileIO::normalizeMeshExportPath`).
- **Model Crop, Center Reference & I/O Progress (Phase 3):**
  - `Model -> Crop Model` (`model.crop`) crops stock and both `Front`/`Back` relief faces (`HeightfieldMatrix::cropRegion`) to selected closed vector bounds while zeroing areas outside non-rectangular contours, translates vectors/bitmaps/`TextEntity`/guidelines, marks calculated toolpaths outdated, and records a single `ActionDomain::WholeModel` Undo step.
  - `BitmapLayersDock` adds a persistent `[ Center | Corner ]` reference toggle (`ui/bitmapPositionReference`, default `Center`) compatible with Dark/Light modes; `Viewport2D::setModelOrigin` also translates guidelines in lockstep.
  - `.deg` open/save/recovery drives `MainWindow::showProgress(..., allowCancel=false, excludeUserInput=true)` with monotonic `ProgressCallback` stages (`0–100%`), and `MainWindow::finalizeToolpathUpdate()` refreshes `ToolpathDock`, 2D/3D viewports, and open `SaveToolpathsDialog` instances whenever `tp.isOutdated` is cleared.

## 20. Cycle 2 Phase 4 — Unified Print & Export PDF (`SheetPrintEngine`, `PrintOptionsDialog`)

- **Menu Consolidation (`MainWindow`, `AppSettings`):**
  - `File` replaces unimplemented `Print Preview...` and `Print Setup...` entries with `&Print...` (`file.print`, `file-print.svg`) and `Export &PDF...` (`file.exportPdf`, `file-export-pdf.svg`), routed through `MainWindow::openPrintExportDialog(bool)` into `PrintOptionsDialog`.
- **Metric Vector Sheet Engine (`SheetPrintEngine`):**
  - Renders in `0.1 mm` (`decimillimeter`) logical units for DPI-independent vector PDF/printer output (`QPrinter::HighResolution`, `QPrinter::PdfFormat`, `QPageLayout::Millimeter`) onto enforced pure-white paper (`Qt::white`).
  - Supports native vector 2D polylines (`Polyline::arcToBeziers` + cubic Béziers), Black & White or Layer Colors, Stock border + `(0,0)` origin cross, optional visible `BitmapLayer` underlays, 2D toolpath overlays (`ArcCW`/`ArcCCW` + optional legend), white-background 3D camera captures (`Viewport3D::captureWhiteBackgroundSnapshot()`), and `Job & Toolpath Summary` tables with prominent `Z-Zero`, `XY Origin`, and `Stock` setup badges plus `ClientMode` (omitting RPM, feeds, and machining time).
  - Supports `FitToPage` (`SingleSummarySheet` or `SeparatePages`) and `RealScale1To1` multi-page tiling (`computeTileGrid`) with configurable overlap (`0 / 5 / 10 mm`), corner crop/registration marks, tile minimap, and subtle footer branding (`:/branding/degmill_logo_light_transp.png`).
- **Bimodal Preview Dialog (`PrintOptionsDialog`):**
  - Built to `docs/previews/print_export_preview.html` in Dark & Light modes (`AssistantDock` `3px solid #D97724` cards, explicit `:disabled`/`:hover`/`:checked` states), integrating Page Setup (`A4`/`A3`/`Letter`, `Landscape`/`Portrait`, `5/10/15 mm` margins), live `SheetPreviewWidget` pager, and `QSettings("DegMill", "DegMill")` persistence (`Print/`).

## 21. Cycle 2 Phase 5 — `VectorImportDialog`, `VectorLibraryDialog` & `ReliefLibraryDialog`

- **Bimodal `QScrollArea` Library & Import Dialogs:**
  - Built against `docs/previews/asset_libraries_preview.html` in Dark & Light modes with `AssistantDock` orange-accent cards, explicit `:disabled`/`:hover`/`:checked` states, and `QScrollArea` wrappers preventing vertical overflow on smaller viewports.
  - `VectorImportDialog` (`Vectors -> Import Vectors...` and `File -> Open` for `.svg`/`.dxf`) offers live preview, SVG/DXF unit detection and override, `1:1` nominal sizing with optional `Fit to Model`, placement at `Center`, `Origin (0,0)` (combined bounding-box center), or `File Coords`, and layer target mode.
  - `VectorLibraryDialog` (`Vectors -> Vector Library...` / `Vectors -> Save Selection to Vector Library...`) manages built-in and user `.degvec`/`.svg`/`.dxf` collections with `1:1` or custom insert scaling and atomic `Ctrl+Z` undoable placement.
  - `ReliefLibraryDialog` (`Relief -> 3D Library...` / `Save Active Relief to 3D Library...`) lists built-in and user `.obj`/`.stl`/`.rlf` assets strictly from `.meta.json` + `.png` caches and performs lazy mesh loading only when `Open in Paste 3D Model...` triggers handoff into `Paste3DModelDialog`.

## 22. Cycle 2 Phase 7 — Global Units (`mm` / `in`), Bidirectional Tool Coupling & Kinematic Summary UI

- **Fixed Precision & Unified `UnitSpinHelper` (`src/ui/UnitSpinHelper.hpp`):**
  - Removed the manual `Decimal Precision` combo from `PreferencesDialog`; fixed global display precision at `3` decimals for `Millimeters` and `4` decimals for `Inches` (`AppSettings::decimalsForUnit`), with practical imperial step increments (`0.0625`/`0.005`/`0.1 in`, `5`/`10 in/min`, `5 in/s²`).
  - Converted all remaining physical spinboxes, labels, and tooltips across `ToolEditorDialog`, `ToolDatabaseDialog`, `ModelSetupDialog`, `MaterialSetupDialog`, `ToolpathSettingsDock` (all 8 CAM strategies + Holding Tabs + Lead/Ramp), `ToolSettingsDock` (2D vectors, Relief 3D, Sculpt, Halftone with `mm`-anchored sliders), `BitmapLayersDock`, `BitmapImportDialog`, `Paste3DModelDialog`, `ToolpathDock`, `SaveToolpathsDialog`, and `ToolpathSummaryDialog`, refreshing live on `AppSettings::settingsChanged`.
- **Bidirectional `Angle <-> Flute Length` Coupling (`ToolEditorDialog`):**
  - Links taper/included angle and flute cut length for `TaperedBallNose` (`L = R + ((D/2)*cos(alpha) - R)/sin(alpha)`) and `VBit`/`Engraving` (`L = (D - d_tip)/(2*tan(theta/2))`), auto-filling empty legacy `fluteLength` values on edit and enforcing physical geometry guards.
- **Mirrored Kinematic Acceleration Controls (`PreferencesDialog`, `ToolpathSummaryDialog`, `SheetPrintEngine`):**
  - Exposes `Use Machine Acceleration Limits` + independent `X`, `Y`, `Z` acceleration spinboxes in both `PreferencesDialog -> CAM & Post` (persisted for automatic use by Print/PDF summaries) and `ToolpathSummaryDialog` (for interactive job timing), complete with bimodal Dark/Light `:disabled` QSS styling and imperial report formatting (`in`, `in/min`, `in/s²`).

## 23. Cycle 2 Phase 8 — Legacy `.art` Read-Only Toolpath UI, Two-Pass 2D Highlight & DB Auto-Fill

- **Read-Only `[Legacy .art]` Reference Items (`ToolpathDock`, `MainWindow`, `Viewport2D`/`Viewport3D`):**
  - Imported legacy `.art` operations carry `isLegacyReference = true` and render with `[Legacy .art]` badges and muted non-clickable visibility columns in `ToolpathDock`; `Viewport2D`, `Viewport3D`, `SaveToolpathsDialog`, `SimulationSelectDialog`, `ToolpathSummaryDialog`, and recalculate/outdated pipelines strictly isolate and skip legacy references while supporting safe deletion with Undo/Redo.
  - All list docks (`ToolpathDock`, `VectorLayersDock`, `ReliefLayersDock`, `BitmapLayersDock`) attach full unfiltered name tooltips to name columns for truncated entries.
- **Non-Modal Inspector & DB-Backed CAM Auto-Fill (`LegacyToolpathInfoDialog`, `ToolpathSettingsDock`):**
  - Built against `docs/previews/legacy_toolpath_reference_preview.html` in Dark & Light modes with one-parameter-per-line rows, `Select Linked Vectors`, `Copy Summary`, an explicit `Create As:` strategy selector, and `Auto-Fill Toolpath Panel` (`ToolpathSettingsDock::applyLegacyAutoFill`) populating `Calculate Now` mode strictly from compatible SQLite `tools.db` definitions without synthesizing missing tools.
- **Two-Pass 2D Selection & Auto-Unhide Synchronization (`Viewport2D`, `MainWindow`):**
  - Single-clicking `[Legacy .art]` rows triggers `MainWindow::applyLinkedVectorSelection(..., switchTo2DTab=false)` (automatically unhiding hidden target layers across `m_document`, `Viewport2D`, `VectorLayersDock`, and `Viewport3D`, or clearing stale highlights when `sourceVectorRefs` is empty); `Viewport2D::drawVectors` draws unselected contours (`1.0 px`) in pass 1 and selected contours (`1.5 px`) on top across all layers in pass 2 so overlapping layers cannot hide linked vector selections.

## 24. Phase 9 — Modular Controllers, Pure SVG Assets, `DegMill` Branding & `tr(...)` Readiness

- **Modular `MainWindow` Decomposition (`MainWindowMenus.cpp`, `src/ui/controllers/*`):**
  - Menu bar construction (`createMenus`) is isolated in `src/ui/MainWindowMenus.cpp`, while domain actions are delegated to dedicated controllers under `src/ui/controllers/`: `FileProjectController`, `BitmapUiController`, `ReliefUiController`, and `CamUiController` (reducing `MainWindow.cpp` from 15,660 lines to ~6,049 lines).
- **Clean Branding, Pure SVG Icons & `AboutDialog` (`BrandInfo.hpp`, `AppSettings.cpp`):**
  - All core, UI, and CMake symbols are unified under `namespace degmill` and `DEGMILL_*`; all UI chrome uses pure theme-aware SVG icons (`:/icons/icons/...`) and `DegMill` Dark/Light logos (`:/branding/degmill_logo_*_transp.png`) without legacy raster/external icon folders.
  - `src/core/BrandInfo.hpp` centralizes product metadata for the bimodal `AboutDialog` (`Help -> About DegMill...`), and `AppSettings::createSettings()` manages `QSettings("DegMill", "DegMill")` persistence directly under `DegMill`.
  - User-facing UI text across 44 `src/ui/` source files is wrapped in `tr(...)` / `MainWindow::tr(...)` / `QCoreApplication::translate(...)` while shielding stylesheets, object names, JSON schemas, `QSettings` keys, shortcut IDs, and `:/` paths.

## 25. Phase 10 — Qt Linguist (`en_US`, `pt_BR`, `es_ES`), Locale Shielding & Dynamic Multiplatform Packaging

- **Qt Linguist Pipeline (`CMakeLists.txt`, `resources/translations/`, `src/main.cpp`):**
  - `CMakeLists.txt` registers `degmill_translations` (`lrelease` -> `.qm`, with precompiled fallback) and `degmill_update_ts` (`lupdate -no-obsolete`), embedding `degmill_en_US.qm`, `degmill_pt_BR.qm`, and `degmill_es_ES.qm` via `resources/resources.qrc` (`:/translations/degmill_<lang>.qm`).
  - `src/main.cpp` loads `AppSettings`, enforces `std::setlocale(LC_NUMERIC, "C")`, and installs `qtbase_<lang>` + `degmill_<lang>` translators before creating `QCommandLineParser`, `SplashScreen`, and `MainWindow`.
- **Unified Translation Coverage & Language Switch (`UiTranslationHelpers.hpp`, `PreferencesDialog`):**
  - `src/ui/UiTranslationHelpers.hpp` provides `translatedStrategyName`, `translatedLibraryCategory` (display-only, preserving disk folder names `"User Library"` / `"User 3D Library"`), and `translatedCoreMessage` for `Polyline`, `CamEngine`, `AssetLibrary`, and `ToolDatabase` messages, complemented by `QCoreApplication::translate("ProjectDocument", ...)` in `ProjectDocument.cpp`.
  - `PreferencesDialog -> General & Units -> Interface Language` enables `en_US`, `pt_BR`, and `es_ES` with immutable `userData` and prompts a `Restart Now` / `Restart Later` confirmation dialog (`MainWindow::onPreferences` invokes `maybeSave()` before relaunching via `QProcess::startDetached`).
- **Numeric Export Isolation & Packaging (`CadFileIO`, `ToolpathMetrics`, `scripts/package_linux.sh`, `docs/packaging/build-release.yml.example`):**
  - `.imbue(std::locale::classic())` across `CadFileIO` (`exportDXF`, `exportSvgPath`, `exportSVG`), `ToolpathMetrics`, `HeightfieldMatrix`, and `StlFileIO` guarantees dot-decimal (`.`) output even under comma-decimal locales (`pt_BR`).
  - `LICENSE` (`GNU GPL v3+`), `docs/packaging/CNC_SAFETY.txt`, `docs/packaging/THIRD_PARTY_LICENSES.txt`, `CMakeLists.txt` `install(...)` rules, `scripts/package_linux.sh` (validated free of prohibited external dependencies via `ldd`), and manual `workflow_dispatch` GitHub Actions template (`docs/packaging/build-release.yml.example`) support cross-platform distribution across Linux, Windows, and macOS.

## 26. Phase 12 — Release `v1.0.0` Branding, Support UI, Native Icons & CI/CD Workflow

- **Canonical Release Metadata & Privacy-Safe Links (`BrandInfo.hpp`, `SupportLinks.hpp`, `CNC_SAFETY.txt`):**
  - `BrandInfo::kVersion` is `"1.0.0"`, `kAuthorName` is `"DegPlus"`, `kOrgName` remains `""`, and official URLs target `https://degplus.github.io/DegMill/`, `support.html`, `manual/`, and `https://github.com/degplus/DegMill/issues/new`.
  - `SupportLinks.hpp` provides `manualUrlForLanguage()` (`?lang=en|pt|es`), `systemInfoText()`, and `bugReportUrl()` (`?template=bug_report.yml&environment=...`) without background telemetry.
  - `LICENSE` (`GNU GPL v3.0 or later`) and `docs/packaging/CNC_SAFETY.txt` document open-source distribution and *AS IS* CNC machining safety terms under `DegPlus`.
- **UI & Native Packaging (`AboutDialog`, `MainWindowMenus.cpp`, `StartView`, `Viewport3D`, `.github/workflows/build-release.yml`):**
  - `Viewport3D::initializeGL()` captures `openGlSummary()`; `AboutDialog` enables clickable Dark/Light external links (`openExternalLinks`) and `Copy System Info`; `Help` menu exposes `User Manual` (`help.userManual` = `F1`), `DegMill Website...`, `Report a Bug...`, and `Support / Donate...`; `StartView` adds 3 discrete resource buttons (`User Manual (F1)`, `Report a Bug`, `Support / Donate`) while preserving no-`"Help"` button text.
  - Native transparent `"D"` icons (`degmill.ico` + `degmill.rc`, `degmill.icns`, `degmill.png`) are integrated in `CMakeLists.txt` (`VERSION 1.0.0`) and `scripts/package_linux.sh` (`degmill.desktop` + `install-desktop.sh`).
  - `.github/workflows/build-release.yml` activates per-OS `workflow_dispatch` checkboxes (`build_linux`, `build_windows`, `build_macos`) with `jurplel/install-qt-action@v4` on Windows.

## 27. Phase 13 — Pre-Publication Consolidation, Clean Native Tests, Light-Industrial Landing Page & Modular 1:1 Manual

- **Licensing, Compliance & UI Hygiene (`CMakeLists.txt`, `AboutDialog`, `LegacyArtImportDialog`, `SupportLinks`):**
  - Embeds `/LICENSE` (`:/legal/LICENSE`) into `degmill` and `test_geometry` targets via `qt_add_resources`, displaying offline full terms in `AboutDialog`'s `GNU GPL v3` tab alongside `Copyright (C) 2026 DegPlus` and updated `Qt6Svg` / `FreeType FTL / GNU GPL v2+` / OpenMP notices in `Third-Party Licenses`.
  - Pre-fills `SupportLinks::bugReportUrl()` with `template=bug_report.yml` + OS/Qt/OpenGL summary, escapes literal `&` as `&&` on all `LegacyArtImportDialog` checkboxes (with Test-First assertions in `test_geometry.cpp`), and updates `.ts`/`.qm` catalogs across `en_US`, `pt_BR`, and `es_ES`.
  - Cleans C++ unit tests (`testNativeDegFullCamSimAndPostpRegression` / `testLegacyParsersInvalidInputSafety`) and Python E2E suites from external fixture dependencies, enforced by strict zero-warning checks in `scripts/export_public_repo.sh`.
- **Light-Industrial Web Documentation (`docs/index.html`, `docs/manual/`):**
  - `docs/index.html` adopts Hero Option 1B with compact top action bar + full-width 3-dot (`5s`) auto-rotating showcase (`degmill-dark-workspace.png`, `degmill-light-workspace.png`, `degmill-3d-simulation.png`), a dedicated brand-free 2-column `#interoperability` read-only `.art`/`.rlf` migration showcase (`degmill-legacy-import.jpg`), and a single discreet navbar link to the dedicated `docs/support.html` page (`GitHub Sponsors`, `Ko-fi`, `Pix (Brasil)` via Stripe, `Crypto (MetaMask / EVM)`).
  - `docs/manual/` modularizes all 3 languages (`en`, `pt`, `es`) via `docs/manual/data/registry.js` and `mod01..07.js` (`7` modules, `33` pages, `64` sections, `438` individual parameters per language), `.page-meta-bar` (Menu / Shortcut / Panel), expandable `<details>` trees, native `<dialog>` parameter-level instant search, `degmill_logo_dark_transp.png` on its dark header, and full documentation of `.art`/`.rlf` migration, double-click `Legacy Toolpath Reference`, and `Auto-Fill Toolpath Panel` (`#p32-legacy-interop`).





