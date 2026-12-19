# DegMill Memory - 3D Relief & Machining Simulation

## 1. Dexel 3D Simulation Kernel (`SimulationBlock`)

- **Analytical Tool Profiles:**
  - **Flat End Mill:** Cylindrical boundary, $Z_{\text{cut}} \le z$.
  - **Ball Nose:** Hemispherical cap, $Z(r) = z + R - \sqrt{R^2 - r^2}$.
  - **V-Bit / Conical & Engraving:** Sharp or flat-tip truncated cone with half-angle $\theta$ and `tipRadius = effectiveTipDiameter() * 0.5`, $Z(r) = z + \frac{\max(0,\ r - r_{\text{tip}})}{\tan\theta}$; rendered in `Viewport3D` via `addFrustum` when $r_{\text{tip}} > 0$.
  - **Tapered Ball Nose (TBN):** $C^1$ transition between spherical tip ($r \le R_{\text{tip}}\cos\alpha$) and conical flank ($r > R_{\text{tip}}\cos\alpha$), strictly clamped to tool shank radius ($r \le D_{\text{shank}} / 2$) to prevent deep-cut lateral gouging.
  - **Bull Nose:** Toroidal corner radius $R_{\text{corner}}$ transitioning to flat center.
  - **Roundover:** Flat bottom tip up to $r_{\text{tip}} = d_{\text{tip}}/2$ ($Z(r) = z$), followed by concave quarter-circle arc $Z(r) = z + \sqrt{R^2 - (r_{\text{outer}} - r)^2}$ for $r \in (r_{\text{tip}}, r_{\text{tip}} + R]$ ($r_{\text{outer}} = r_{\text{tip}} + R$); solid 3D revolved cutter in `Viewport3D`.
  - **Form Tool (`ToolType::FormTool`):** Precomputes a 256-bin radial LUT outside the dexel pixel loop from `ToolDefinition::sampleFormProfile` / `evaluateFormProfileZ` (supporting linear spans and exact `bulge` arcs) for $O(1)$ dexel subtraction, paired with revolved `addFrustum` meshes in `Viewport3D`.
- **Swept Capsule Subtraction:**
  - Exact 2D capsule scanline rasterization, height/Z-floor early-out, direct row pointers, and deterministic OpenMP 2.0 horizontal-strip batch execution (`SimulationBlock::applySegmentsBatch`) shared by `applyToolpath`, `SimulationPlayer::skipToEnd`, and `seekToSegment` (with `40 ms` throttled UI cancel/progress polling in `CamUiController`).
  - 1:1 direct sampling for grids up to 2048x2048; minimum Z sampling ($Z_{\min}$) on downsampled patches to guarantee fine V-Carve grooves never vanish.
- **Physical Bounds & Origin Alignment:**
  - Grid origin must always be derived from `stock.physicalBounds()`, supporting Center origin ($[-W/2, -H/2]$) and corner origins without spatial offset.
- **Through-Cut Rendering:**
  - Mesh generation omits triangles where $Z \le Z_{\text{bottom}} + 0.05\text{ mm}$, visually rendering real through-cut voids without a solid floor.

## 2. Simulation Lifecycle & Viewport Focus

- **Exclusive Focus:**
  - When simulation is active (`isSimActive`), the zero plane, CAD relief mesh, and preview mesh are hidden to eliminate Z-fighting.
  - Material texture: Warm Light Wood / MDF Blinn-Phong shading preset.
- **Reset vs. Delete:**
  - `Reset Simulation`: Re-initializes virgin stock heights; keeps simulation mode and MDF block in focus.
  - `Delete Simulation`: Completely tears down the simulation block; restores CAD relief mesh view.
- **Interactive Waste Removal ("Orange Bucket"):**
  - 2D BFS Flood-Fill detecting disconnected cut-off regions isolated by through-cut channels ($Z \le Z_{\text{bottom}} + \text{tol}$).
- **Conversion to Relief Layer:**
  - `toReliefLayer` converts dexel grid to `ReliefLayer` and registers universal Undo (`Ctrl+Z`).

## 3. Physical Tool Model & Realistic Simulation (Phase 33 / Etapa 5)

