# DegMill Architecture - 04. 3D Physical Simulation Engine (Dexel)

## 1. Simulation Architecture & Data Model

DegMill includes an in-process, high-fidelity physical stock simulation engine based on a dexel heightfield kernel (`src/cam/SimulationBlock.hpp` / `.cpp`):

```
Toolpath Points (G0, G1, G2, G3)
            │
            ▼
Analytical Arc Interpolator (10 deg steps)
            │
            ▼
Swept Volume Generator (Tool Profile Subtraction)
            │
            ▼
SimulationBlock (Voxel Heightfield Grid)
            │
            ▼
Real-Time Mesh / OpenGL Viewport3D Rendering
```

## 2. Stock Material Representation (`SimulationBlock`)

- **Voxel Column Heightfield:**
  - Stock represented as a dense 2.5D grid of height columns covering workpiece width, height, and thickness.
  - Initialized to flat top surface $Z = 0.0$ and bottom floor $Z = -Z_{\text{thickness}}$.
- **Tool Swept Volume Subtraction:**
  - For each linear segment $(P_0, P_1)$, discards moves above `zTop`, computes exact 2D capsule horizontal scanline spans (`computeCapsuleScanlineWorldX`), skips pixels already deeper than `minCutZFloor`, and carves minimum height using direct row pointers:
    $$Z_v = \min(Z_v, Z_{\text{tool}}(X_v, Y_v))$$
  - Batch trajectories (`applyToolpath`, `SimulationPlayer::skipToEnd`, `seekToSegment`) run through `SimulationBlock::applySegmentsBatch()` using deterministic OpenMP 2.0 horizontal strips (`32` rows/strip) and track `SimDirtyRect` bounds.

## 3. Physical Tool Profiles & Cut Subtraction

| Tool Type | Mathematical Profile $Z_{\text{tool}}(r)$ | Description |
| :--- | :--- | :--- |
| **End Mill (Flat)** | $Z = Z_{\text{tip}}$ for $r \le R_{\text{tool}}$ | Cylindrical flat cutter. |
| **Ball Nose** | $Z = Z_{\text{tip}} + R_{\text{tool}} - \sqrt{R_{\text{tool}}^2 - r^2}$ | Spherical hemispherical tip. |
| **V-Bit / Conical** | $Z = Z_{\text{tip}} + r / \tan(\alpha / 2)$ | Conical angle $\alpha$, radius clamped to tool diameter. |
| **Tapered Ball Nose** | Spherical cap ($r \le R_{\text{tip}}\cos\alpha$) + tangent cone $\alpha$ | Strictly clamped to shank radius ($r \le D / 2$). |
| **Bull Nose** | Flat center with corner fillet radius $r_{\text{corner}}$ | Toroidal corner radius cutter. |
| **Roundover** | Flat tip ($r \le d_{\text{tip}}/2$) + $Z_{\text{tip}} + \sqrt{R^2 - (r_{\text{outer}} - r)^2}$ | Concave quarter-circle moulding cutter (`tipDiameter`, `cornerRadius`, `cutHeight`). |
| **V-Bit / Engraving** | Truncated cone `Z(r) = z + max(0, r - tipR) / tan(alpha/2)` | Uses unified `effectiveTipDiameter() * 0.5` flat pilot tip; `Viewport3D` renders `addFrustum` when `tipR > 0`. |
| **Form Tool** | 256-bin radial LUT sampled from right half-profile `(r, z, bulge)` nodes | Arbitrary custom profile with exact arc evaluation and $O(1)$ pixel subtraction. |

Solid 3D cutter previews in `Viewport3D::renderActiveCutter` match every profile above using revolved `addFrustum` meshes (`shankRadius` clamped cleanly for large roundover/form profiles).

## 4. Analytical Arc Interpolation Invariant

- **Zero Chordal Gouging ("Anti-Chaveta"):**
  - Solid simulation does not approximate circular arcs (`ArcCW` / `ArcCCW`) as single chords.
  - Arcs are analytically tessellated into fine angular steps of maximum $10^\circ$ ($\Delta\theta \le \frac{\pi}{18}$).
  - Guarantees 100% round pockets, smooth fillet corners, and eliminates chordal gouging in solid simulation.

## 5. Pure Vertical Plunges & Drilling Invariant

- **Drilling Hole Depth Calculation:**
  - For pure vertical motions ($lenSq < 10^{-12}$ in XY), height evaluation strictly uses $\min(P_0.z, P_1.z)$ rather than defaulting to start height.
  - Guarantees drilling cycles carve circular holes to exact target depth in solid stock.

## 6. Simulation Playback, Fast Mode & Incremental GPU Rendering

