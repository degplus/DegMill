# DegMill Architecture - 06. Document I/O & File Formats

## 1. Native File Architecture (`.deg`)

The native `.deg` file format is a lightweight, high-performance compressed container:

- **Storage Container (`miniz`) & Progress Callback:**
  - Standard PKZIP compression wrapping structured JSON streams, providing instant loading and tiny file sizes.
  - `ProjectDocument::saveToFile`/`loadFromFile` and `writeZipPackage`/`readZipPackage` emit monotonic `ProgressCallback(percent, stage)` updates (`0–100%`) across archive creation, metadata/vector JSON, PNG bitmap encoding/decoding, compressed relief matrices, and finalization.
- **Internal Stream Layout:**
  - `manifest.json`: File format version, creator build metadata, timestamp.
  - `model.json`: Document width, height, resolution, units (mm/inches).
  - `stock.json`: Workpiece dimensions ($X, Y, Z$) and Z-Zero reference position (Top vs. Bed).
  - `vectors.json`: Layer hierarchy, groups, polylines, node coordinates, tangent handles, and holding tabs.
  - `bitmaps.json` + `bitmaps/layer_<i>.png` (optional): 2D reference bitmap layers with world bounds, rotation angle, physical DPI metadata, per-layer contrast/opacity, custom rotation pivot offset (`pivotOffsetX/Y`), and lossless PNG raster streams (backwards-compatible with legacy `.deg` files lacking `bitmaps.json`).
  - `toolpaths.json`: Strategy parameters, safe Z, home coordinates, feeds, speeds, and tool definitions.
  - `relief.raw` (optional): Raw floating-point heightmap buffer for 3D reliefs.

## 2. Legacy .art / Reference Binary Ingestion Engine (`.art`)

DegMill features a native binary ingestion engine for Legacy `.art` project files (`src/io/LegacyArtReader.cpp`):

```
OLE Compound Document Stream
            │
            ▼
Root Storage & Stream Traversal
            │
            ├─► "VectorDocument" Stream (CAD Contours)
            │         │
            │         ▼
            │   CAD Vector vs Wireframe Separation
            │   (Stops at CVectorToolpath Marker)
            │
            └─► "Data2" Stream (Toolpath Trajectories)
                      │
                      ▼
                Multi-Block Trajectory Ingestion
                (0xFFFFFFFF Block Headers)
```

## 3. Vector vs. Wireframe Separation & Attribute Headers

- **Header-Before-Segments Order (`VectorDocument`):**
  - Each CAD contour or group container writes a canonical `08 ff ff ff` attribute header (carrying `boundingBox`, `layerId`, and `16B GUID`) **before** its geometry segments (`0x06`/`0x02`/`0x08`/`0x04`):
    - Standard records (`62` bytes, `+37 == 00 00`): `layerId` at `+42`, `GUID` at `+46`.
    - Parametric shape records (`98` bytes, `+37 == 01 01`): `layerId` at `+78`, `GUID` at `+82`.
  - Toolpath display wireframes carry `layerId >= 9000` (both before and after CAD geometry) and are filtered out cleanly in `parseVectorDocumentData`.
  - Unconsumed hierarchy containers (`Block`, `Line`, `Character`, `FeatureGroup`) and `MULTI-0x06` compound headers preserve secondary child contours without stealing the subsequent header and populate `guidToGroupRefs` for bounding-box group matching.

## 4. Multi-Block Trajectory Decoding (`Data2`)

- **Block Structure:**
  - Trajectory points in the `Data2` stream are chunked across multiple blocks prefixed by magic marker `0xFFFFFFFF` followed by `uint32_t count`.
- **Traversal & Reconstruction:**
  - Reader traverses all sequential blocks (`etype \in {0, 1, 4}`), extracting cutting coordinates, Z depths, motion types (Rapid, Linear, ArcCW, ArcCCW), and reconstructed feed rates.

## 5. Universal Undo/Redo System

Per Rule 9 of `AGENTS.md`, DegMill enforces a universal Command Pattern for all modifying operations:

- **Reversible Transactions (`QUndoCommand` / `QUndoStack`):**
  - **Vector Operations:** Node movement, adding/deleting nodes, curve transformations, boolean cuts, bitmap vectorization into active vector layer.
  - **Bitmap Operations (`ActionDomain::Bitmap` & `ActionDomain::WholeModel`):** Import, clipboard paste, display adjustments, move/scale/rotate/pivot changes, layer stack edits, and lockstep model transforms (preserving padlock states across geometry undo/redo).
  - **CAM Operations:** Creating, deleting, or recalculating toolpaths.
  - **Relief 3D Operations:** Relief reset, scaling, inversion, sculpting, and merging.
- **Shortcuts:** Universal `Ctrl+Z` (Undo) and `Ctrl+Y` / `Ctrl+Shift+Z` (Redo) supported across all modes.

## 6. Legacy Toolpath Reference Ingestion (`OA_TOOLPATH_MANAGER`)

- `LegacyArtReader::loadArtFileToolpathReferences` decodes `OA_TOOLPATH_MANAGER` (`.htm` strategy tags, `tpmDB_*Tool` geometry including `0x80xx` dynamic backreferences, recursive LIFO `wuNamedValueList` fields, `CVectorIdList`, and UTF-16 `SelectedVectorIds`) paired with `ToolpathData` trajectories, resolving CFBF root storages structurally via `findLegacyProjectRootStorage()` without external brand literals.
- Linked vector resolution prioritizes exact `guidToGroupRefs` expansion and unit contour GUID lookup, complements partial multi-GUID matches, and falls back to hardened geometric matching (including `Profile2D` clearance checks and interior/outside-offset `Pocket2D` matching), serializing `is_legacy_reference` and `legacy_metadata` cleanly in `.deg` `toolpaths.json`.
