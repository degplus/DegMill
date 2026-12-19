# DegMill Architecture - 03. Toolpath Filtering & Post-Processors

## 1. ToolpathArcFitter Architecture

The `ToolpathArcFitter` (`src/cam/ToolpathArcFitter.hpp` / `.cpp`) is a decoupled filter that replaces dense linear segments with circular arcs (`G2/G3`):

1. **Constant-Z Pass Segmentation:**
   - Traverses toolpath points; moves with $\Delta Z \ge 10^{-4}$ (plunges, ramps, lifts) or `Rapid` moves break sequences.
   - Only continuous cutting passes at constant Z are submitted to bi-arc fitting.
2. **3-Point Circle Calculation:**
   - Triplet $(P_A, P_M, P_B)$ evaluated via cross-product determinant $D = 2(x_A(y_M - y_B) + x_M(y_B - y_A) + x_B(y_A - y_M))$.
   - Collinear points ($|D| < 10^{-7}$) immediately fall back to linear evaluation.
   - Calculates circumcenter $(U_x, U_y)$ and radius $R = \text{hypot}(x_A - U_x, y_A - U_y)$.
3. **Validation & Rejection Filters:**
   - **Radius Bound:** $0.2\text{ mm} \le R \le 5000\text{ mm}$.
   - **Sweep Limit:** Angular sweep $\Delta\theta \le \pi$ ($180^\circ$) per arc span.
   - **Chord Sagitta:** Every subsegment must satisfy chord length $\le 2R$.
   - **Radial Deviation:** All intermediate points must satisfy $|d_k - R| \le tol$ (default $0.02\text{ mm}$).
   - **Slight Arc Remover:** Arc sagitta $s = |R - d_{\text{chord\_mid}}| \ge 0.005\text{ mm}$. Flat chords are kept as straight $G1$.

## 2. Post-Processor Engine (`PostProcessor`) & Native `.degpost`

The post-processor converts canonical `ToolpathPoint` sequences into controller-specific G-code using high-speed `<charconv>` formatting (locale-independent) and standalone JSON files in `postp/`:

| Family | Arcs Preset (`_Arcs_mm.degpost`) | Linear Preset (`_NoArcs_mm.degpost`) | Toolchange | Ext |
| :--- | :--- | :--- | :--- | :---: |
| **Mach3 / Mach4** | `Mach3 / Mach4 - Arcs (mm) (*.tap)` | `Mach3 / Mach4 - No Arcs (mm) (*.tap)` | Manual | `.tap` |
| **Mach3 ATC** | `Mach3 / Mach4 ATC - Arcs (mm) (*.tap)` | `Mach3 / Mach4 ATC - No Arcs (mm) (*.tap)` | Auto (`T M6`, `G43`) | `.tap` |
| **G-Code** | `G-Code - Arcs (mm) (*.tap)` | `G-Code - No Arcs (mm) (*.tap)` | Manual | `.tap` |
| **LinuxCNC** | `LinuxCNC - Arcs (mm) (*.ngc)` | `LinuxCNC - No Arcs (mm) (*.ngc)` | Auto (`T M06`) | `.ngc` |
| **GRBL** | `GRBL - Arcs (mm) (*.gcode)` | `GRBL - No Arcs (mm) (*.gcode)` | Manual (`M0`) | `.gcode` |
| **Syntec ATC** | `Syntec ATC - Arcs (mm) (*.nc)` | `Syntec ATC - No Arcs (mm) (*.nc)` | Auto (`T M06`, `G43`) | `.nc` |

## 3. Legacy .art / Reference Post-Processor Compatibility (`.con` Files)

- **Directive Parsing (`parseConText`):**
  - Parses Legacy/Legacy .art / Reference post-processor configuration files (`.con`).
  - Maps: `DESCRIPTION`, `FILE_EXTENSION`, `UNITS`, `LINE_NUM_START`, `START`, `RAPID_RATE_MOVE`, `FEED_RATE_MOVE`, `CW_ARC_MOVE`, `CCW_ARC_MOVE`, `END`.
- **Legacy .art / Reference Token Aliases:**
  - `[FILENAME]`, `[PROGRAM_NAME]` -> Program title.
  - `[XSIZE]`, `[YSIZE]`, `[ZMATERIAL]` -> Material block dimensions.
  - `[TOOLDESC]`, `[TOOL_NAME]` -> Tool description.
  - `[XH]`, `[YH]`, `[ZH]` -> Home position coordinates.
  - `[SAFE_Z]` -> Safe retraction clearance height.
  - `[S]`, `[F]`, `[T]` -> Spindle RPM, Feedrate, Tool Number.

## 4. Canonical 5-Line Header Standard

To ensure 100% universal compatibility across Mach3, Legacy .art / Reference, and industrial controllers without DRO parse errors:

```gcode
([PROGRAM_NAME])
(Material Size) (X=[MATERIAL_X], Y=[MATERIAL_Y], Z=[MATERIAL_Z])
(Tool Number:[T]) ([TOOL_NAME])
G17 G21 G49 G80 G90 G91.1
G0 Z[HOME_Z]
```

## 5. Clean Motion Kinematics & Multi-Tool ATC

- **No Initial Spurious Move:** Toolpath execution begins directly at Safe Z over the first plunge location; no prior rapid drop to $(0,0)$.
- **Zero Z Oscillation at End:** Tool retracts once to `homeZ`, then translates to `(homeX, homeY)`, followed by `M5`, `M30`, `M9`.
- **Multi-Toolpath ATC Merging:** When saving multiple toolpaths into one file with an ATC post-processor, tool changes (`T[T] M6`, `G43 H[T]`) are emitted strictly when tool number changes.
