# DegMill Memory - 2D Geometry, Vectors & Node Topology

## 1. Polyline & Node Invariants

- **Contour Orientation & Nesting:**
  - Exterior cutting boundary: Counter-Clockwise (CCW, `signedArea() > 0`).
  - Interior holes and islands: Clockwise (CW, `signedArea() < 0`).
  - Use `isContainedIn` / nesting depth: even depth = exterior cut perimeter, odd depth = internal hole/island.
- **Node Duplication Sanitization:**
  - Always sanitize closing nodes ($P_0 == P_{N-1}$) before geometric transforms, Voronoi extraction, or Clipper offsets.
  - Duplicate closing vertices cause null displacement vectors ($\Delta X = 0, \Delta Y = 0$) and division-by-zero in bisector calculations.
- **Arc Segments (`bulge` representation):**
  - Parameter `bulge` $= \tan(\theta / 4)$ where $\theta$ is the included angle.
  - Tangent continuity at arc endpoints requires rotating the incoming/outgoing vector by $\pm 2\arctan(\text{bulge})$.
- **Cubic Bézier Splines:**
  - Formed by end points $P_0, P_3$ and control handles $C_1, C_2$.
  - Normalized incoming and outgoing tangent vectors: $\vec{t}_{\text{in}} = \frac{P_3 - C_2}{\|P_3 - C_2\|}$, $\vec{t}_{\text{out}} = \frac{C_1 - P_0}{\|C_1 - P_0\|}$.
  - Tangent continuity threshold: $\vec{t}_{\text{in}} \cdot \vec{t}_{\text{out}} > 0.985$ denotes $C^1$ smooth continuity.

## 2. Clipper2 Integration, Offsetting & Booleans

- Use `Clipper2Lib::PathD` (double precision) for floating-point CAD vectors.
- CAD Vector Offset: Always normalize orientation with `!IsPositive(path)` to ensure positive delta is outward and negative is inward, run `InflatePaths(..., precision=4, arcTolerance)`, and reconstruct native G2/G3 arcs via `ArcFitter::fitArcs`.
- Concentric / Island Offset Parity: Polylines at even nesting depth (0, 2...) use `+delta` (outward expansion), while odd depth (1, 3... internal holes/miolos) automatically invert to `-delta` (inward shrinking) to thicken walls evenly without invading internal voids.
- Inset / Pocket offsetting: `Clipper2Lib::InflatePaths(paths, -step, JoinType::Miter, EndType::Polygon)`.
- Boundary offsetting: Positive inflate delta.
- Check intersection tolerance ($\epsilon = 0.08\text{ mm}$) to avoid false-positive edge crossings due to polygon discretisation.
- **Boolean Operations (Weld, Subtract, Intersect):** Pass raw discretized solution through `VectorDoctor::removeDuplicates(1e-4)` and `ArcFitter::fitArcs(tolerance=0.010, preserveSharpCorners=true, cornerAngleDeg=30.0)` to preserve native G2/G3 circular arcs with `bulge` and prevent polygon faceting.
- **Smooth Curve Close/Join ($C^1$):** Uses `startTangent()` / `endTangent()` with analytic velocity derivatives for arcs (`arcFromBulge`), Béziers and lines, with handles positioned at $d/3$.
- **Coincident Node Join:** Default tolerance $0.05\text{ mm}$, preserving arc bulges across seam nodes and supporting 2-node closed circles.

## 3. Node Editing & Span Conversion Topology

- **Cusp / Corner Node (`NodeType::Corner`):**
  - Incoming (`handleIn`) and outgoing (`handleOut`) tangent handles are strictly decoupled and independent.
  - Moving `handleIn` leaves `handleOut` untouched and vice-versa, allowing sharp cusps / quinas with custom curvatures.
  - Converting a straight node to Cusp initializes both handles towards adjacent nodes at $1/3$ span distance.
- **Span vs Node Separation:**
  - Converting a span to Line (`SegmentType::Line`) removes only `nA.handleOut` and `nB.handleIn` on that specific segment; opposite handles (`nA.handleIn`, `nB.handleOut`) remain untouched.
  - Hotkey `C` triggers Cut Vector (opens closed contour at cursor without closing or splits open contour); hotkey `R` triggers Remove Span (deletes hovered segment, opening closed contours or trimming/splitting open contours).
  - Smooth node conversion is `S`; symmetric is `Y`; insert node is `I`; delete node is `Del`/`D`.

## 4. Single-Line Stroke Fonts & True-Shape Nesting (Subphase 22.29 & 22.30)

