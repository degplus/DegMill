# DegMill Architecture - 02. CAM Engine & Machining Strategies

## 1. Architecture Overview & Toolpath Pipeline

```
[CAD Polylines + Tool Def + Strategy Params]
                    │
                    ▼
           CamEngine Generator
  (Profile, Pocket, V-Carve, Drill, 3D Relief)
                    │
                    ▼
     Raw ToolpathPoint Sequence (Passes & Links)
                    │
                    ▼
        Strategy-Specific Filtering
    (Offset -> ToolpathArcFitter; Raster/Troch -> Raw)
                    │
                    ▼
            Toolpath Output
```

## 2. 2D Profiling Strategy (`generateProfileToolpath`)

- **Offset Directions & Sides:**
  - `ProfileSide::Outside` (Right for open vectors), `Inside` (Left for open vectors), `Along` (Centerline).
  - Direction for closed paths: `Climb` (CW for outside, CCW for inside) vs. `Conventional`.
- **Open Vectors (Unilateral Profiling):**
  - Open polylines (`isClosed == false`) execute single-sided offsets via `ClipperEngine::offsetOpenPolyline` (never inflated into closed capsules).
  - `Outside / Right`: tool positioned to the right of vector progress ($0 \to N-1$). Climb moves $0 \to N-1$, Conventional reverses $N-1 \to 0$.
  - `Inside / Left`: tool positioned to the left of vector progress. Climb reverses $N-1 \to 0$, Conventional moves $0 \to N-1$.
  - `Along`: centerline trajectory ($delta = 0$). Tool retracts to Safe Z between passes and at end; no back-cutting at depth.
- **Multi-Stage Passes:**
  - Standard multi-pass: stepdown depth increments down to target depth.
  - Advanced roughing/finishing: roughing passes with radial allowance + finish pass with finish feed rate.
  - Legacy .art / Reference Final Pass: reserved Z thickness + radial allowance for clean wall shave.
- **Ramping Modes:**
  - `Linear`: direct angled plunge into cutting pass.
  - `Smooth`: unidirectional ramp along path plus complete flat cleanup lap.
  - `Spiral`: continuous helical descent distributed along closed contour plus flat bottom cleanup lap.
- **Holding Tabs & Bridges:**
  - 2D tabs: vertical square Z lift steps.
  - 3D bridges: triangular smooth ramp-up and ramp-down holding tabs. Path is automatically densified at tab intervals.

## 3. 2D Pocketing Strategy (`generatePocketToolpath`)

- **Offset Strategy (Concentric Passes):**
  - Successive inward/outward polygon insets computed via Clipper2.
  - Continuous branch-by-branch ordering (`closestPointOnPolygon` / `rotatePathToEntry`) exhausts multi-ring lobes divided by islands before retracting to Safe Z.
  - Pass-to-pass transitions: direct stay-down feed ($G1$) if path clear, otherwise rapid retract to Safe Z.
  - Filtered through `ToolpathArcFitter` for smooth circular arcs (`G2/G3`).
- **Raster Strategy (Parallel Scanlines):**
  - Parallel scanlines rotated by `rasterAngle`. Intersected with pocket area.
  - Scanlines and stepovers are strictly linear `G1` (zero `G2/G3` on varreduras).
  - Optional `profilePass` cleans wall scallops at pocket boundaries.
- **Trochoidal Strategy (Adaptive Clearing):**
  - High-speed milling with analytic cycloid loops and `nonCuttingFeedRate` for return passes.
  - Loops are clipped against pocket boundaries to guarantee zero wall penetration. Preserved intact without bi-arc distortion.

## 4. 3D V-Carve Strategy (`generateVCarveToolpath`)

- **Rolling-Ball Medial Axis Topology:**
  - One continuous 3D loop per shape, chamfering walls at floor depth and ramping up to $Z = 0.0$ at sharp corners.
  - **Smooth Bézier Filter:** Nodes with collinear handles ($\vec{t}_{\text{in}} \cdot \vec{t}_{\text{out}} > 0.985$) never generate corner lift rays.
  - **3D Corner Rays:** Strictly emitted at genuine sharp CAD vertices ($C^0$).
- **Conical Anti-Gouge Clamping:**
  - Depth clamped to $Z \ge Z_{\text{start}} - \min(d_{\text{boundary}}, d_{\text{nominal}}) / \tan\alpha$.
  - Guarantees physical tool radius $R(Z) \le d_{\text{boundary}}$ at all times, preventing gouging in fine serifs.
- **Flat Floor Clearing:**
  - When groove width exceeds tool envelope or `limitMaxDepth == true`, concentric pocket rings clear the flat bottom.

## 5. 2D Drilling, 3D Relief Finishing & 3D Z-Level Roughing

- **Drilling (`generateDrillingToolpath`):**
  - Center extraction from circular vectors, bbox centers, or toolpath plunge points.
  - Peck drilling: increments in vertical steps down to target depth, retracting to `retractionZ` between pecks.
