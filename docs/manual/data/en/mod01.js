registerDegMillManualModule("en", {
  id: "mod-1-start",
  num: "01",
  title: "Getting Started & Workspace",
  pages: [
    {
      id: "p01-install",
      title: "Installation & First Run",
      lead: "System requirements, SHA-256 verification, and first-launch setup on Linux, Windows, and macOS.",
      meta: { menu: "External Installer", shortcut: "—", dock: "Desktop Application" },
      sections: [
        {
          id: "p01-requirements",
          title: "Hardware & OS Requirements",
          keywords: ["requirements", "opengl", "ram", "cpu", "openmp"],
          params: [
            { id: "p01-req-os", name: "Operating System", unit: "64-bit Desktop", desc: "Requires 64-bit Linux (glibc 2.35+), Windows 10/11 64-bit, or macOS 13+ (Apple Silicon — Experimental / Community-Tested). Runs 100% offline with zero cloud accounts.", keywords: ["os", "linux", "windows", "macos"] },
            { id: "p01-req-cpu", name: "Processor (CPU)", unit: "x86_64 / ARM64", desc: "Multi-core processor recommended for OpenMP multi-threaded CAM, relief sculpting, and Dexel solid simulation.", keywords: ["cpu", "openmp"] },
            { id: "p01-req-ram", name: "Memory (RAM)", unit: "4 GB min / 8+ GB rec", desc: "High-resolution 3D relief matrices and High Detail Dexel blocks benefit directly from 8–16 GB RAM.", keywords: ["ram", "memory"] },
            { id: "p01-req-gpu", name: "Graphics (GPU)", unit: "OpenGL 2.1 / 3.3+", desc: "Hardware OpenGL acceleration required for the interactive 3D relief and simulation viewport.", keywords: ["opengl", "gpu"] }
          ]
        },
        {
          id: "p01-platforms",
          title: "Checksum Verification & OS First Launch",
          keywords: ["sha256", "smartscreen", "gatekeeper", "deb", "apt", "xattr"],
          body: `
            <pre><code># Linux / macOS SHA-256 verification
sha256sum -c SHA256SUMS.txt --ignore-missing

# Windows PowerShell SHA-256 verification
Get-FileHash DegMill-1.0.1-windows-x64-setup.exe -Algorithm SHA256</code></pre>
            <ul>
              <li><strong>Linux:</strong> Install via the signed APT repository (<code>sudo apt install degmill</code>) or standalone <code>.deb</code> package, run the universal <code>.AppImage</code> (all distributions; mark executable and run), or extract the portable <code>.tar.gz</code> archive (optional <code>./install-desktop.sh</code> for launcher &amp; <code>.deg</code> MIME association).</li>
              <li><strong>Windows:</strong> Run the guided <code>-setup.exe</code> installer (creates Start Menu/Desktop shortcuts and associates <code>.deg</code> files) or extract the portable <code>.zip</code>. Community GPL releases without commercial EV code-signing certificates may trigger SmartScreen on first launch: verify SHA-256, then click <strong>More info → Run anyway</strong>.</li>
              <li><strong>macOS Gatekeeper:</strong> (Experimental / Community-Tested — built &amp; unit-tested in CI.) On first launch of an unsigned <code>.app</code>, Control-click → <strong>Open</strong>, or run <code>xattr -dr com.apple.quarantine DegMill.app</code> after SHA-256 verification.</li>
            </ul>
          `
        }
      ]
    },
    {
      id: "p02-workspace",
      title: "Viewports, 3D Camera & Docks",
      lead: "Every individual viewport switch, 3D camera angle, visual overlay, and workspace layout control.",
      meta: { menu: "View / Window", shortcut: "F2 / F3 / F4", dock: "Main Window & Docks" },
      sections: [
        {
          id: "p02-views",
          title: "Viewport Layout & Zoom Controls",
          keywords: ["view", "2d view", "3d view", "side by side", "fit", "zoom"],
          params: [
            { id: "p02-v-2d", name: "2D View", unit: "F2", desc: "Switches main canvas to the orthographic 2D drafting and bitmap workspace.", keywords: ["2d view", "f2"] },
            { id: "p02-v-3d", name: "3D View", unit: "F3", desc: "Switches main canvas to the hardware OpenGL 3D relief and simulation viewport.", keywords: ["3d view", "f3"] },
            { id: "p02-v-split", name: "Tile Side-by-Side", unit: "F4", desc: "Displays 2D and 3D viewports side by side simultaneously without recreating OpenGL context.", keywords: ["side by side", "f4"] },
            { id: "p02-v-fit", name: "Fit View to Stock", unit: "F", desc: "Frames the workpiece stock rectangle tightly in the active viewport.", keywords: ["fit view", "stock", "f"] },
            { id: "p02-v-fitvec", name: "Fit View to All Vectors", unit: "View → Zoom", desc: "Frames every vector in the document even when located outside the stock boundaries.", keywords: ["fit vectors"] },
            { id: "p02-v-zoom1to1", name: "Zoom 1:1 (Real Size)", unit: "Toolbar / View", desc: "Scales the 2D canvas to physical 1:1 dimensions calibrated to display DPI.", keywords: ["zoom 1:1"] },
            { id: "p02-v-zoomsel", name: "Zoom to Selection", unit: "Toolbar / View", desc: "Centers and fills the viewport with the bounding box of currently selected vectors.", keywords: ["zoom selection"] }
          ]
        },
        {
          id: "p02-overlays",
          title: "2D & 3D Visibility Toggles",
          keywords: ["grid", "guidelines", "rulers", "snap", "origin", "zero plane", "stock block", "rapids", "feeds", "height spectrum"],
          params: [
            { id: "p02-ov-snap", name: "Object Snap (O-Snap)", unit: "F5", desc: "Enables or disables magnetic cursor snapping onto endpoints, midpoints, centers, and guides.", keywords: ["snap", "f5"] },
            { id: "p02-ov-orig2d", name: "Show Origin / Cartesian Axes (2D)", unit: "F6", desc: "Displays red +X and green +Y axis lines crossing at X=0, Y=0 in 2D.", keywords: ["origin 2d", "f6"] },
            { id: "p02-ov-orig3d", name: "Show 3D Origin", unit: "F7", desc: "Displays the XYZ coordinate triad marker inside the 3D OpenGL scene.", keywords: ["origin 3d", "f7"] },
            { id: "p02-ov-grid", name: "Show Grid", unit: "View Menu", desc: "Toggles background reference grid overlay on the 2D canvas.", keywords: ["grid"] },
            { id: "p02-ov-guides", name: "Show Guidelines", unit: "View Menu", desc: "Shows or hides user-dragged horizontal/vertical snap guidelines from rulers.", keywords: ["guidelines"] },
            { id: "p02-ov-dir", name: "Show Vector Direction", unit: "View Menu", desc: "Draws directional arrows on 2D vector contours to inspect CW vs. CCW winding.", keywords: ["vector direction"] },
            { id: "p02-ov-relief2d", name: "Show Relief Depth Preview (2D)", unit: "View / Toolbar", desc: "Renders grayscale heightfield shading directly underneath 2D vectors on the 2D canvas.", keywords: ["relief depth preview"] },
            { id: "p02-ov-bridges", name: "Show Bridges / Tabs", unit: "Ctrl+B", desc: "Overlays holding tab markers onto 2D contours.", keywords: ["ctrl+b", "bridges"] },
            { id: "p02-ov-zeroplane", name: "Show Zero Plane (3D)", unit: "3D Toolbar / View", desc: "Displays the translucent Z=0 datum reference sheet in 3D View.", keywords: ["zero plane"] },
            { id: "p02-ov-stock", name: "Show Stock Block (3D)", unit: "3D Toolbar / View", desc: "Displays wireframe bounds of the physical material thickness configured in Material Setup.", keywords: ["stock block"] },
            { id: "p02-ov-vec3d", name: "Show Vectors 3D", unit: "3D Toolbar / View", desc: "Projects 2D vectors on top of the 3D view for visual alignment with reliefs.", keywords: ["vectors 3d"] },
            { id: "p02-ov-rapids", name: "Show Rapid Moves (G0)", unit: "Toolpath Drawing", desc: "Displays non-cutting rapid G0 traverses rendered in Royal Blue (#0033D9).", keywords: ["g0", "rapids", "royal blue"] },
            { id: "p02-ov-feeds", name: "Show Feed Moves (G1)", unit: "Toolpath Drawing", desc: "Displays cutting feed paths and plunges rendered by strategy/layer hue.", keywords: ["g1", "feeds"] },
            { id: "p02-ov-tp-arrows", name: "Show Toolpath Direction Arrows", unit: "Toolpath Drawing", desc: "Draws directional chevrons along 2D toolpath spans to confirm Climb vs. Conventional travel.", keywords: ["toolpath direction"] },
            { id: "p02-ov-spectrum", name: "Height Spectrum Analysis", unit: "3D Toolbar / View", desc: "Applies a rainbow Z-elevation heat-map shader onto the 3D relief to spot peaks, valleys, and flat zones.", keywords: ["height spectrum"] }
          ]
        },
        {
          id: "p02-camera-docks",
          title: "3D Camera Presets & Dock Management",
          keywords: ["camera", "top", "isometric", "assistant", "tool settings", "toolpaths", "workspace layout"],
          params: [
            { id: "p02-cam-ortho", name: "Orthographic Views", unit: "Ctrl+8/2/5/0/4/6", desc: "Snaps 3D camera strictly to Top Z+ (Ctrl+8), Bottom Z- (Ctrl+2), Front Y- (Ctrl+5), Back Y+ (Ctrl+0), Left X- (Ctrl+4), and Right X+ (Ctrl+6).", keywords: ["ctrl+8", "top", "front"] },
            { id: "p02-cam-iso", name: "Isometric Views", unit: "Ctrl+1/3/7/9", desc: "Snaps 3D camera to Isometric Front-Left SW (Ctrl+1), Front-Right SE (Ctrl+3), Back-Left NW (Ctrl+7), and Back-Right NE (Ctrl+9).", keywords: ["isometric", "ctrl+1"] },
            { id: "p02-dock-toggle", name: "Toggle Dock Panels", unit: "Window Menu", desc: "Shows/hides Assistant, Tool Settings, Toolpaths, Vector Layers, Relief Layers, and Bitmap Layers.", keywords: ["assistant", "tool settings", "toolpaths"] },
            { id: "p02-layout-save", name: "Save / Load / Reset Workspace Layout", unit: "degmill_layout.json", desc: "Saves dock geometry to JSON, restores a saved workspace layout, or reverts to default tabbed docks.", keywords: ["save workspace layout", "reset workspace layout"] },
            { id: "p02-theme-toggle", name: "Dark Studio / Light Mode Switch", unit: "Topbar Button", desc: "Toggles the entire UI, viewports, rulers, and dock palettes between Dark Studio and Light Mode in <50 ms.", keywords: ["theme", "dark", "light"] }
          ]
        }
      ]
    },
    {
      id: "p03-preferences",
      title: "Preferences Reference (Every Control)",
      lead: "Individual breakdown of every control inside Edit → Preferences... across all 6 configuration tabs.",
      meta: { menu: "Edit → Preferences...", shortcut: "Ctrl+Shift+P", dock: "PreferencesDialog" },
      sections: [
        {
          id: "p03-tab-general",
          title: "Tab 1 — General & Units",
          keywords: ["display units", "import unit", "recent projects", "legacy art", "shape editor", "language"],
          params: [
            { id: "p03-display-units", name: "Display Units (2D, CAM, Tools & Relief)", unit: "Millimeters (mm) / Inches (in)", desc: "Controls displayed numeric precision (fixed 3 decimals for mm, 4 for in). Internal calculations always run canonically in mm.", keywords: ["display units", "mm", "inches"] },
            { id: "p03-default-import-unit", name: "Default DXF / SVG Unit (when unspecified)", unit: "Millimeters / Inches", desc: "Fallback physical scale applied when importing unitless DXF or bare SVG files.", keywords: ["default dxf", "svg unit"] },
            { id: "p03-max-recent", name: "Recent Projects Limit", unit: "Integer spinbox", desc: "Maximum number of recently opened .deg files tracked in File → Open Recent and Start View.", keywords: ["recent projects limit"] },
            { id: "p03-legacy-art", name: "Enable Legacy .art Import Assistant", unit: "Checkbox", desc: "Displays the guided vector/reference matching assistant when opening legacy .art files.", keywords: ["legacy art assistant"] },
            { id: "p03-dblclick-f12", name: "Double-click closed vector opens Shape Editor (F12)", unit: "Checkbox (Default: On)", desc: "Allows opening Shape Editor (F12) immediately by double-clicking any closed non-text vector in Select mode.", keywords: ["double-click", "shape editor"] },
            { id: "p03-language", name: "Interface Language", unit: "en_US / pt_BR / es_ES", desc: "Selects UI language (applied after restart prompt). File exports (G-Code, DXF, SVG, STL, OBJ) always use period (.) decimals.", keywords: ["interface language", "idioma"] }
          ]
        },
        {
          id: "p03-tab-canvas",
          title: "Tab 2 — 2D Canvas & Snap",
          keywords: ["snap tolerance", "endpoints", "midpoints", "centers", "guidelines", "nudge", "grid spacing"],
          params: [
            { id: "p03-snap-tol", name: "Snap & Hit-Test Tolerance (px)", unit: "6 – 16 px", desc: "Screen pixel capture distance for picking strokes/nodes and snapping cursor movement.", keywords: ["snap tolerance", "hit-test"] },
            { id: "p03-snap-end", name: "Endpoints (Nodes)", unit: "Checkbox", desc: "Enables magnetic snapping onto vector start, end, and intermediate vertex nodes.", keywords: ["endpoints"] },
            { id: "p03-snap-mid", name: "Midpoints", unit: "Checkbox", desc: "Enables snapping onto exact segment midpoints.", keywords: ["midpoints"] },
            { id: "p03-snap-cen", name: "Centers & Origin", unit: "Checkbox", desc: "Enables snapping onto shape bounding-box/arc centers and (0,0) origin.", keywords: ["centers"] },
            { id: "p03-snap-gui", name: "Guidelines & Axes", unit: "Checkbox", desc: "Enables snapping onto ruler guidelines and Cartesian axes.", keywords: ["guidelines", "axes"] },
            { id: "p03-nudge-mode", name: "Arrow Key Nudge Mode", unit: "Fixed Physical Step / Zoom-Relative", desc: "Chooses whether keyboard arrow nudging moves by fixed physical mm/in or adapts to screen zoom pixels.", keywords: ["nudge mode"] },
            { id: "p03-nudge-steps", name: "Normal / Fine (Ctrl/Alt) / Coarse (Shift) Nudge Step", unit: "mm / px", desc: "Sets exact displacement distances for unadorned, Ctrl/Alt-modified, and Shift-modified arrow key presses.", keywords: ["fine step", "coarse step"] },
            { id: "p03-grid-spacing", name: "2D Grid Spacing", unit: "Auto / 1 mm / 5 mm / 10 mm", desc: "Selects zoom-adaptive subdivisions or a fixed physical grid pitch.", keywords: ["grid spacing"] }
          ]
        },
        {
          id: "p03-tab-backup-3d",
          title: "Tabs 3 & 4 — Backup & Undo / 3D View & Sim",
          keywords: ["autosave", "undo steps", "export settings", "import settings", "default 3d material", "simulation quality", "sculpt display", "openmp"],
          params: [
            { id: "p03-autosave", name: "Auto-Save Recovery Interval", unit: "Off / 2 / 5 / 10 min", desc: "Writes crash-recovery drafts to AppDataLocation/autosave and deletes them automatically on clean save/exit.", keywords: ["auto-save"] },
            { id: "p03-vec-undo", name: "Max 2D Vector Undo Steps", unit: "Integer", desc: "Maximum number of 2D vector Undo/Redo snapshots kept in memory.", keywords: ["vector undo"] },
            { id: "p03-rel-undo", name: "Max 3D Relief Undo Steps", unit: "Integer", desc: "Maximum number of 3D relief snapshots kept in memory (balances rollback depth vs. RAM).", keywords: ["relief undo"] },
            { id: "p03-settings-json", name: "Export / Import Settings (JSON)", unit: ".json file", desc: "Portable export and import of all Preferences across workstations.", keywords: ["export settings", "json"] },
            { id: "p03-3d-mat", name: "Default 3D Material Preset", unit: "5 Shaders", desc: "Sets startup 3D material: Light Wood (Pine/MDF), Gold/Brass, Silver CAD, Resin/Wax (Sculpt), or Height Spectrum.", keywords: ["3d material preset"] },
            { id: "p03-sim-qual", name: "Default Simulation Quality", unit: "Fast ~0.250 / Std ~0.124 / High ~0.062 mm", desc: "Default Dexel voxel density used when initializing 3D simulations.", keywords: ["default simulation quality"] },
            { id: "p03-sculpt-disp", name: "Default Sculpt Display", unit: "Native 1:1 / 1024px / 512px", desc: "Visual viewport mesh downsampling for smooth 60 Hz sculpting; underlying relief calculations always run at 1:1.", keywords: ["sculpt display"] },
            { id: "p03-omp-threads", name: "OpenMP CPU Threads", unit: "Auto / Explicit N", desc: "Sets thread concurrency across CAM generation, relief operations, and Dexel simulation.", keywords: ["openmp", "threads"] }
          ]
        },
        {
          id: "p03-tab-cam-keys",
          title: "Tabs 5 & 6 — CAM & Post / Keyboard Shortcuts",
          keywords: ["safe z", "home z", "rapid rate", "acceleration", "look-ahead", "post-processor", "folder policy", "safety check", "m7", "m8", "g4", "m0", "g64", "shortcuts"],
          params: [
            { id: "p03-def-safez", name: "Default Safe Z", unit: "mm / in", desc: "Initial clearance plane pre-filled on newly created toolpaths.", keywords: ["default safe z"] },
            { id: "p03-def-homez", name: "Default Home Z", unit: "mm / in", desc: "Initial Home Z park plane pre-filled on newly created toolpaths.", keywords: ["default home z"] },
            { id: "p03-def-rapid", name: "Rapid Rate (Summary)", unit: "mm/min", desc: "Assumed G0 rapid speed used when calculating machining time in Toolpath Summary.", keywords: ["rapid rate"] },
            { id: "p03-kinematic-chk", name: "Use Machine Acceleration Limits (Junction Look-Ahead)", unit: "Checkbox + X/Y/Z Accel", desc: "Applies per-axis acceleration limits and corner look-ahead physics to cycle-time estimates.", keywords: ["acceleration limits", "look-ahead"] },
            { id: "p03-def-post", name: "Default Post-Processor", unit: "Remember Last / Specific .degpost", desc: "Chooses which post-processor is selected initially in Save Toolpaths.", keywords: ["default post-processor"] },
            { id: "p03-gcode-dir", name: "G-Code Folder Policy", unit: "Remember last / Fixed default folder", desc: "Always save into a dedicated shop folder or remember the previous export directory.", keywords: ["folder policy"] },
            { id: "p03-safety-mode", name: "Pre-Export G-Code Safety Check", unit: "Smart Warning / Strict Block / Off", desc: "Audits outdated toolpaths (modified vectors/relief) and Z bounds before writing G-code.", keywords: ["pre-export safety check"] },
            { id: "p03-def-save-opts", name: "Default Save Options (Separate / Append Details / Home Move)", unit: "3 Checkboxes", desc: "Initializes Save Toolpaths file-splitting, detail suffixing, and end-of-program Home moves.", keywords: ["separate files", "append details", "home move"] },
            { id: "p03-def-mach-ctrl", name: "Default Machine Controls (M7 / M8 / G4 / M0 / G64)", unit: "5 Switches", desc: "Sets defaults for Air/Mist (M7), Flood Coolant (M8), Spindle Dwell (G4 s), Tool Change Pause (M0), and Constant Velocity (G64).", keywords: ["m7", "m8", "g4", "m0", "g64"] },
            { id: "p03-key-bindings", name: "Keyboard Shortcut Editor", unit: "Category + Filter + Assign/Clear/Reset", desc: "Customize any shortcut across Global, NodeEdit2D, and Sculpt3D with reserved-key protection (Esc/Enter/Arrows) and overlap warnings.", keywords: ["keyboard shortcuts", "bindings"] }
          ]
        }
      ]
    }
  ]
});