- **Playback & Fast Simulation (`SimulationPlayer` / `CamUiController`):**
  - `SimulationPlayer` (`src/cam/SimulationPlayer.hpp` / `.cpp`) drives interactive `Play`, `Fast Forward`, `Step`, `Seek/Scrub`, and `Skip to End` playback using `SimulationBlock::appendToolpathSegments` and `applySegmentsBatch`.
  - Fast simulation flows (`Simulate Toolpath (Fast)`, `Simulate All`, `Simulate Selection`) run via `CamUiController::runFastSimulationBatch()` with `40 ms` throttled `QApplication::processEvents()` and progress updates so UI responsiveness never bottlenecks segment throughput.
- **Incremental GPU Upload & Color Coding (`Viewport3D`):**
  - `Viewport3D::updateSimulationGeometry()` consumes `SimulationBlock::consumeDirtyRect()`, uploading only modified Sobel/position rows via `m_simMeshVbo.write()` (`glBufferSubData`) and rebuilding touched `64x64` `SculptMeshTile`s (updating `m_simMeshIbo` only on through-cut topology changes).
  - `Viewport3D::renderActiveCutter()` caches tool/collet geometry locally and translates via model matrix uniforms.
  - Unique cut colors assigned per tool to visualize roughing vs. finishing operations.

---

## 7. Parametric `ShapeEditor`, `Z == 0` 1:1 Compaction & Non-Destructive Live Preview (Stage 4)

- **World-Aligned Multi-Vector `ShapeEditor` (`src/relief/ShapeEditor.hpp/.cpp`):**
  - `generateShapeContribution` and `applyToMatrix` map closed world contours and `coneCenter` via `StockMaterial::physicalBounds().minPoint`, tessellate `Arc` (`bulge`) and cubic Bézier spans (`flattenClosedPolylineLocal`), evaluate **even-odd** parity across multiple contours to preserve internal islands/holes within the combined `BoundingBox2D` (OpenMP + segment AABB rejection), clamp sidewalls via `DraftAngle` from `0 mm` (`distEdge / tan(draft)`), and apply `ReliefCompositor::blendLayer` strictly through the binary `coverageMask` so `Replace`/`MergeLow`/`Multiply` never overwrite surrounding relief pixels.
- **1:1 Native Mesh Compaction & Preview Highlight (`Viewport3D`):**
  - `Viewport3D::buildMeshBuffers(..., false)` compacts out flat $Z=0$ vertices and triangles while keeping 100% 1:1 native resolution on all non-zero relief geometry and boundary transition cells; `renderZeroPlane()` also renders `HeightSpectrum` at $Z=0$ so toggling `Show Zero Plane` requires zero mesh rebuilds.
  - Live preview diffs against `ReliefStack::cachedComposite()` populate `a_previewWeight` (`m_meshPreviewWeightVbo`), blending unapplied delta regions with `Paste 3D` metallic silver-blue shading (`0.90` opacity) until `Apply` (`commitPreviewHighlight()`) commits to solid material without rebuilding GPU buffers.

## 7. Extrude Relief & Multi-Section Two-Rail Sweep (Stage 5B & 5C)

- **Shared Curve & Profile Kernel (`src/relief/ReliefCurveUtils.hpp`):**
  - `appendSpanTessellated()` and `tessellatePolylinePoints()` uniformly tessellate `Line`, `bulge` arcs (`Polyline::arcToBeziers`), and cubic Béziers, while `SampledReliefProfile` evaluates height $Z(v) = y - y_{\min}$ (supporting vertical shoulder walls above $y_{\min}$ and normalized $0..1$ `Z Modulation`).
- **`ExtrudeEngine` (`src/relief/ExtrudeEngine.hpp/.cpp`):**
  - Sweeps open `startProfile` along multiple open/closed `driveCurves` (normalized arc-length parameter $u \in [0, 1]$ divided by `totalLen`) supporting `Left`/`Center`/`Right` alignment, `SquareMiter` sharp corners vs `Round` corners, `mirrorHalfProfile`, linear `endProfile` morphing, `zModulationCurve`, non-destructive `reverseDrive`/`flipStartProfile`/`flipEndProfile`, and masked `ReliefCompositor::blendLayer` composition (`0/255` coverage mask keeping $Z=0$ triangles compacted out).
- **`TwoRailSweep` (`src/relief/TwoRailSweep.hpp/.cpp`):**
  - Extends swept surface generation with arc-length and span-index (`sweepBetweenSpans`) rail sampling, closed-loop seam alignment (`alignClosedSeam` + `closedSeamShift`), multi-section `crossSections` interpolation (`smoothSectionBlend` cosine or linear), `Proportional` Z scaling via `widthAtU / evaluateLoftedProfileWidth(...)` (preventing narrow-tip scaling spikes), and masked `BlendMode` compositing.

## 8. Spin/Turn, Weave, Texture & Relief Editing Filters (Stage 6)

