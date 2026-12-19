# DegMill Architecture - 08. Icon Design System & Visual Identity

## 1. Design System Overview & Philosophy

DegMill establishes a clean, technical CAD line-art aesthetic inspired by modern high-precision technical CAD interfaces, completely departing from early-2000s skeuomorphic styles (heavy plastic 3D bevels and saturated cyan gradients).

The visual language balances:
1. **Geometric Precision:** Razor-sharp vectorized contours with consistent line weights.
2. **Instant Cognitive Recognition:** Iconic CAD primitives with distinctive control nodes.
3. **Harmonious Brand Accent:** The signature **Mechanical Amber / Ouro Velho** (`#FF8C00` / `#D97724`) derived directly from the official DegMill brand identity.

---

## 2. Geometric Grid & Anatomy

All icons are authored on a canonical vector grid:

| Parameter | Value | Specification & Rationale |
| :--- | :--- | :--- |
| **Grid Canvas (SVG viewBox)** | `0 0 32 32` | Canonical coordinate plane allowing clean integer division without fractional distortion. |
| **Active Artboard Area** | `26 x 26 units` | Internal drawing area bounded with 3-unit optical breathing margin (`x="3" y="3" width="26" height="26"`). |
| **Standard Grid Button** | `36 x 36 px` | Physical click target area ensuring ergonomic hit testing (`m_buttonSize = 36`). |
| **Displayed Icon Size** | `30 x 30 px` | Rendered icon dimension (`m_buttonSize - 6`), providing a clean 3px margin frame. |
| **Hover Feedback** | `rgba(255, 255, 255, 0.08)` | Subtle translucent white fill, `border: none`, `border-radius: 4px`. |
| **Checked / Active State** | `rgba(217, 119, 36, 0.08)` | Strict borderless amber tint (8% opacity), `border: none`, `border-radius: 4px`. |
| **Dock Card Background** | `#18181B` | Velvet dark graphite container with embedded internal title (`border-left: 3px solid #D97724`). |

### Stroke Anatomy & Line-End Invariant
* **Primary Stroke Width:** Strictly **1.2px** (`stroke-width="1.2"`).
* **Secondary / Guide Width:** Strictly **0.8px** (`stroke-width="0.8"`).
* **Line Caps & Joins:** Strictly `round` (`stroke-linecap="round" stroke-linejoin="round"`).
* **Control Nodes:** Pure solid fill (`#D97724` active, `#E4E4E7` neutral) with `stroke: none`, eliminating dark borders.
* **Borderless QSS Invariant:** No borders (`border: none`) in normal, hover, pressed, or checked states.

---

## 3. Color Palettes by Theme Mode

### 3.1 Dark Theme (Primary UI Theme)

| Element | Hex Color | Role |
| :--- | :--- | :--- |
| **Base Vector Stroke** | `#E4E4E7` | Satin technical white; smooth, non-glaring legibility against dark slate surfaces. |
| **Active / Focal Control Node** | `#D97724` | Solid Mechanical Amber / Ouro Velho; marks active vertices, cutting flutes, and focus. |
| **Inactive / Neutral Vertex** | `#E4E4E7` | Solid satin white vertex indicator (zero blackness). |
| **Guide / Construction Line** | `#A1A1AA` (dashed, 0.8px) | Hairline auxiliary geometry reference lines. |

### 3.2 Light Theme (Minimalist Flat Mode)

| Element | Hex Color | Role |
| :--- | :--- | :--- |
| **Base Vector Stroke** | `#18181B` | Pure technical charcoal; maximum contrast on clean white surfaces (`#FFFFFF`). |
| **Active / Focal Control Node** | `#D97724` | Consistent Amber brand accent across all theme variants. |
| **Inactive / Secondary Vertex** | `#18181B` | Solid charcoal node indicator. |
| **Guide / Construction Line** | `#A1A1AA` (dashed, 0.8px, opacity 0.6) | Subtle construction aid line. |
| **Button Hover / Checked** | `#EEEEEE` | Borderless subtle gray hover and checked state (`border: none`). |

---

## 4. Canonical Primitives Reference

The following templates define the canonical geometric structure for vector tool creation icons:

### 4.1 Single Line / Polyline (`line.svg`)
* **Guide line:** `(6, 26)` to `(26, 6)`, dashed, opacity 0.5.
* **Main segment:** `(7, 25)` to `(25, 7)`, round caps.
* **Start node:** Inactive square vertex at `(4.5, 22.5)` of size `5.5 x 5.5`.
* **End node:** Active Amber square vertex at `(22.0, 4.0)` of size `5.5 x 5.5` with white center.

### 4.2 Rectangle (`rect.svg`)
* **Geometry:** Centered rectangle `x="6" y="9" width="20" height="14" rx="1"`.
* **Nodes:** Diagonal opposite nodes in Amber at top-left `(4.5, 7.5)` and bottom-right `(23, 20.5)`.

### 4.3 Circle (`circle.svg`)
* **Geometry:** Center `(16, 16)`, radius `10`.
* **Nodes:** Center point in solid Amber radius `2`.