- **3D Relief Finishing (`generateReliefToolpath`):**
  - Drop-cutter Raster (arbitrary angle) and Concentric Offset (`InsideOut` / `OutsideIn`, `Climb` / `Conventional`, branch-ordered) accelerated via a 16x16 Spatial Max-Tile pyramid, early pixel reject, and OpenMP.
  - Supports EndMill, BallNose, BullNose, VBit, and analytical Tapered Ball Nose (spherical cap + tangent cone).
  - Iterative 3D Ramer-Douglas-Peucker (`filterCollinearPoints3D`) guarantees zero curved-surface gouging; draped 3D stay-down links (`stayDownLift = 0.0`) sample `evaluateDropCutterZ` + `RDP 3D` with Clipper2 topological containment (`isLinkInsideArea`), proportional distance limit, and lobe-by-lobe Raster chaining.
  - Organic silhouette extraction (`extractReliefSilhouette`) for `AutomaticBoundary`, nested island preservation in `SelectedVectors`, and tool-center `Boundary Offset` (`Inward` / `Outward`).
- **3D Z-Level Roughing (`generateZLevelRoughingToolpath`):**
  - Horizontal slicing ($Z_k = Z_{\text{start}} - k \cdot \Delta Z$) extracting relief islands dilated by `machiningAllowance`, cleared slice-by-slice via `generatePocketToolpath` (Offset/Raster with Profile Pass).
  - Supports `ZZeroPosition` mapping (`Top`, `Bottom`, `Direct`) and suppresses 2D viewport clutter (`visible2dCenter = false`).

## 6. 3D Feature Machining Strategy (`generateFeatureMachiningToolpath`)

- **Three Feature Modes Projected on 3D Relief (or Planar Stock):**
  - `Positive`: raised bosses above lowered background (`ConstantAllowance` band or `OuterVectorLimit` frame, with optional `clearInternalIslands`).
  - `Negative`: recessed cavities with internal island preservation (`PolyTreeD` even/odd nesting).
  - `Centerline`: open and closed vectors cut directly along centerline (`offset = 0`).
- **Relief Projection & Tool Taper:**
  - `ReliefDropCutterEvaluator` shared with `Relief3D` provides `DropTool` (full physical cutter envelope anti-gouge) and `ProjectTool` (centerline bilinear sampling).
  - Tapered cutters (`VBit`, `TaperedBallNose`) compute wall offsets along $\tan\alpha$ for `TopEdge` vs. `BottomEdge`, with optional 3D `SharpenTop` / `SharpenBase` corner lifts.
- **Multiple Z Passes, Stay-Down & Cut Sequence:**
  - Supports explicit cumulative depth lists (`zPassDepths`) generated via `Linear Spacing` or manual list editing.
  - `Stay-Down` executes continuous Z stepdowns at closed seams, continuous **Zig-Zag** (`A -> B -> A`) within multi-Z open slots (e.g., curved fretboard fret slots), and Clipper2-verified topological links (`isLinkInsideAllowedRegion`) across `Offset` or angled `Raster` roughing passes.
  - Integrated with `CamEngine::sequenceContours` (`Cutting Sequence` Automatic & Manual guide vector) and unified 2D visibility lock (`is3DStrategy`).

## 7. 2D Edge Roundover / Moulding (`Roundover2D`), Custom Form Tools & Recalculation (Stages 0D–0F)

- **Headless Recalculation (`CamEngine::recalculateToolpath`):**
  - Recomputes any persisted toolpath (`Profile2D`, `Pocket2D`, `VCarve`, `Drilling`, `Relief3D`, `ZLevelRoughing`, `FeatureMachining`, `Roundover2D`) directly from `sourceVectorRefs` and `extraParamsJson`, supporting single-item recalculation (`ToolpathDock`) and `Batch Calculate Toolpaths...`.
- **2D Edge Roundover / Moulding (`CamEngine::generateRoundoverToolpath`):**
  - Operates strictly on `Outside` and `Inside` edge sides (no `On Vector`), shifting XY contours strictly by `tipDiameter * 0.5 + radialAllowance` (not outer tool diameter).
  - Auto-computes cutting depth via `ToolDefinition::effectiveAutoProfileDepth() + topFillet`, supports multi-pass Z `stepdown`, plunges clear outside stock (`safeLeadR`) via 90-degree tangent `Arc Lead-In`/`Arc Lead-Out` fitted by `ToolpathArcFitter`, and warns when internal pockets/holes are narrower than `effectiveOuterDiameter()`.
