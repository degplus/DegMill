registerDegMillManualModule("en", {
  id: "mod-7-simpost",
  num: "07",
  title: "Simulation, Post & Reference",
  pages: [
    {
      id: "p30-simulation",
      title: "3D Solid Simulation (Dexel)",
      lead: "Every simulation scope, Dexel resolution tier, playback control, waste-removal command, and relief extraction option.",
      meta: { menu: "Toolpaths → Simulation → ...", shortcut: "Alt+1 .. Alt+6", dock: "SimulationDialog & SimulationControlWidget" },
      sections: [
        {
          id: "p30-params",
          title: "Simulation Dialog & Viewport Individual Controls",
          keywords: ["whole model", "inside selected vector", "top of block", "bottom of block", "fast", "standard", "high detail", "custom", "alt+1", "alt+2", "alt+3", "alt+4", "alt+5", "alt+6", "delete waste", "create relief from simulation"],
          params: [
            { id: "p30-scope", name: "Block Scope: Whole Model vs. Inside Selected Vector", unit: "2 Radio Buttons", desc: "Allocates Dexel simulation across the entire stock or strictly inside a selected closed vector boundary.", keywords: ["whole model", "inside selected vector"] },
            { id: "p30-zbounds", name: "Top of block height & Bottom of block height", unit: "mm / in", desc: "Defines vertical Dexel stock bounds matching Material Setup.", keywords: ["top of block", "bottom of block"] },
            { id: "p30-res-fast", name: "Resolution: Fast (~0.250 mm)", unit: "Radio Button", desc: "Coarse high-speed voxel pitch for rapid toolpath sanity verification.", keywords: ["fast voxel"] },
            { id: "p30-res-std", name: "Resolution: Standard (~0.124 mm)", unit: "Radio Button", desc: "Balanced everyday resolution for woodworking profiles, pockets, and signs.", keywords: ["standard voxel"] },
            { id: "p30-res-high", name: "Resolution: High Detail (~0.062 mm) & Custom", unit: "2 Radios", desc: "Ultra-fine voxel grid revealing delicate V-carving serifs and detailed 3D relief passes (Custom allows user pitch).", keywords: ["high detail", "custom"] },
            { id: "p30-sim-anim", name: "Simulate Toolpath (Animated)", unit: "Alt+1", desc: "Runs interactive playback with Pause/Play, Step, timeline scrubber slider, and Speed slider.", keywords: ["alt+1", "animated"] },
            { id: "p30-sim-fast", name: "Simulate Toolpath (Fast)", unit: "Alt+2", desc: "Renders the final simulated solid state immediately on background threads.", keywords: ["alt+2"] },
            { id: "p30-sim-all", name: "Simulate All Toolpaths / Select Toolpaths...", unit: "Alt+3 / Menu", desc: "Executes every enabled toolpath sequentially in order or lets you cherry-pick toolpaths to simulate.", keywords: ["alt+3", "simulate all"] },
            { id: "p30-sim-rst", name: "Reset Simulation / Delete Simulation", unit: "Alt+4 / Alt+5", desc: "Restores untouched raw block (Alt+4) or clears Dexel mesh memory completely (Alt+5).", keywords: ["alt+4", "alt+5"] },
            { id: "p30-waste", name: "Delete Waste Material", unit: "Alt+6", desc: "Interactive tool: click severed scrap islands/borders in 3D View after through-cuts to drop loose offcuts visually.", keywords: ["delete waste", "alt+6"] },
            { id: "p30-create-rel", name: "Create Relief from Simulation", unit: "Toolpaths → Simulation", desc: "Converts the current simulated Dexel result into an editable 3D relief layer.", keywords: ["create relief from simulation"] }
          ]
        }
      ]
    },
    {
      id: "p31-postp-safety",
      title: "Save Toolpaths, Post-Processors (.degpost) & CNC Safety",
      lead: "Every export option, M7/M8/G4/M0/G64 machine switch, all 12 built-in .degpost presets, JSON placeholders, and CNC safety check.",
      meta: { menu: "Toolpaths → Save Toolpaths (G-Code)...", shortcut: "Ctrl+T", dock: "SaveToolpathsDialog" },
      sections: [
        {
          id: "p31-save-opts",
          title: "Save Toolpaths Dialog Individual Controls (Ctrl+T)",
          keywords: ["separate files", "append details", "home move", "spool directory", "m7", "m8", "g4", "m0", "g64", "machine file format", "safety check"],
          params: [
            { id: "p31-lists", name: "Toolpaths Queue ↔ Toolpaths to save", unit: "Dual List Transfer", desc: "Move enabled toolpaths into export list and reorder multi-tool ATC sequence.", keywords: ["toolpaths to save"] },
            { id: "p31-sep", name: "Save toolpaths to separate files", unit: "Checkbox", desc: "Writes one file per toolpath (recommended on routers without ATC) instead of one combined ATC program.", keywords: ["separate files"] },
            { id: "p31-app", name: "Append toolpath details to file name", unit: "Checkbox", desc: "Appends tool diameter/strategy/depth suffix cleanly onto generated filenames.", keywords: ["append details"] },
            { id: "p31-home", name: "Add home move at end of file", unit: "Checkbox", desc: "Emits rapid return to configured Home X/Y/Z park before program end (M30/M2).", keywords: ["home move"] },
            { id: "p31-m7", name: "Enable Air / Mist (M7)", unit: "Checkbox", desc: "Emits M7 mist/air blast command after spindle startup and M9 on shutdown.", keywords: ["m7", "mist"] },
            { id: "p31-m8", name: "Enable Flood Coolant (M8)", unit: "Checkbox", desc: "Emits M8 flood coolant command after spindle startup and M9 on shutdown.", keywords: ["m8", "flood coolant"] },
            { id: "p31-g4", name: "Spindle Start Dwell (G4)", unit: "Checkbox + Seconds", desc: "Inserts a G4 dwell pause (seconds) so high-inertia spindles reach full RPM before cutting.", keywords: ["g4", "spindle dwell"] },
            { id: "p31-m0", name: "Pause on Tool Change (M0)", unit: "Checkbox", desc: "Inserts an operator M0 pause on tool change lines for manual collet swaps.", keywords: ["m0", "tool change pause"] },
            { id: "p31-g64", name: "Constant Velocity (G64)", unit: "Checkbox", desc: "Emits G64 corner-blending mode for fluid continuous-motion 3D relief carving on LinuxCNC/Mach3.", keywords: ["g64", "constant velocity"] },
            { id: "p31-fmt", name: "Machine file format (.degpost) & Spool Directory", unit: "Dropdown + Dir", desc: "Picks target controller post-processor preset and output destination.", keywords: ["machine file format", "spool directory"] }
          ]
        },
        {
          id: "p31-degpost",
          title: "All 12 Built-In .degpost Presets & Custom JSON Placeholders",
          keywords: ["degpost", "grbl", "mach3", "linuxcnc", "syntec", "tap", "ngc", "nc", "gcode", "program_name", "material_x", "safe_z", "home_z", "max_depth"],
          body: `
            <div class="table-wrap"><table class="manual-table">
              <thead><tr><th>Preset File (<code>postp/</code>)</th><th>Extension</th><th>Unit</th><th>Arcs (G2/G3)</th><th>ATC Tool Change</th></tr></thead>
              <tbody>
                <tr><td><code>GCode_Arcs_mm.degpost</code></td><td><code>.tap</code></td><td>mm</td><td>Yes</td><td>No</td></tr>
                <tr><td><code>GCode_NoArcs_mm.degpost</code></td><td><code>.tap</code></td><td>mm</td><td>Linear Only</td><td>No</td></tr>
                <tr><td><code>GRBL_Arcs_mm.degpost</code></td><td><code>.gcode</code></td><td>mm</td><td>Yes</td><td>No</td></tr>
                <tr><td><code>GRBL_NoArcs_mm.degpost</code></td><td><code>.gcode</code></td><td>mm</td><td>Linear Only</td><td>No</td></tr>
                <tr><td><code>LinuxCNC_Arcs_mm.degpost</code></td><td><code>.ngc</code></td><td>mm</td><td>Yes</td><td>Yes</td></tr>
                <tr><td><code>LinuxCNC_NoArcs_mm.degpost</code></td><td><code>.ngc</code></td><td>mm</td><td>Linear Only</td><td>Yes</td></tr>
                <tr><td><code>Mach3_Arcs_mm.degpost</code></td><td><code>.tap</code></td><td>mm</td><td>Yes</td><td>No</td></tr>
                <tr><td><code>Mach3_NoArcs_mm.degpost</code></td><td><code>.tap</code></td><td>mm</td><td>Linear Only</td><td>No</td></tr>
                <tr><td><code>Mach3_ATC_Arcs_mm.degpost</code></td><td><code>.tap</code></td><td>mm</td><td>Yes</td><td>Yes</td></tr>
                <tr><td><code>Mach3_ATC_NoArcs_mm.degpost</code></td><td><code>.tap</code></td><td>mm</td><td>Linear Only</td><td>Yes</td></tr>
                <tr><td><code>Syntec_ATC_Arcs_mm.degpost</code></td><td><code>.nc</code></td><td>mm</td><td>Yes</td><td>Yes</td></tr>
                <tr><td><code>Syntec_ATC_NoArcs_mm.degpost</code></td><td><code>.nc</code></td><td>mm</td><td>Linear Only</td><td>Yes</td></tr>
              </tbody>
            </table></div>
            <p><strong>Custom JSON Placeholders:</strong> <code>[PROGRAM_NAME]</code>, <code>[MATERIAL_X]</code>, <code>[MATERIAL_Y]</code>, <code>[MATERIAL_Z]</code>, <code>[T]</code>, <code>[TOOL_NAME]</code>, <code>[TOOL_DESCRIPTION]</code>, <code>[S]</code>, <code>[X]</code>, <code>[Y]</code>, <code>[Z]</code>, <code>[I]</code>, <code>[J]</code>, <code>[F]</code>, <code>[SAFE_Z]</code>, <code>[HOME_Z]</code>, <code>[MAX_DEPTH]</code>.</p>
            <div class="callout callout-safety">
              <span class="callout-title">CNC Safety &amp; Warranty Disclaimer (GNU GPL v3 Sections 15 &amp; 16)</span>
              <p>DegMill is distributed AS IS without warranty. Always verify Pre-Export Safety Check, confirm Z-Zero datum matches machine setup, verify clamps stay strictly under Safe Z, and run an elevated dry-run air cut first.</p>
            </div>
          `
        }
      ]
    },
    {
      id: "p32-files-print",
      title: "Files, Vector Import & 1:1 Tiled PDF Printing",
      lead: "Every supported file format, VectorImportDialog option, read-only legacy .art / .rlf archive interoperability, and PrintOptionsDialog 1:1 tiling control.",
      meta: { menu: "File → Open / Import / Print / Export PDF...", shortcut: "Ctrl+O / Ctrl+P", dock: "VectorImportDialog & PrintOptionsDialog" },
      sections: [
        {
          id: "p32-import",
          title: "Vector Import Dialog (DXF / SVG) & Supported Formats",
          keywords: ["import unit", "96 dpi", "72 dpi", "scale mode", "placement", "keep file layers", "active layer", "auto-join", "deg", "stl", "step", "iges", "art", "rlf"],
          params: [
            { id: "p32-vi-unit", name: "Import Unit", unit: "mm / in / cm / 96 DPI / 72 DPI / Raw", desc: "Interprets SVG viewBox/CSS pixels (96 DPI standard, 72 DPI print) or DXF raw units.", keywords: ["96 dpi", "72 dpi"] },
            { id: "p32-vi-scale", name: "Scale Mode: Reset 1:1 Original vs. Fit to Model", unit: "Action Buttons", desc: "Preserves true 1:1 physical dimensions or scales selection proportionally to stock.", keywords: ["1:1 original", "fit to model"] },
            { id: "p32-vi-place", name: "Placement: Center / Origin (0,0) / File Coords", unit: "Segmented Control", desc: "Moves imported geometry centered in model, anchored at origin, or preserved at original CAD coordinates.", keywords: ["file coords", "placement"] },
            { id: "p32-vi-layers", name: "Layers: Keep File Layers vs. Active Layer", unit: "Segmented Control", desc: "Recreates DXF/SVG layer structure in Vector Layers dock or flattens onto current layer.", keywords: ["keep file layers"] },
            { id: "p32-vi-join", name: "Auto-join connected segments (0.01 mm)", unit: "Checkbox", desc: "Automatically welds adjacent DXF line/arc endpoints within 0.01 mm into closed machinable polylines.", keywords: ["auto-join"] }
          ],
          body: "<p>Supported formats: Native <code>.deg</code>; 2D <code>.dxf</code>, <code>.svg</code>; Images <code>.png</code>, <code>.jpg</code>, <code>.bmp</code>, <code>.tif</code>, <code>.webp</code> (+ 16-bit heightfield PNG export); 3D <code>.stl</code>, <code>.obj</code>, <code>.igs/.iges</code>, <code>.step/.stp</code>; Templates <code>.degtpl</code>, <code>.json</code>; Read-only legacy <code>.art</code> / <code>.rlf</code> archive import.</p>"
        },
        {
          id: "p32-legacy-interop",
          title: "Legacy Archive Import (.art / .rlf — Read-Only Interoperability)",
          keywords: ["art", "rlf", "legacy", "legado", "interoperability", "interoperabilidade", "interoperabilidad", "migration", "migracao", "migracion", "read-only", "somente leitura", "solo lectura", "legacy art import assistant", "deg", "double-click", "duplo clique", "doble clic", "legacy toolpath reference", "auto-fill", "preenchimento automatico", "autocompletar", "create as", "select linked vectors", "copy summary"],
          intro: "Read-only interoperability allows workshops to open and recover existing personal archives without re-drawing past projects from scratch.",
          params: [
            { id: "p32-leg-art", name: "Legacy .art Project Import (Read-Only)", unit: "File → Open / Drag & Drop", desc: "Extracts 2D vectors, relief heightfield layers, and base model dimensions from legacy .art project files for clean migration into native .deg.", keywords: ["art", "legacy", "migration", "read-only"] },
            { id: "p32-leg-rlf", name: "Legacy .rlf 3D Relief Import (Read-Only)", unit: "Relief → Import .rlf...", desc: "Loads standalone .rlf 3D heightfield reliefs directly into DegMill's Front/Back relief layer stack for sculpting, combining, and 3D CAM.", keywords: ["rlf", "legacy", "interoperability"] },
            { id: "p32-leg-assist", name: "Legacy .art Import Assistant", unit: "Edit → Preferences", desc: "Optional guided workflow shown when opening .art files to inspect recovered contours, layer alignment, and scale before editing.", keywords: ["legacy art import assistant", "art"] },
            { id: "p32-leg-tp-ref", name: "Legacy Toolpath Reference (Double-Click in Toolpaths Dock)", unit: "Non-Modal Dialog (READ-ONLY)", desc: "Imported legacy toolpaths load as READ-ONLY references (blocked from direct Dexel simulation and G-Code export for CNC safety). Double-click any legacy toolpath in the Toolpaths list to open Legacy Toolpath Reference displaying 4 cards: Legacy Operation, Tool Specification (type, diameter, stepdown/stepover, RPM, feeds), Cutting Parameters (depths, Safe Z, Home Z, allowance, ramping, bridges, peck drilling, limits), and Linked Vectors.", keywords: ["double-click", "duplo clique", "doble clic", "legacy toolpath reference", "read-only"] },
            { id: "p32-leg-autofill", name: "Create As & Auto-Fill Toolpath Panel", unit: "Combo + Primary Action Button", desc: "Choose the target native strategy (pre-selected among 2D Profile, 2D Pocket, V-Bit Carving, 2D Drilling, 3D Machine Relief, 3D Z-Level Roughing, 3D Feature Machining, or 2D Edge Roundover) and click Auto-Fill Toolpath Panel to select linked vectors automatically, populate ToolpathSettingsDock with all parameters, match an exact cutter in the SQLite Tool Database (or prompt Select... in the status bar), and leave the operation ready to verify and Calculate Now.", keywords: ["auto-fill", "preenchimento automatico", "autocompletar", "create as"] },
            { id: "p32-leg-selvec", name: "Select Linked Vectors", unit: "Action Button", desc: "Selects the 2D contours associated with that legacy toolpath inside the 2D Viewport, automatically unhiding hidden source layers when needed.", keywords: ["select linked vectors"] },
            { id: "p32-leg-copy", name: "Copy Summary", unit: "Action Button", desc: "Copies a formatted plain-text summary of all read legacy cutter and cutting parameters to the system clipboard for workshop reference.", keywords: ["copy summary"] },
            { id: "p32-leg-workflow", name: "Recommended Migration Workflow (Inspect → Save as .deg)", unit: "Read-Only Best Practice", desc: "Because legacy .art/.rlf parsing is read-only interoperability without guaranteed coverage of every historical proprietary feature, verify geometry, relief Z height, and Z-Zero alignment, then save natively as .deg.", keywords: ["deg", "migration", "interoperability", "read-only"] }
          ]
        },
        {
          id: "p32-print",
          title: "Print & Export PDF Dialog Controls (Ctrl+P)",
          keywords: ["2d vector drawing", "stock border", "bitmap layer", "toolpaths overlay", "color legend", "3d model snapshot", "summary sheet", "client mode", "real scale 1:1", "tile overlap", "crop marks", "paper size", "margins"],
          params: [
            { id: "p32-pr-vec", name: "Content: 2D Vector Drawing (+ Vector Colors, Stock Border, Bitmaps)", unit: "Checkbox + Subs", desc: "Includes 2D CAD geometry, optional color preservation vs. black ink, stock border/origin axes, and underlying bitmap sheets.", keywords: ["2d vector drawing"] },
            { id: "p32-pr-tp", name: "Content: 2D Toolpaths Overlay (+ Show Color Legend)", unit: "Checkbox + Sub", desc: "Draws calculated 2D toolpaths and an automatic strategy/tool color legend box.", keywords: ["toolpaths overlay"] },
            { id: "p32-pr-3d", name: "Content: 3D Model Snapshot (Current View)", unit: "Checkbox", desc: "Captures current Viewport3D orientation rendered cleanly over forced white paper background.", keywords: ["3d model snapshot"] },
            { id: "p32-pr-sum", name: "Content: Job & Toolpath Summary Sheet (+ Client Mode)", unit: "Checkbox + Sub", desc: "Includes stock/Z-Zero/toolpath table; Client Mode hides internal RPM, feed rates, and cycle times for customer approval quotes.", keywords: ["client mode", "summary sheet"] },
            { id: "p32-pr-scale", name: "2D Scale Mode: Fit to Page vs. Real Scale 1:1 (Multi-Page Tiling)", unit: "Combo", desc: "Scales to single sheet or tiles across multiple pages at exact 1:1 shop-template scale.", keywords: ["real scale 1:1"] },
            { id: "p32-pr-tile", name: "Tile Overlap & Show Corner Cut / Alignment Marks", unit: "mm + Checkbox", desc: "Adds overlap margin and crosshairs/grid indices for accurate edge-to-edge gluing.", keywords: ["tile overlap", "crop marks"] },
            { id: "p32-pr-page", name: "Paper Size (A4/A3/Letter), Orientation, Margins (5/10/15 mm) & Metadata", unit: "Page Setup", desc: "Selects sheet standard, orientation, margin width, Document Title, Client Name, and Workshop Notes.", keywords: ["a4", "letter", "margins"] }
          ]
        }
      ]
    },
    {
      id: "p33-shortcuts-troubleshoot",
      title: "Keyboard Shortcuts & Troubleshooting",
      lead: "Complete verified AppSettings shortcut table, runtime OpenGL/Wayland fixes, and pre-filled GitHub Bug Report submission.",
      meta: { menu: "Help → User Manual / Report a Bug...", shortcut: "F1", dock: "Preferences / Help" },
      sections: [
        {
          id: "p33-shortcuts",
          title: "Complete Default Shortcuts Reference",
          keywords: ["shortcuts", "ctrl+n", "ctrl+z", "f2", "f3", "f4", "f5", "f6", "f7", "f9", "f12", "alt+1", "ctrl+t", "ctrl+d"],
          body: `
            <div class="table-wrap"><table class="manual-table">
              <thead><tr><th>Category</th><th>Shortcut</th><th>Command</th></tr></thead>
              <tbody>
                <tr><td>File &amp; Help</td><td><kbd>Ctrl+N</kbd> / <kbd>Ctrl+O</kbd> / <kbd>Ctrl+S</kbd> / <kbd>Ctrl+Shift+S</kbd> / <kbd>Ctrl+P</kbd> / <kbd>Ctrl+Q</kbd> / <kbd>F1</kbd></td><td>New Model, Open, Save, Save As, Print, Quit, User Manual</td></tr>
                <tr><td>Edit</td><td><kbd>Ctrl+Z</kbd> / <kbd>Ctrl+Y</kbd> (<kbd>Ctrl+Shift+Z</kbd>) / <kbd>Ctrl+X</kbd> / <kbd>Ctrl+C</kbd> / <kbd>Ctrl+V</kbd> / <kbd>Del</kbd> / <kbd>Ctrl+A</kbd> / <kbd>Ctrl+G</kbd> / <kbd>Ctrl+U</kbd> / <kbd>Ctrl+Shift+P</kbd></td><td>Undo, Redo, Cut, Copy, Paste, Delete, Select All, Group, Ungroup, Preferences</td></tr>
                <tr><td>View &amp; Snap</td><td><kbd>F2</kbd> / <kbd>F3</kbd> / <kbd>F4</kbd> / <kbd>F5</kbd> / <kbd>F6</kbd> / <kbd>F7</kbd> / <kbd>F</kbd> / <kbd>Ctrl+B</kbd></td><td>2D View, 3D View, Side-by-Side, Toggle Snap, 2D Origin/Axes, 3D Origin, Fit Stock, Show Bridges/Tabs</td></tr>
                <tr><td>3D Camera</td><td><kbd>Ctrl+8</kbd>/<kbd>2</kbd>/<kbd>5</kbd>/<kbd>0</kbd>/<kbd>4</kbd>/<kbd>6</kbd> &amp; <kbd>Ctrl+1</kbd>/<kbd>3</kbd>/<kbd>7</kbd>/<kbd>9</kbd></td><td>Top, Bottom, Front, Back, Left, Right, and 4 Isometric Views</td></tr>
                <tr><td>Vectors</td><td><kbd>Shift+Q</kbd> Line, <kbd>Q</kbd> Polyline, <kbd>Shift+B</kbd> Bézier, <kbd>Shift+A</kbd> Arc, <kbd>Shift+R</kbd> Rect, <kbd>Shift+C</kbd> Circle, <kbd>Shift+E</kbd> Ellipse, <kbd>T</kbd> Transform, <kbd>N</kbd> Node Edit, <kbd>Shift+O</kbd> Offset, <kbd>Shift+X</kbd> Trim, <kbd>Shift+S</kbd> Slice, <kbd>F9</kbd> Center in Model, <kbd>Shift+F9</kbd> Align to Anchor</td><td>2D CAD Creation, Editing &amp; Alignment</td></tr>
                <tr><td>NodeEdit2D</td><td><kbd>S</kbd> Smooth, <kbd>K</kbd> Corner/Cusp, <kbd>Y</kbd> Symmetric, <kbd>L</kbd>/<kbd>A</kbd>/<kbd>B</kbd> Line/Arc/Bézier, <kbd>I</kbd> Insert Node/Bridge, <kbd>P</kbd> Start Point, <kbd>C</kbd> Cut Vector, <kbd>R</kbd> Remove Span, <kbd>D</kbd> Delete</td><td>Active inside Node Editing (<kbd>N</kbd>)</td></tr>
                <tr><td>Relief &amp; Sculpt</td><td><kbd>F12</kbd> Shape Editor, <kbd>Shift+Del</kbd> Reset Relief, <kbd>[</kbd> / <kbd>]</kbd> Brush Radius - / +</td><td>3D Modeling &amp; Live Sculpt Brush Sizing</td></tr>
                <tr><td>CAM &amp; Sim</td><td><kbd>Z</kbd> Material Setup, <kbd>Ctrl+D</kbd> Tool DB, <kbd>Ctrl+T</kbd> Save G-Code, <kbd>Ctrl+Shift+R</kbd> Recalculate, <kbd>Alt+1..6</kbd> Sim Controls</td><td>Material, Tools, Export &amp; Dexel Simulation</td></tr>
              </tbody>
            </table></div>
          `
        },
        {
          id: "p33-troubleshoot",
          title: "Troubleshooting & Reporting Bugs",
          keywords: ["opengl", "wayland", "xcb", "safety block", "bug report"],
          body: `
            <ul>
              <li><strong>Blank 3D Viewport on Linux Wayland:</strong> Launch with <code>QT_QPA_PLATFORM=xcb</code> to force hardware XWayland OpenGL compatibility.</li>
              <li><strong>Pre-Export G-Code Safety Block:</strong> Right-click flagged toolpath and press <kbd>Ctrl+Shift+R</kbd> (<em>Recalculate Toolpath</em>) after modifying linked vectors or relief layers.</li>
              <li><strong>Help → Report a Bug...:</strong> Opens GitHub's structured YAML bug form pre-populated with version, OS, Qt version, and OpenGL renderer summary.</li>
            </ul>
          `
        }
      ]
    }
  ]
});