- **`SpinTurnEngine` (`src/relief/SpinTurnEngine.hpp/.cpp`):**
  - Revolved (`Spin`, configurable `[startAngleDeg, sweepAngleDeg]`) and symmetric linear lathe (`Turn`) heightfield generation from open vector profiles aligned to `stock.physicalBounds().minPoint`, supporting `Flip Profile`, `Reverse Axis`, `Mirror Half-Profile`, `Z Scale`, `Z Offset`, `BlendMode`, and `0/255` `outCoverageMask`.
- **`WeaveEngine` (`src/relief/WeaveEngine.hpp/.cpp`):**
  - Detects ribbon segment crossings and self-intersections with BFS alternating *Over/Under* graph propagation and smooth cosine transitions, `Invert Crossings`, `Domed`/`Bevelled`/`Flat` profiles, `Round`/`Square` corners, and masked compositing.
- **`TextureGenerator` & `ReliefFilters` (`src/relief/TextureGenerator.*`, `src/relief/ReliefFilters.*`):**
  - `TextureGenerator` supports multi-vector closed `maskVectors` with even-odd `RasterMask` parity, world-to-stock alignment, and `outCoverageMask`.
  - `ReliefFilters::offset()` provides 3D spherical shell dilation/erosion (preserving flat $Z=0$ floors on positive reliefs) or vertical shift; `ReliefFilters::emboss()` applies logarithmic Bas-Relief macro compression combined with dual-band (`mid` + `fine`) detail boost; `ReliefFilters::zeroByVectors()` flattens strictly `Inside` or `Outside` closed contours with optional inward `featherMm`.
- **Interactive 3D Sculpting Engine (`SculptEngine` & Sparse Tile GPU Pipeline, Stage 7):**
  - `SculptSession::applyStamp()` / `applyStroke()` convert world brush coordinates via `stock.worldToModel()` (honoring arbitrary stock origins), evaluate precomputed even-odd `RasterMask` contours (`buildClipMask()`), support `SculptHeightMode` (`Normal`, `RaiseOnly`, `LowerOnly`) and `allowNegativeZ`, pad scratch reads for `Smooth`/`Smudge`, and track exact `SculptDirtyRect` bounds.
  - `Viewport3D::raycastHeightfieldRay()` accelerates ray-heightfield intersection with a `16x16` block-max `SculptCoarseMaxGrid` DDA and 8-step bisection; `setSculptMeshMode(true)` renders a sparse `64x64` `SculptMeshTile` mesh omitting flat `Z == 0` quads (`glPolygonOffset` on `ZeroPlane`) and uploads only dirty Sobel/position rows + modified tile indices via `glBufferSubData`.

## 9. Mesh Export Resolution Cap, Fast Buffer OBJ Parser & 3D Library Cache (Cycle 2 Phase 5B)

- **Export Grid Resolution Cap (`HeightfieldMatrix::cappedForMeshExport`):**
  - Both `Relief -> Export -> 3D Mesh...` (`MainWindow::onExport3DMesh`) and `3D Library -> Save Active Relief as .OBJ` (`AssetLibrary::saveActiveReliefToLibrary`) apply `cappedForMeshExport(2000)`. Matrices with `max(width, height) <= 2000` export 1:1 untouched; larger grids proportionally downsample to `<= 2000 px` on the longest side while keeping `m_physicalWidth`/`m_physicalHeight` intact and preserving `Z == 0` background cells strictly `0.0f` for flat-floor triangle omission (`skipFlatZero = true`).
- **Fast Buffer Mesh Parsing & GPU Backface Culling (`StlFileIO`, `Viewport3D`):**
  - `StlFileIO::importObj`, `importObjFromData`, `importStl`, and `importStlFromData` parse in-memory buffers using `std::from_chars` (`parseObjFromBuffer` / `parseStlFromBuffer`), avoiding per-line `std::istringstream` overhead.
  - `Viewport3D::renderReliefMesh()` locally enables `GL_CULL_FACE` (`GL_BACK`) around the relief draw call (restoring off-state immediately afterwards) for smoother rotation on dense 3D meshes.
- **CPU 3D Library Thumbnails & `.meta.json` Cache (`AssetLibrary`):**
  - `AssetLibrary::renderHeightfieldThumbnail()` renders deterministic `160x160` shaded PNG previews into `.thumb_cache/` alongside `.meta.json` sidecars (`W x H x Z`, face/triangle counts, unit metadata), pre-seeded upon saving a relief so library tabs switch and scroll without parsing `.obj` payloads upfront.
  - `AssetLibrary::defaultReliefCategories()` provides `Coats of Arms & Shields`, `Corners`, `Flourishes & Rosettes`, `Frames & Mouldings`, and `User 3D Library`; built-in `:/library/reliefs/` ships empty by design so users sculpt high-resolution reliefs directly from Vector Library shapes via `ShapeEditor` (`F12`).