- **Hershey SVG Vector Fonts:**
  - Self-contained minimalist stroke fonts (`HersheySans1.svg`, `HersheySerifMed.svg`, `HersheyScript1.svg`) bundled in `resources/fonts/` (`:/fonts/fonts/...`) with full ASCII and PT/ES diacritics; zero external OS font path dependencies (`README_FONTS.txt` preserves full Hershey/Hurt/McGuire/Oskay liberal-license credits).
  - Cap height grid normalization (`kCapHeightGrid = 662.0`).
  - `smoothStrokeLocked` locks straight structural runs (`> 142` grid units) and sharp corners (`> 58°`), aligning smooth straight-to-curve junctions (`<= 48°`) with exact $G^1$ tangency and fitting curved runs with tight Schneider cubic Béziers (`fitErr = max(0.015, 0.003 * heightMm)`) for `HersheySans`/`Serif`/`Script`; `SmoothArcs` converts Bézier spans into exact $G^1$-tangent circular biarcs (`SegmentType::Arc`, `bulge != 0`).
- **Parametric Text Entities:**
  - Persisted in `ProjectDocument::TextEntity` keyed by `groupId`. Double-click in canvas opens Text panel for immediate re-editing. Dissolving/ungrouping (`Ctrl+U`) converts entities permanently to CAD polylines.
- **AccuNest True-Shape Nesting (Contact Search):**
  - Replaces dense Cartesian grids with tangential anchor evaluation (corner anchors, part-to-part bounding boxes, and offset vertices).
  - Rotated hole transformation (`transformPartHoles`): holes are rotated with `rotDeg` and offset by `(-rBBox.minPoint + finalPos)` calculated from the rotated outline's bounding box, preventing miolo/inner contour detachment.
  - Rigid Group Entities (`groupId > 0`): vectors sharing the same groupId are treated as a single rigid part (`AssembledPart`), moving and rotating together identically.
  - Multi-sheet overflow: sheets tiled along $+X$ on infinite canvas with boundary rectangle polylines (operator can press `F9` to center in machine); unplaced parts in container nesting stacked vertically to the right of the container bounding box.
  - Multi-layer selection: preserves each polyline's original layer upon placement (`origRef.layerIndex`).
  - Toolpath safety: `nestInHoles` (Part-in-Part) defaults to `false` to avoid toolpath invasion into letter centers.
  - Default rotation step is $45^\circ$ (`computeBaseRotations`); steps $< 10^\circ$ display UI warning for 36+ angles evaluation. `NestPart::allowedRotations` defaults to empty `{}` so parts properly inherit the global rotation step.
  - Allow Part Mirroring: `config.allowMirroring` and `part.allowMirror` generate both normal and horizontal mirror candidates (`generateOrientations`), tracking `isMirrored` and mirroring holes via `transformPartHoles`.
  - Fast Collision & Containment: `ClipperEngine::checkCollision` and `isContainedIn` directly invoke Clipper2 without `ArcFitter` quadratic curve fitting overhead during collision evaluation.
  - Candidate Pruning: Candidate evaluation points sorted by Y prune immediately (`break`) when `pt.y > bestY` or `(pt.y == bestY && pt.x >= bestX)`.
  - Default isometric view is NumPad 1 (Front-Left / SW).
  - Boolean ops invariant: a closed arc "lens" (e.g. overlap of two circles) has only 2 nodes and MUST be kept by `ClipperEngine::booleanOperation` (never drop results with `< 3` nodes if they have curves); otherwise collision tests miss circle overlaps.
  - Clearance dilation in `checkCollision` uses `JoinType::Round` (Euclidean distance); container search adds tangential candidates around placed vertices.
  - Guillotine inside a container vector: shelves computed in container-bbox local coordinates, each candidate validated with `isPolygonInsideBoundary` against the margin-inset container; single container (no extra sheets).
  - `Polyline::reverse()` closed-polyline bulge mapping `(n + n - 2 - i) % n` is CORRECT (nodes are reversed in place); do not change.
  - Golden masters: `tests/golden_masters/nesting/` (container circles, guillotine container).

## 5. Bitmap Vectorization (`BitmapTracer`, Stage 2)