- **On-Demand Simulation Start:**
  - Animated simulation modal windows never auto-play upon opening; the block stays in virgin rest and playback advances only via explicit `Play` (▶) or `Step`.
- **Timeline Scrubber Slider (Bidirectional Seeking):**
  - `SimulationPlayer::seekToSegment` allows interactive dragging of simulation progress. Scrubbing backward resets the block to virgin stock and catches up to the target index in milliseconds.
- **Stock Block Visibility Toggle:**
  - In normal 3D View and Simulation modes, `m_showStockBlock` (toggled via "Toggle Material Stock Block Visibility") displays the raw workpiece bounding box: wireframe amber edges and 15% opacity yellow translucent solid envelope.
  - The zero plane remains strictly disabled during simulation (`!isSimActive`) to avoid Z=0 plane overlap with the simulated workpiece.
- **Solid 3D Shaded Cutter & Black Oxide ER Collet:**
  - Rendered as closed 3D solid meshes (`VertexPN`) under Phong illumination: carbide cutting flute, polished steel shank, and industrial black oxide ER collet nut.
  - Dropdown selector in `ToolEditorDialog` provides ER 11 ($\varnothing 19\text{ mm}$), ER 16 ($\varnothing 28\text{ mm}$), ER 20 ($\varnothing 34\text{ mm}$ default), ER 25 ($\varnothing 42\text{ mm}$), ER 32 ($\varnothing 50\text{ mm}$), ER 40 ($\varnothing 63\text{ mm}$), Trim Router ($\varnothing 28\text{ mm}$), and Custom diameter.
- **Visual Collet Collision Alert:**
  - If `holderBottomZ <= zTop`, the entire collet nut illuminates in bright solid red alerting against spindle crashes.

## 4. Relief Layers & 3D Model Paste Invariants

- **Default Document Layers:**
  - Every new document (`ProjectDocument::newDocument`) starts with 1 default layer on Front (`Relief Layer 1`) and 1 default layer on Back (`Relief Layer 1`), with Front active at index 0.
- **Side Switching & Active Layer Invariant:**
  - Switching active side (`ReliefSide::Front` vs `ReliefSide::Back`) in `ReliefStack` and `ReliefLayersDock` auto-aligns `activeLayerIndex` to a layer on the selected side, preventing cross-side operations.
- **Direct Layer Paste & Viewport Synchronization:**
  - 3D Model paste strictly targets the active layer of the selected side (no automatic layer creation).
  - After mesh projection, `rStack.invalidateComposite()` is invoked to bust the composite cache, followed by `syncReliefToViewport()` and `m_viewport3D->update()` to render immediately without manual view adjustments.
- **Active-Layer-Only Reset (`Shift+Delete` / `ReliefStack::resetActiveLayer`):**
  - `Shift+Delete` flattens only the active layer's `HeightfieldMatrix` (`fill(0.0f)`) while preserving all other Front/Back layers, layer metadata, and full `Ctrl+Z`/`Ctrl+Y` Undo/Redo (recreating Front/Back default layers only if stack is empty).
- **Model & Active-Layer Z Envelope Inversion (`ReliefStack::invertZ` & `MainWindow::onInvertRelief`):**
  - `Model -> Invert Model Z` inverts each non-zero side (`Front`/`Back`) within its composite `[minZ, maxZ]` range (`z' = minZ + maxZ - z`) so positive models flip into negative molds without dropping below the Zero Plane or stock thickness.
  - `Relief -> Edit -> Invert Relief` and `ReliefLayersDock` context `Invert Z` invoke `ReliefLayer::invertZEnvelope()` strictly on the target layer (restoring legacy `isInvertZ` flags when toggled back to `Normal Z`).
- **Origin, Crop & `StockMaterial` Synchronization (`MainWindow::applyStockMaterialSync`, `ProjectDocument::cropModel`):**
  - Any origin/dimension change (`Viewport2D::setModelOrigin`, `WholeModel` Undo/Redo, or opening via `onPaste3DModel`/`onImportReliefFile`) synchronizes `m_document.stock()`, `Viewport3D` (`m_previewMeshDirty`), 2D rulers, toolpath docks, and open `Paste3DModelDialog::setStockMaterial()`.
  - `Model -> Crop Model` intersects closed vector(s) bbox with `stock.physicalBounds()`, preserves pixel density (`Option B`, clamped `[50, 16000]`), zeroes `Front`/`Back` relief outside non-rectangular contours via `ReliefFilters::zeroByVectors`, crops matrices via `HeightfieldMatrix::cropRegion`, translates vectors/bitmaps/TextEntities/guidelines non-destructively, marks calculated toolpaths `isOutdated`, and pushes 1 `WholeModel` Undo step.