### 4.4 Diagnostic / Vector Doctor (`doctor.svg`)
* **Geometry:** Outer circular badge radius `10`.
* **Accent:** First-aid medical cross centered at `(16, 16)` in solid Amber stroke.

---

## 5. Qt Implementation & HiDPI Scaling Rules

* **Vector Engine:** All new icons must be authored in `.svg` format and rendered via `QSvgRenderer` or `QIcon` SVG plugin.
* **HiDPI / DPR Awareness:** In Qt 6, Device Pixel Ratio (DPR) handles 4K scaling automatically. Line weights scale by pixel density rather than multiplying logical stroke thickness, preserving fine surgical sharpness across all displays.
* **Cross-Qt SVG Markup Invariant:** Never mix inline `style="..."` on elements using CSS classes (e.g. `class="stroke-accent"`). Inline styles discard class properties in Qt 6.4's SVG Tiny parser; pure classes or full presentation attributes ensure universal compatibility across Qt 6.4 (Ubuntu) and Qt 6.7+ (Kubuntu LTS).

---

## 6. Form Controls & Subcontrol Indicators

* **Checkboxes (`check.svg`):** Razor-sharp vector checkmark rendered in white (`#FFFFFF`) on Amber active state (`#D97724`), eliminating generic OS glyphs.
* **Radio Buttons (`radio-dot.svg`):** Centered circular solid dot (`#D97724`) within dark recessed housing (`#141416`).
* **Spinbox Increments (`spin-up.svg`, `spin-down.svg`):** Precision chevrons in light gray (`#A1A1AA`) transitioning to pure white (`#FFFFFF`) on hover (`spin-up-hover.svg`, `spin-down-hover.svg`), guaranteeing high contrast and legibility on dark parameter inputs (`#101013`).

---

## 7. Asset Hygiene & Canonical Registry

* **Canonical QRC Index:** All active icons must be indexed in `resources/resources.qrc`.
* **Zero PNG Duplicates:** Obsolete raster copies (`.png`) are prohibited when native `.svg` equivalents exist.
* **Folder Hierarchy:** Active icons reside strictly in `resources/icons/vectors/`, `cam/`, `view/`, `file/`, or `common/`. Duplicate copies across folders are eliminated.
* **Stage 0, Stage 3.5, Stage 4, Stage 5, Stage 6 & Stage 7 CAM / Bitmap / Relief SVGs:** Pure SVG assets (`cam/toolpath-recalculate.svg`, `cam/2dtp_roundover.svg`, `cam/tool_roundover.svg`, `cam/tool_form.svg`, `bitmap/bitmap-halftone.svg`, `relief/ShapeDome.svg`, `relief/ShapePyramid.svg`, `relief/ShapeCone.svg`, `relief/ShapeFlat.svg`, `relief/ReliefExtrude.svg`, `relief/ReliefTwoRailSweep.svg`, `relief/ReliefSpinTurn.svg`, `relief/ReliefTexture.svg`, `relief/ReliefOffset.svg`, `relief/ReliefZeroInside.svg`, `relief/ReliefZeroOutside.svg`, `relief/sculpt_smooth.svg`, `relief/sculpt_deposit.svg`, `relief/sculpt_carve.svg`, `relief/sculpt_smudge.svg`, `relief/sculpt_eraser.svg`, `vectors/vector-reverse.svg`) adhere strictly to `<style>` CSS classes (`fill-main`, `fill-accent`, `stroke-dark`, `stroke-main`, `stroke-accent`) without mixed inline `style="..."` attributes for `ThemeIcon` Dark/Light inversion.

---

## 8. Theme-Aware Icon Pipeline (`ThemeIcon`)

* **Dynamic In-Memory Vector Inversion:**
  - `ThemeIcon::get(resourcePath, isLight)` loads canonical SVG from Qt resources (`:/icons/...`).
  - In Dark mode, returns the canonical icon as authored.
  - In Light mode, performs exact string replacement replacing neutral/white elements (`#e4e4e7`, `#ffffff`, `stroke: white`) with charcoal black (`#18181B`), while strictly preserving mechanical amber (`#D97724`) and secondary gray (`#A1A1AA`).
* **Multi-Resolution Rasterization:**
  - Multi-scale sizes `16, 20, 24, 28, 30, 32, 40, 48, 60 px` are generated via `QImageReader` with `setScaledSize()`, guaranteeing crisp subpixel rendering on high-DPI displays and dock trees.
  - Thread-safe memory cache (`s_lightIconCache`) with explicit `ThemeIcon::clearCache()` on theme switch eliminates redundant SVG parsing.
* **Universal UI Widget Sincronization:**
  - Buttons and tools register `setProperty("iconPath", path)`. Docks like `ToolSettingsDock::updateTheme` perform single-pass recursive updates via `findChildren<QAbstractButton*>()`.
* **Form Control Indicators & App Branding:**
  - Dedicated SVGs for spinbox increments: `spin-up-dark.svg`, `spin-down-dark.svg`, `spin-up-amber.svg`, `spin-down-amber.svg`.
  - Application & taskbar icon: stylized transparent "D" logo multi-resolution (`degmill_symbol_transp.png`), replacing legacy solid-box icons.