- **Thresholding & Quantization:** `calculateOtsuThreshold()` uses histogram plateau tie-averaging (`midT + 1`) so crisp `{0, 255}` binary scans never evaluate to `0`. `quantizePaletteRGBA()` performs median-cut + 5-pass k-means (`2..16` RGB colors sorted dark→light, `255` transparent) and traces combined selected swatch masks via `traceSelectedPaletteColors()`.
- **Native C++20 Dual-Grid & Curve Pipeline (`traceBinaryMask`):** Replaces third-party raster tracers with 100% proprietary dual-grid 4-connected contour extraction (left-turn saddle separation, zero self-intersection), adaptive 3x3 `[1,2,1]/4` pre-smoothing on non-binary inputs (`optTolerance >= 0.05`), exact integer `turdSize` despeckle, global DP optimal $\pm 0.5\text{ px}$ corridor polygon solver ($O(1)$ prefix-sum chord penalty) + orthogonal least-squares subpixel adjustment, scale-invariant $\alpha$ `cornerThreshold` detection, recursive Schneider $G^1$ cubic Bézier fitting (`optTolerance`), and $G^1$-tangent Bézier merging. With `preserveCurves = true`, emits native `Node2D` cubic Béziers (`SegmentType::Bezier`, `handleIn`/`handleOut`, $C^1 > 0.985 \to \text{Smooth}$) in `[0..height]` bounds; `mapPixelPolylinesToWorld()` applies world scale/rotation and `sanitizeAndOrientPolylines()` (collapse $\le 0.01\text{ mm}$ + `CCW` exterior / `CW` interior parity) for `Offset`, `Fillet`, and `CAM`.

## 6. CNC Halftone Geometry (`HalftoneEngine`, Stage 3.5A)

- **Physical 1:1 Sampling & Vector Masking:** Samples `BitmapLayer` 8/16-bit luminance (Rec. 709, transparent $\to 1.0$) with inverse `-rotationDeg` and world-to-image Y-flip, plus optional `ClipperEngine` / even-odd closed vector boundary masking (preserving holes/islands).
- **Vector Outputs (`HalftoneEngine::generateVectors`):** `GridDots` and `StaggeredDots` ($\Delta v = \text{pitch}\cdot\sqrt{3}/2$, area-weighted $\sqrt{I}$) emit CCW `Polyline::createCircle`; `LineScan` emits CCW closed variable-width ribbons sanitized via `VectorDoctor::removeDuplicates`; `SineWave` emits open smooth wave polylines.

## 7. Vector Direction Overlay & Reverse (`Shift+R`, Stage 5A)

- **Start Node & Flow Indicators (`Viewport2D::drawVectorDirectionOverlay`):** Toggled manually via `View -> Show Vector Direction` (`m_showVectorDirection`) or forced temporarily while `Extrude` / `Two-Rail Sweep` panels are open (`setDirectionalToolsOverlay`). Renders crisp Start Node squares and Start$\to$End directional chevrons (respecting per-vector `reverse` flags without mutating geometry).
- **`Viewport2D::reverseSelectedVectors()` (`Shift+R` / Menu / NodeEdit Context):** Reverses vertex/handle/bulge winding in place via `Polyline::reverse()`, remaps `m_selectedNodes` (`NodeRef::nodeIndex`) on open/closed curves, pushes `ActionDomain::Vector` Undo state, and emits `vectorsModified()` (note: while `NodeEdit` active, `R` stays Remove Span while `Shift+R` reverses contours).

## 8. Safe SVG/DXF Inspection & Vector Library (Cycle 2 Phase 5A)

- **Streaming SVG Importer (`CadFileIO::importSVG` / `inspectVectorFile` / `detectVectorFileFormat`):** Uses `QXmlStreamReader` (`setNamespaceProcessing(false)`), sniffs XML/DXF/ZIP/CFBF headers for extensionless files, parses `<defs>`/`<symbol>` + `<use>` (`href`/`xlink:href`), `A`/`a` compact flags, `T`/`t`, non-uniform arc+line transforms without node duplication, elliptical rounded `<rect>` (`rx != ry`), `preserveAspectRatio`, explicit `px` (96 DPI), and local units (`mm`/`cm`/`in`/`pt`/`pc`). Always set `outMeta.valid = true` on `<svg>` before `unitModeToMmScale`.
- **`.degvec` Native Asset Format (`AssetLibrary`):** Preserves `SegmentType::Arc` (`bulge`) and `SegmentType::Bezier` handles normalized to `(0, 0)` across built-in (`:/library/vectors/`, 25 built-in assets across `Frames & Borders`, `Corners`, `Flourishes & Rosettes`, `Badges & Shields`) and user (`AppDataLocation/vector_library/`, supporting `.degvec`, `.svg`, `.dxf`) catalogs.

## 9. Native Trim Engine (`TrimEngine`, Phase 10.0)
- **Native Exact Vector Trimming:** `TrimEngine` (`src/geometry/TrimEngine.hpp/.cpp`) uses normalized line/cubic-Bezier spans (`Polyline::arcToBeziers` + `CubicBezier::subdivide`/De Casteljau `portion`, recursive adaptive bbox + Newton + tangent-projection fallback, `collectCurveOverlapAndTangencyHits` suppressing interior overlap points while preserving endpoints/separation bounds, full-overlap open-path trimming, `selfCrossings`, and `snapTol` endpoint touches) paired with multi-candidate cursor matching and bounded `snapTol` (`[0.05, 0.35]`) in `Viewport2D::evaluateTrimAt`/`trimAt`.