## 5. Viewport Performance & Instant Rendering Invariants

- **Zero-Plane Short-Circuit (`isZero()`):**
  - Default Front/Back layers create valid but flat heightfields ($Z=0.0$).
  - `HeightfieldMatrix::isZero()` uses OpenMP/fast scan to detect flat matrices.
  - In `Viewport3D::setHeightfield()`, `m_hasHeightfield` is cleared if `hf.isZero()`, short-circuiting mesh generation in favor of `ZeroPlane`. For non-zero reliefs, `Viewport3D::updateMeshGeometry()` and async preview builders call `buildMeshBuffers(..., false)` to compact out flat $Z=0$ vertices/triangles (1:1 native fidelity on all relief geometry, with `renderZeroPlane()` also supporting `HeightSpectrum`); `ShapeEditor::apply` reuses ready GPU buffers via `commitPreviewHighlight()`.
- **Immediate Simulation Visual Update & Incremental VBO:**
  - Fast, All, and Select simulation flows invoke `setShowSimulation(true)`, `updateSimulationGeometry()`, `update()`, and `QCoreApplication::processEvents()`.
  - `Viewport3D::updateSimulationGeometry()` tracks `SimulationBlock::consumeDirtyRect()`, uploading only modified vertex rows via `m_simMeshVbo.write()` and rebuilding only touched `64x64` `SculptMeshTile`s (re-uploading `m_simMeshIbo` only on through-cut topology changes), while `renderActiveCutter()` caches tool geometry and translates via matrix.

## 6. Image-to-Relief, Smoothing & Async Native Live Preview (`Stage 3A/3B`)

- **8/16-bit Depthmap Conversion (`ImageReliefConverter`):**
  - Preserves native `QImage::Format_Grayscale16` precision (`uint16_t / 65535.0`), extracts `Luminance (Rec. 709)` / RGB / Alpha channels, maps 1:1 with `BitmapLayer::rotationDeg` and Y-axis flip (`QImage` row 0 = world top), and restricts `BlendMode::Replace` strictly to the bitmap's covered bounds.
  - Supports coverage-weighted pre-smoothing, `invert`, `zeroBackground`, non-linear monotonic Bas-Relief dynamic compression, and `gamma`.
- **Relief Smoothing (`ReliefFilters::smooth`):**
  - OpenMP separable Gaussian (`Uniform (Standard)`) and edge-aware separable bilateral (`PreserveDetails`), optionally masked to selected closed vectors (`RasterMask` in `[0, physicalW] x [0, physicalH]` local coords) with strict inward `featherMm` boundary blending.
- **Non-Destructive 3D Preview, Sample Cache & Async Native Worker (`ReliefPreviewSession` / `Viewport3D::buildMeshBuffers`):**
  - Composites candidate active-layer edits at **1:1 native resolution** (no draft downsampling) without mutating `ReliefStack` until `Apply`. Grids larger than `384 px` run `ImageReliefConverter` / `ReliefFilters::smooth` / `ShapeEditor` / Sobel VBO buffer builds off the UI thread (`std::atomic<uint64_t>` generation token cancels stale jobs). `ReliefImageSourceCache` preserves `NormalizedSampleGrid` across `Max Z`/`Base Z`/`BlendMode` tweaks; only the visible viewport updates in `Tabbed` mode; `Cancel` or `Esc` restores `syncReliefToViewport()`.