- **Custom Form Tools (`ToolType::FormTool` & `CamEngine::extractRightHalfProfile`):**
  - Accepts strictly open right half-profiles (`Y+` up/shank, `Y-` tip, `X+` outward), preserves `Line` and exact `Arc` (`bulge`) spans (tessellating Beziers), auto-orients bottom-to-top with inverted/shifted bulges, and rejects closed contours, full symmetric profiles (e.g., complete `"V"`), left-side profiles (`-X`), and undercuts.
  - Normalizes nodes as `(r = (x - x0) + tipDiameter * 0.5, z = y - y0, bulge)` and persists them in SQLite `tools.form_profile` and `Toolpath` JSON snapshots.

## 8. CNC Halftone Strategy (`ToolpathStrategy::Halftone`, Stage 3.5A)

- **Analytical Depth & Tip Diameter (`CamEngine::generateHalftoneToolpath`):**
  - Evaluates $Z = -\max(0,\ D - d_{\text{tip}}) / (2\tan(\alpha/2))$ using `ToolDefinition::effectiveTipDiameter()`, clamped to `-|maxCutDepthMm|`.
  - `GridDots` / `StaggeredDots` traverse in serpentine row order; `LineScan` / `SineWave` apply 3D Ramer-Douglas-Peucker chordal simplification, optional white-gap retraction (`liftOnWhite`), optional depth modulation (`modulateZDepth`) for `SineWave`, and automatic multi-pass splitting (`respectToolStepdown`) whenever $|Z| > \text{tool.stepdown}$.
- **Headless Bitmap Recalculation (`CamEngine::recalculateToolpath`):**
  - Persists `HalftoneParams` (`bitmap_layer_id`, `bitmap_source_mode`, pattern/tonal/depth flags) in `extraParamsJson["halftone"]` and accepts `bitmapLayers` to recalculate cleanly on moved/edited bitmaps and masks.

## 9. Outdated Toolpath Tracking, CAM Defaults & Pre-Export Safety Gate (Stage 8B)

- **`isOutdated` Dependency Tracking (`cam::Toolpath`, `MainWindow`, `ToolpathDock`):**
  - Vector edits (`onVectorsModified`, `onLayersModified`), `Model -> Set Position / Origin`, and `Model -> Crop Model` flag affected calculated toolpaths as `isOutdated = true` (`!sourceVectorRefs.empty()` or `is3DStrategy`).
  - Persisted via `"is_outdated"` in `Toolpath::toJson`/`fromJson`, cleared by `CamEngine::recalculateToolpath()` and all `MainWindow::onCalculate*` / `onCalculateLater*` / `executeHalftone` (`Update Now`) paths via `MainWindow::finalizeToolpathUpdate()`, and synchronized across `ToolpathDock` and `SaveToolpathsDialog`.
- **Configurable Defaults & G-Code Safety Audit (`cam::auditToolpathSafety`, `SaveToolpathsDialog`):**
  - `ToolpathSettingsDock` (`Safe Z`, `Home Z`), `ToolSettingsDock` (`Halftone Safe Z`), `ToolpathSummaryDialog` (`RapidRate`), and `SaveToolpathsDialog` (`defaultPostProcessor` and `RememberLastUsed` vs `AlwaysUseDefault` folder policy) read centralized defaults from `core::AppSettings`.
  - Before writing G-code, `SaveToolpathsDialog::onSaveClicked()` executes `auditExportQueue()` combining `isOutdated` / pending checks with `cam::auditToolpathSafety()` (detecting `G0` rapid plunges/lateral travel below stock surface $Z_{\text{top}}$ and cutting depths below $Z_{\text{bottom}} - 0.05\text{ mm}$), enforcing `SmartWarning` (`Recalculate & Save` wired to `MainWindow::recalculateToolpathsByIds`, `Save Anyway`, `Cancel`), `StrictBlock`, or `Off`.

## 10. Kinematic Time Estimation & Tool Geometry Coupling (Cycle 2 Phase 7)

- **Single Source of Truth in `mm`:**
  - `db::ToolDefinition` (SQLite `tools.db`), `cam::Toolpath`, `CamEngine`, `SimulationBlock`, and `PostProcessor` (`G21`/`G20`) continue computing strictly in `mm`. UI layers translate values only at input/display boundaries using `UnitSpinHelper` (`3` decimals for `mm`, `4` for `in`, `1`/`2` decimals for feeds/accelerations).
- **Kinematic Per-Axis Time Estimation (`ToolpathMetricsCalculator` + `KinematicTimeOptions`):**
  - Default `useMachineAccelerationLimits = false` maintains legacy constant-feed timing and byte-exact `toolpath_summary_canonical.golden`.
  - When enabled (`accelXMmS2`, `accelYMmS2`, `accelZMmS2`, defaulting to `500 / 500 / 250 mm/s²`), each motion segment evaluates directional axis projection limits, junction-angle cornering look-ahead (`0.05 mm` deviation tolerance without resetting speed across collinear micro-segments), forward/backward velocity clamping, and trapezoidal/triangular integration, shared across `PreferencesDialog -> CAM & Post`, `ToolpathSummaryDialog`, and `SheetPrintEngine`.
