# DegMill Brand Identity & Logo Specifications

## 1. Overview & Design Concept

DegMill is an artistic 2.5D and 3D CAD/CAM application focused on relief modeling, precision vector manipulation, and CNC toolpath generation for woodworking, jewelry, and machining.

The brand identity unites two core pillars of the software:
1. **Artistic Relief & Z-Height Modeling (CAD):** The stylized capital letter **"D"** is composed of concentric, continuous stepped topographic relief levels (*steps*), symbolizing how 2D vectors are elevated into dimensional sculptured reliefs.
2. **Precision Machining & Toolpaths (CAM):** The uniform, unbroken contour arcs evoke high-efficiency milling (*HEM*), trochoidal clearing, and adaptive pocketing paths cut with flawless precision.

---

## 2. Color Palette

| Color Name | Role | HEX | RGB | Intended Application |
| :--- | :--- | :--- | :--- | :--- |
| **Mechanical Amber** | Primary Accent | `#FF8C00` / `#FF8800` | `255, 140, 0` | "MILL" typographic mark, glowing toolpath layers, active UI selection highlights |
| **Warm Copper / Bronze** | Dimensional Gradient | `#D97724` / `#BD5A10` | `217, 119, 36` | Relief bevels, metallic depth, physical material warmth |
| **Pure White** | Primary Text | `#FFFFFF` | `255, 255, 255` | "Deg" typographic mark, high-contrast headings |
| **Dark Matte Graphite** | Foundation Background | `#16181D` / `#18181B` | `24, 24, 27` | Canvas background, Qt Dark Theme surface, desktop app icon base |
| **Technical Silver** | Secondary Subtitle | `#A1A1AA` | `161, 161, 170` | Subtitle `ARTISTIC CAD / CAM`, secondary metadata, subtle borders |

---

## 3. Typography & Brand Lockup

The official brand lockup consists of:
* **The Stepped "D" Symbol (Left):** Positioned as the primary identity anchor.
* **The "DegMill" Logotype (Right):**
  * **"Deg"**: Rendered in clean, geometric sans-serif (Medium weight) in Pure White (`#FFFFFF`) on Dark Theme or Charcoal (`#18181B`) on Light Theme.
  * **"MILL"**: Rendered in Bold/Black geometric sans-serif in Mechanical Amber (`#FF8C00`), emphasizing digital manufacturing and CNC automation.
* **Subtitle / Tagline:**
  * `ARTISTIC CAD / CAM`: Set in uppercase with wide letter tracking (`0.2em`), centered beneath the main logotype.

---

## 4. Generated Asset Catalog (`src/logo/`)

| File Name | Dimensions | Usage |
| :--- | :--- | :--- |
| `degmill_logo_dark_transp.png` | Transparent | Primary horizontal logo for Dark Theme (Splash Screen, StartView, About Dialog). |
| `degmill_logo_light_transp.png` | Transparent | Primary horizontal logo for Light Theme (StartView, About Dialog, PDF Footer). |
| `degmill_symbol_transp.png` | Transparent | Master stepped "D" symbol without wordmark (Window & Desktop Icon). |
| `degmill_icon.png` | 1024 x 1024 | Master application icon (1:1 square). |
| `degmill_icon_1024.png` | 1024 x 1024 | Master icon source in high resolution. |
| `degmill_icon_512.png` | 512 x 512 | High-DPI Linux desktop launcher (`.desktop` icon) and packaging. |
| `degmill_icon_256.png` | 256 x 256 | Standard Linux desktop launcher icon. |
| `degmill_icon_128.png` | 128 x 128 | File manager icon for associated `.deg` project files. |
| `degmill_icon_64.png` | 64 x 64 | Window decorations and large menu items. |
| `degmill_icon_48.png` | 48 x 48 | Standard panel / system tray icon. |
| `degmill_icon_32.png` | 32 x 32 | Qt Main Window icon (`QMainWindow::setWindowIcon`). |
| `degmill_icon_16.png` | 16 x 16 | Small status bar icon, tree view item icon. |

---

## 5. Implementation Guidelines

### Qt Main Window Setup
```cpp
// Example: setting the window icon in MainWindow
QIcon appIcon(":/branding/degmill_icon_256.png");
appIcon.addFile(":/branding/degmill_icon_64.png", QSize(64, 64));
appIcon.addFile(":/branding/degmill_icon_32.png", QSize(32, 32));
appIcon.addFile(":/branding/degmill_icon_16.png", QSize(16, 16));
setWindowIcon(appIcon);
```

### Linux `.desktop` Entry
```ini
[Desktop Entry]
Name=DegMill
Comment=Lightweight 2.5D/3D Artistic CAD/CAM
Exec=degmill %F
Icon=degmill
Terminal=false
Type=Application
Categories=Graphics;Engineering;
MimeType=application/x-degmill;
```