- **Parametric `ShapeEditor` (`Stage 4A` & Fast Distance Field):**
  - `ShapeEditor::precomputeDistanceField` tessellates `Arc`/`Bezier` spans adaptively (`clamp(0.20*min(dx,dy), 0.02, 0.15)`), builds exact scanline **even-odd** `insideMask`, bounds search radius via 2D separable EDT, and evaluates exact sub-pixel segment distance using a flat CSR 2D spatial grid (OpenMP 2.0); `ReliefUiController` caches `ShapeDistanceField` keyed by vector geometry + stock + grid size across F12 live-preview slider tweaks. `evaluateFromDistanceField` applies `Dome`/`Pyramid`/`Cone`/`Flat`, `DraftAngle`, `LimitMode`, and masks `ReliefCompositor::blendLayer` strictly inside selected contours.
- **Extrude & Multi-Section Two-Rail Sweep (`ReliefCurveUtils.hpp`, `ExtrudeEngine`, `TwoRailSweep`, `Stage 5B/5C`):**
  - Both engines tessellate `Line`/`Arc`/`Bezier` spans via shared `ReliefCurveUtils`, align to `stock.physicalBounds().minPoint`, and write masked `outCoverageMask` (`255` opaque, `0` untouched so $Z=0$ triangles remain omitted in `Viewport3D::buildMeshBuffers`). `ExtrudeEngine` supports `SquareMiter`/`Round`, `mirrorHalfProfile`, `endProfile` morph, and `zModulation`; `TwoRailSweep` supports `alignClosedSeam`, `sweepBetweenSpans`, multi-section cosine/linear lofting, and width-proportional Z scaling.
- **Spin/Turn, Weave, Texture, Offset, Emboss, Scale & Zero Inside/Outside (`Stage 6A/6B` / `9J.3`):**
  - `SpinTurnEngine` (`Spin` + `Turn`), `WeaveEngine` (BFS alternating Over/Under crossings + `invertCrossings`), and `TextureGenerator` (4 procedural patterns + multi-vector even-odd `RasterMask`) generate `stock.physicalBounds().minPoint`-aligned `outCoverageMask` (`0/255`) for `ReliefCompositor::blendLayer`. `ReliefFilters::offset`/`emboss`/`scale`/`zeroByVectors` preserve flat $Z=0$ floors, apply dual-band Bas-Relief boost (`emboss`), scale by `Factor` or `TargetHeight` (`scale`), and support even-odd vector clipping/zeroing with `featherMm`.
- **Interactive 3D Sculpting (`SculptEngine`, `Viewport3D`, `Stage 7A/7B`):** `SculptSession::applyStamp`/`applyStroke` align via `stock.worldToModel` (`Normal`/`RaiseOnly`/`LowerOnly`, `allowNegativeZ`, `SculptDirtyRect`, even-odd `RasterMask`). `Viewport3D::raycastHeightfieldRay` accelerates via `SculptCoarseMaxGrid` (`16x16` block-max DDA); `setSculptMeshMode(true)` uses sparse `64x64` tiles omitting flat `Z==0` quads and updates dirty rows/tiles via `glBufferSubData`.
- **16-bit PNG & Unified 3D Mesh Export (Cycle 2 Phase 2):** `ImageReliefConverter::toGrayscale16Image` exports native `Format_Grayscale16` PNGs mapping `[minZ, maxZ]` to `[0, 65535]` (0 on flat reliefs). `HeightfieldMatrix::exportObj` writes classic-locale shared-vertex `.obj` skipping flat `Z==0` cells (`skipFlatZero = true`); `Relief -> Export -> 3D Mesh...` defaults to `Wavefront OBJ (*.obj)` alongside `Binary/ASCII STL`, enforces the selected dropdown format/extension via `StlFileIO::normalizeMeshExportPath`, and prompts before exporting flat reliefs.
- **3D Relief Library (`AssetLibrary` / `StlFileIO::importObjFromData`, Cycle 2 Phase 5B):** Optional built-in `:/library/reliefs/` (currently empty by design; users create high-res reliefs via Shape Editor `F12` from Vector Library assets) and user `AppDataLocation/3d_library/` (`.obj`, `.stl`, `.rlf`) cache metadata (`.meta.json`) + CPU Phong-shaded thumbnails (`.png` in `.thumb_cache/`) and lazy-load meshes only on `Open in Paste 3D Model...`; both `Relief -> Export -> 3D Mesh...` and `saveActiveReliefToLibrary` cap grids via `HeightfieldMatrix::cappedForMeshExport(2000)` with `skipFlatZero = true`.

