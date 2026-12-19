# DegMill Architecture - 07. Quality Assurance & Golden Masters

## 1. Two-Tier Testing Strategy

DegMill uses a dual-layer testing pyramid combining diagnostic unit tests and Golden Master regression testing:

```
           ▲
          / \     Golden Masters (Tier 2)
         /   \    End-to-end G-code diff against approved reference files.
        /─────\
       /       \   Unit & Component Tests (Tier 1)
      /         \  Mathematical primitives, parsers, Clipper2, miniz, VCarve.
     ─────────────
```

| Layer | Implementation | Scope & Responsibility |
| :--- | :--- | :--- |
| **Tier 1: Unit Tests** | `tests/unit/test_geometry.cpp` | Validates isolated functions: math formulas, node types, Clipper booleans, miniz ZIP I/O, DXF/SVG parsing, V-carve anti-gouge limits. |
| **Tier 2: Golden Masters** | `tests/golden_masters/` | End-to-end comparison (point-by-point, line-by-line diff) of generated G-code and trajectories against user-approved canonical outputs. |

## 2. ToolpathSanityChecker Protocol

Per Rule 14 of `AGENTS.md`, all toolpaths submitted for verification undergo automated geometric validation:

- **Zero Island Penetration:** Verifies that no cut segment penetrates any protected island contour ($d \ge R_{\text{tool}} - \epsilon$).
- **Stock Boundary Containment:** Guarantees all cut points remain within stock boundaries ($X_{\min}, Y_{\min}, X_{\max}, Y_{\max}$).
- **Safe Z Clearance:** Rapid moves ($G0$) between disjoint shapes or islands must strictly maintain $Z \ge Z_{\text{safe}}$.
- **Floor Depth Limit:** Cutting moves cannot exceed nominal target depth plus tolerance.

## 3. Golden Master Testing Protocol (Rule 16)

The Golden Master testing system functions as an automated "git diff" for toolpath generation:

- **Storage Location:** Canonical reference files are saved in `tests/golden_masters/<module>/<case_name>.golden` (e.g. `tests/golden_masters/cam/pocket_raster.golden`).
- **User Authorization Invariant:**
  - An agent or developer can **ONLY** create or update a `.golden` file upon explicit user approval (*"esta ferramenta está legal / aprovado"*).
- **Line-by-Line Strict Diff:**
  - When `./build/test_geometry` executes, `verifyGoldenMaster` compares the newly generated G-code against the canonical file.
  - If any line differs (e.g. `G1` changed to `G2` in a raster scanline, or coordinate deviation $> 10^{-3}\text{ mm}$), the test fails with line-number diagnostics and blocks the task.
- **Zero Tolerance for Side Effects:**
  - Prevents refactorings, optimizations, or new features (such as 3D machining) from silently breaking pre-approved 2D toolpaths.

## 4. Test Execution & CI Automation

```bash
# Build test executable outside sandbox
cmake --build build --target test_geometry -j$(nproc)

# Run complete test suite (all 71+ unit & golden master tests)
QT_QPA_PLATFORM=offscreen ./build/test_geometry
```

The entire test suite executes in ~13 seconds, providing instant and complete regression protection before every commit or user delivery.
