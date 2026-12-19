registerDegMillManualModule("en", {
  id: "mod-2-model",
  num: "02",
  title: "Model, Stock & Layers",
  pages: [
    {
      id: "p04-model-setup",
      title: "Model Setup, Size, Origin & Transforms",
      lead: "Every individual parameter inside Model Setup, Set Size, Set Position, Add Border, and whole-model transforms.",
      meta: { menu: "Model → ...", shortcut: "Ctrl+N (New)", dock: "Model Dialogs" },
      sections: [
        {
          id: "p04-dim-origin",
          title: "Dimensions, Origin & Resolution",
          keywords: ["width", "height", "thickness", "units", "origin", "resolution", "anchor", "fit model"],
          intro: "<p>Throughout DegMill, the canonical reference coordinate <code>(X=0, Y=0)</code> when aligning objects to origin or typing coordinates is the <strong>center of the combined bounding box</strong> (unless a corner anchor mode is chosen).</p>",
          params: [
            { id: "p04-width", name: "Width (X)", unit: "mm / in", desc: "Horizontal X length of the working model and stock boundaries.", keywords: ["width"] },
            { id: "p04-height", name: "Height (Y)", unit: "mm / in", desc: "Vertical Y height of the working model and stock boundaries.", keywords: ["height"] },
            { id: "p04-units", name: "Units", unit: "Millimeters (mm) / Inches (in)", desc: "Sets display and entry units for the current model.", keywords: ["units"] },
            { id: "p04-origin", name: "Origin Corner / Center", unit: "Bottom-Left / Center / 3 Corners", desc: "Places X=0, Y=0 at Center (ideal for plaques/reliefs) or at Bottom-Left, Top-Left, Top-Right, or Bottom-Right corner.", keywords: ["origin", "bottom-left", "center"] },
            { id: "p04-res", name: "3D Relief Matrix Resolution", unit: "Pixels (Width × Height)", desc: "Sets heightfield grid density in Model Setup / Adjust Resolution. Higher resolution improves relief detail at higher RAM usage.", keywords: ["resolution", "adjust resolution"] },
            { id: "p04-anchor", name: "Expansion / Shrink Anchor Point", unit: "Set Size Dialog", desc: "Controls which corner or center remains anchored when expanding or shrinking stock dimensions in Model → Set Size.", keywords: ["set size", "anchor point"] },
            { id: "p04-fit-vec", name: "Fit Model to Vectors...", unit: "Model Menu", desc: "Resizes stock bounds tightly around selected or all vectors with configurable margin.", keywords: ["fit model to vectors"] },
            { id: "p04-set-pos", name: "Set Position / Origin...", unit: "Model Menu", desc: "Shifts the model (0,0) reference interactively or numerically after vectors exist, translating vectors, bitmaps, and guides in lockstep.", keywords: ["set position"] }
          ]
        },
        {
          id: "p04-borders-ops",
          title: "Add Border, Mirror, Rotate, Crop & Invert Z",
          keywords: ["border", "symmetrical", "individual", "mirror", "rotate", "crop", "invert model z"],
          params: [
            { id: "p04-border-sym", name: "Symmetrical Border (All 4 Sides)", unit: "mm / in", desc: "Expands model canvas equally on Left, Right, Top, and Bottom edges in Model → Add Border.", keywords: ["symmetrical border"] },
            { id: "p04-border-ind", name: "Individual Borders (Left / Right / Bottom / Top)", unit: "mm / in", desc: "Adds asymmetric extra stock margins independently on each edge.", keywords: ["individual borders"] },
            { id: "p04-mirror-h", name: "Mirror Horizontal (Flip X)", unit: "Model → Mirror Model", desc: "Mirrors the entire model (vectors, bitmaps, and relief) left-to-right across the center.", keywords: ["flip x", "mirror horizontal"] },
            { id: "p04-mirror-v", name: "Mirror Vertical (Flip Y)", unit: "Model → Mirror Model", desc: "Mirrors the entire model top-to-bottom across the center.", keywords: ["flip y", "mirror vertical"] },
            { id: "p04-mirror-both", name: "Mirror Both", unit: "Model → Mirror Model", desc: "Flips both X and Y axes simultaneously.", keywords: ["mirror both"] },
            { id: "p04-rot-90cw", name: "Rotate 90° Clockwise", unit: "Model → Rotate 90 Degrees", desc: "Rotates the entire stock canvas and contents 90° clockwise.", keywords: ["rotate clockwise"] },
            { id: "p04-rot-90ccw", name: "Rotate 90° Counter-Clockwise", unit: "Model → Rotate 90 Degrees", desc: "Rotates the entire stock canvas and contents 90° counter-clockwise.", keywords: ["rotate counter-clockwise"] },
            { id: "p04-rot-180", name: "Rotate 180°", unit: "Model → Rotate 90 Degrees", desc: "Rotates the entire model upside down by 180°.", keywords: ["rotate 180"] },
            { id: "p04-crop", name: "Crop Model", unit: "Model Menu", desc: "Trims the stock and relief matrix strictly to the bounding box of the selected closed vector.", keywords: ["crop model"] },
            { id: "p04-invert-z", name: "Invert Model Z", unit: "Model Menu", desc: "Inverts relief elevations vertically (cameo to intaglio / mold cavity) per side under Undo.", keywords: ["invert model z"] }
          ]
        }
      ]
    },
    {
      id: "p05-material-setup",
      title: "Material Setup (Stock Z & Clearances)",
      lead: "Every control in Toolpaths → Material Setup... (Shortcut: Z) defining physical Z stock, Z-Zero datum, and Safe Z.",
      meta: { menu: "Toolpaths → Material Setup...", shortcut: "Z", dock: "MaterialSetupDialog" },
      sections: [
        {
          id: "p05-mat-params",
          title: "Stock Thickness, Z-Zero Datum & Clearances",
          keywords: ["material thickness", "z zero", "top of material", "machine bed", "top offset", "bottom offset", "safe z", "home z"],
          params: [
            { id: "p05-thickness", name: "Material Thickness (d)", unit: "mm / in", desc: "Exact measured vertical Z thickness of physical stock clamped to the router bed.", keywords: ["material thickness"] },
            { id: "p05-zzero-top", name: "Top of Material (Z = 0 at Stock Surface)", unit: "Radio Button", desc: "Sets machine Z=0 to top stock face. Cutting depths go negative (Z < 0). Standard for V-carving and engraving.", keywords: ["top of material", "z zero"] },
            { id: "p05-zzero-bot", name: "Bottom of Material (Z = 0 at Machine Bed)", unit: "Radio Button", desc: "Sets machine Z=0 to spoilerboard bottom, helping protect the table on full-depth cutouts.", keywords: ["machine bed", "spoilboard"] },
            { id: "p05-top-offset", name: "Model Position: Top Offset", unit: "mm / in", desc: "Material thickness left above the highest 3D relief peak (stock surface down to relief top).", keywords: ["top offset"] },
            { id: "p05-bot-offset", name: "Model Position: Bottom Offset", unit: "mm / in", desc: "Solid backing material preserved beneath the lowest 3D relief point down to the table.", keywords: ["bottom offset"] },
            { id: "p05-safe-z", name: "Safe Z", unit: "mm / in", desc: "Rapid clearance height above clamps and fixturing for G0 non-cutting moves.", keywords: ["safe z"] },
            { id: "p05-home-x", name: "Home X", unit: "mm / in", desc: "X coordinate for toolpath start/end Home parking.", keywords: ["home x"] },
            { id: "p05-home-y", name: "Home Y", unit: "mm / in", desc: "Y coordinate for toolpath start/end Home parking.", keywords: ["home y"] },
            { id: "p05-home-z", name: "Home Z", unit: "mm / in", desc: "Raised Z height for start and end-of-program Home parking (must be ≥ Safe Z).", keywords: ["home z"] }
          ]
        }
      ]
    },
    {
      id: "p06-layers",
      title: "Vector, Relief & Bitmap Layers",
      lead: "Every control across the Vector Layers, Relief Layers, and Bitmap Layers docks.",
      meta: { menu: "Window → Vector/Relief/Bitmap Layers", shortcut: "—", dock: "Right Tabbed Docks" },
      sections: [
        {
          id: "p06-vec-rel",
          title: "Vector Layers & Relief Layers Controls",
          keywords: ["vector layers", "relief layers", "add", "merge high", "subtract", "merge low", "replace"],
          params: [
            { id: "p06-vl-vis", name: "Vector Layer Visibility (Vis)", unit: "Col 0 Eye", desc: "Toggles display of all vectors on that layer; header click toggles master visibility.", keywords: ["visibility", "vector layer"] },
            { id: "p06-vl-lock", name: "Vector Layer Lock", unit: "Col 1 Padlock", desc: "Prevents accidental selection or modification of vectors on locked layers.", keywords: ["lock"] },
            { id: "p06-vl-color", name: "Vector Layer Color & Sort", unit: "Col 2 / Col 3", desc: "Assigns 2D display color for unselected contours and sorts layer rows A–Z / Z–A.", keywords: ["color", "sort"] },
            { id: "p06-rl-add", name: "Relief Combine: Add (+)", unit: "ReliefLayersDock", desc: "Sums this layer's Z heights directly onto underlying relief layers.", keywords: ["add", "relief combine"] },
            { id: "p06-rl-high", name: "Relief Combine: Merge High", unit: "ReliefLayersDock", desc: "Keeps the highest Z value at every pixel between this layer and underlying layers.", keywords: ["merge high"] },
            { id: "p06-rl-sub", name: "Relief Combine: Subtract (-)", unit: "ReliefLayersDock", desc: "Subtracts this layer's Z height from underlying layers to carve recessed pockets/details.", keywords: ["subtract"] },
            { id: "p06-rl-low", name: "Relief Combine: Merge Low", unit: "ReliefLayersDock", desc: "Keeps the lowest Z value at every pixel across active relief layers.", keywords: ["merge low"] },
            { id: "p06-rl-rep", name: "Relief Combine: Replace", unit: "ReliefLayersDock", desc: "Overwrites underlying Z heights wherever this layer is non-zero.", keywords: ["replace"] }
          ]
        },
        {
          id: "p06-bmp-dock",
          title: "Bitmap Layers Dock Controls",
          keywords: ["bitmap", "contrast", "opacity", "x y ref", "center", "corner", "rot", "pivot", "1:1 dpi", "set dpi", "realign"],
          params: [
            { id: "p06-bl-contrast", name: "Contrast (Whitewash)", unit: "0 – 100 %", desc: "Lightens bitmap colors toward white to make dark traced vectors stand out clearly.", keywords: ["contrast"] },
            { id: "p06-bl-opacity", name: "Opacity (Alpha)", unit: "0 – 100 %", desc: "Controls transparency of the active bitmap sheet.", keywords: ["opacity"] },
            { id: "p06-bl-xyref", name: "X, Y Ref Toggle (Center | Corner)", unit: "Segmented Button", desc: "Selects whether numerical X/Y/W/H edits keep the bitmap center (default) or corner fixed.", keywords: ["x y ref", "center", "corner"] },
            { id: "p06-bl-rot", name: "Rot (°), Step & Reset Pivot", unit: "° + Button", desc: "Rotates the bitmap numerically by Step° increments or interactively when unlocked; Reset Pivot restores center pivot.", keywords: ["rot", "reset pivot"] },
            { id: "p06-bl-dpi", name: "1:1 DPI / Set DPI... / Fit Model", unit: "3 Action Buttons", desc: "Restores physical scanner DPI, assigns a custom DPI value, or scales proportionally to stock bounds.", keywords: ["1:1 dpi", "set dpi", "fit model"] }
          ]
        }
      ]
    }
  ]
});
