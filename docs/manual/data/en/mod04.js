registerDegMillManualModule("en", {
  id: "mod-4-relief",
  num: "04",
  title: "Bitmap & 3D Relief Modeling",
  pages: [
    {
      id: "p14-bitmap-vectorize",
      title: "Bitmap Import & Vectorize Bitmap",
      lead: "Every sizing mode and tracing threshold, palette, speckle, smooth, and corner control individually.",
      meta: { menu: "Bitmap → Import Image / Vectorize Bitmap", shortcut: "—", dock: "BitmapImportDialog & Tool Settings" },
      sections: [
        {
          id: "p14-bmp-imp",
          title: "Bitmap Import Dialog Controls",
          keywords: ["original physical size", "fit to model", "custom dpi", "center imported bitmap"],
          params: [
            { id: "p14-bi-1to1", name: "Original Physical Size (1:1 Scanner)", unit: "Radio Button", desc: "Sizes the image physically from its embedded DPI metadata (PNG/JPG/TIF).", keywords: ["1:1 scanner"] },
            { id: "p14-bi-fit", name: "Fit to Model Bounds (Proportional)", unit: "Radio Button", desc: "Scales bitmap proportionally to fill current stock dimensions without distortion.", keywords: ["fit to model bounds"] },
            { id: "p14-bi-cdpi", name: "Custom DPI Override", unit: "Radio + DPI", desc: "Lets you enter explicit DPI resolution before placing on canvas.", keywords: ["custom dpi"] },
            { id: "p14-bi-cen", name: "Center imported bitmap in model", unit: "Checkbox", desc: "Places the imported image centered at the model center.", keywords: ["center imported bitmap"] }
          ]
        },
        {
          id: "p14-vectorize",
          title: "Vectorize Bitmap Individual Parameters",
          keywords: ["source", "auto threshold otsu", "threshold", "reduce colors", "speckle", "smooth", "corners"],
          params: [
            { id: "p14-vz-src", name: "Source", unit: "Active Bitmap Layer / All Visible Merged", desc: "Traces a single sheet or merges visible layers via Darken blend prior to vectorizing.", keywords: ["active bitmap layer"] },
            { id: "p14-vz-otsu", name: "Auto Threshold (Otsu)", unit: "Checkbox", desc: "Automatically computes optimal black-and-white split threshold from image luminance histogram.", keywords: ["otsu"] },
            { id: "p14-vz-thresh", name: "Threshold", unit: "0 – 255", desc: "Manual grayscale cutoff when Auto Threshold is unchecked.", keywords: ["threshold"] },
            { id: "p14-vz-colors", name: "Reduce Colors (Color Palette)", unit: "2 – 16 Swatches", desc: "Quantizes colored artwork into 2–16 clickable swatches so you can trace specific color regions cleanly.", keywords: ["reduce colors", "colors"] },
            { id: "p14-vz-speckle", name: "Speckle", unit: "0 – 100 px", desc: "Suppresses tiny dust speckles/islands whose pixel area falls below threshold.", keywords: ["speckle"] },
            { id: "p14-vz-smooth", name: "Smooth", unit: "0.00 – 1.00", desc: "Controls cubic curve smoothing weight during contour extraction.", keywords: ["smooth"] },
            { id: "p14-vz-corners", name: "Corners", unit: "0.00 – 1.33", desc: "Sharp corner preservation factor (lower = sharper vertices; higher = smoother continuous turns).", keywords: ["corners"] }
          ]
        }
      ]
    },
    {
      id: "p15-relief-image-edit",
      title: "Image to Relief & Relief Editing Tools",
      lead: "Every slider and checkbox across Image to Relief, Smooth, Scale Z, Offset, Zero Inside/Outside, and Transform Relief.",
      meta: { menu: "Bitmap → Image to Relief / Relief → Edit", shortcut: "Shift+Del (Reset)", dock: "Tool Settings" },
      sections: [
        {
          id: "p15-rel-img",
          title: "Image to Relief Individual Controls",
          keywords: ["channel", "luminance", "max z", "base z", "gamma", "pre-smooth", "bas-relief", "invert depth", "zero pure background", "threshold"],
          params: [
            { id: "p15-ri-src", name: "Source & Channel", unit: "Luminance / Red / Green / Blue / Alpha", desc: "Picks source layer and which color channel drives heightfield values.", keywords: ["luminance", "channel"] },
            { id: "p15-ri-maxz", name: "Max Z", unit: "mm / in", desc: "Maximum relief peak height mapped to pure bright (or inverted) pixels.", keywords: ["max z"] },
            { id: "p15-ri-basez", name: "Base Z", unit: "mm / in", desc: "Vertical plinth offset added underneath the converted relief.", keywords: ["base z"] },
            { id: "p15-ri-gamma", name: "Gamma", unit: "0.20 – 3.00", desc: "Non-linear tonal midtone brightness curve adjusting convexity/contrast.", keywords: ["gamma"] },
            { id: "p15-ri-presm", name: "Pre-Smooth", unit: "0.0 – 5.0 px", desc: "Applies Gaussian blur to source pixels before height conversion to remove JPG compression blocks.", keywords: ["pre-smooth"] },
            { id: "p15-ri-bas", name: "Bas-Relief", unit: "0 – 100 %", desc: "Compresses macro depth into coin/medallion bas-relief while amplifying local fine surface details.", keywords: ["bas-relief"] },
            { id: "p15-ri-inv", name: "Invert Depth (Dark High)", unit: "Checkbox", desc: "Maps dark tones as tall peaks and white tones as valleys (useful for line drawings).", keywords: ["invert depth"] },
            { id: "p15-ri-zbg", name: "Zero Pure Background + Threshold %", unit: "Checkbox + 0–30%", desc: "Snaps flat background margins strictly to Z=0 so blank borders never create toolpath chatter.", keywords: ["zero pure background"] }
          ]
        },
        {
          id: "p15-rel-edit",
          title: "Smooth, Scale Z, Offset, Zero & Transform Relief Controls",
          keywords: ["radius", "passes", "edge guard", "feather edge", "scale factor", "target height", "vertical z shift", "zero inside", "zero outside"],
          params: [
            { id: "p15-sm-rad", name: "Smooth: Radius / Passes / Edge Guard / Feather Edge", unit: "0.2–15 mm / 1–10 / 0–100% / mm", desc: "Controls smoothing blur width, iteration count, sharp-crest preservation (Edge Guard %), and smooth vector mask falloff.", keywords: ["edge guard", "feather edge"] },
            { id: "p15-sc-fac", name: "Scale Relief: Scale Factor", unit: "0.001 – 100.0 x", desc: "Multiplies current active layer Z heights proportionally with live 3D Z Range preview.", keywords: ["scale factor"] },
            { id: "p15-sc-tgt", name: "Scale Relief: Target Height & Clip to Selected Vectors", unit: "mm + Checkbox", desc: "Rescales proportionally until the peak reaches exact Target Height (optionally clipped inside vectors).", keywords: ["target height"] },
            { id: "p15-of-val", name: "Offset Relief (3D Shell) + Vertical Z Shift Only", unit: "±mm + Checkbox", desc: "Dilates (+) or erodes (-) surface normals uniformly, or shifts solely along vertical Z.", keywords: ["vertical z shift"] },
            { id: "p15-ze-inout", name: "Zero Inside / Zero Outside Vector(s) + Feather Edge", unit: "mm Blend", desc: "Clears relief heights inside or outside closed vectors with optional smooth Feather Edge transition.", keywords: ["zero inside", "zero outside"] },
            { id: "p15-tr-rel", name: "Transform Relief: W/H/Z Range, Maintain Aspect, Origin X/Y, dX/dY, Angle, Combine Mode", unit: "Free / Active Layer", desc: "Scales, moves, rotates, and blends the active 3D relief heightfield using 5 combine modes.", keywords: ["transform relief", "z range"] }
          ]
        }
      ]
    },
    {
      id: "p16-shape-editor",
      title: "Shape Editor (F12)",
      lead: "Every parametric shape profile, angle, height limit, and combine option inside Shape Editor.",
      meta: { menu: "Relief → Create → Shape Editor...", shortcut: "F12", dock: "Tool Settings" },
      sections: [
        {
          id: "p16-params",
          title: "Shape Editor Individual Parameters",
          keywords: ["shape editor", "f12", "dome", "pyramid", "cone", "flat", "angle", "cone height", "start height", "draft angle", "auto radius", "auto apex", "limit height", "combine mode"],
          params: [
            { id: "p16-prof", name: "Shape Profile", unit: "Dome / Pyramid / Cone / Flat", desc: "Dome creates rounded elliptical cross sections; Pyramid builds angled flat planes from edges; Cone rises linearly; Flat extrudes vertical walls.", keywords: ["dome", "pyramid", "cone", "flat"] },
            { id: "p16-ang", name: "Angle", unit: "0.1 – 89.9°", desc: "Surface entry angle from the closed vector boundary for Dome and Pyramid shapes.", keywords: ["shape angle"] },
            { id: "p16-coneh", name: "Cone Height", unit: "0.1 – 100.0 mm", desc: "Apex peak elevation when Cone profile is active.", keywords: ["cone height"] },
            { id: "p16-starth", name: "Start Height", unit: "-50.0 – 100.0 mm", desc: "Vertical plinth wall height added underneath the perimeter before sloping inward.", keywords: ["start height"] },
            { id: "p16-draft", name: "Draft Angle", unit: "0.0 – 45.0°", desc: "Tapered side draft angle applied cleanly to Start Height walls.", keywords: ["draft angle"] },
            { id: "p16-autorad", name: "Auto Radius & Auto Apex", unit: "Checkboxes", desc: "Computes natural dome curvature radius and central peak apex automatically (uncheck to override manually).", keywords: ["auto radius", "auto apex"] },
            { id: "p16-limh", name: "Limit Mode & Limit Height", unit: "No Limit / Limit Height / Scale to Height", desc: "Flattens top plateau above Limit Height or proportionally rescales peak without flat truncation.", keywords: ["limit height"] },
            { id: "p16-comb", name: "Combine Mode (6 Blend Icons)", unit: "Add / Subtract / Merge High / Merge Low / Multiply / Replace", desc: "Determines how the generated 3D shape blends with existing geometry on the active relief layer.", keywords: ["combine mode", "merge high", "multiply"] }
          ]
        }
      ]
    },
    {
      id: "p17-extrude-tworail",
      title: "Extrude Relief & Two-Rail Sweep",
      lead: "Every Drive Rail, Seam Alignment, Cross Section, Height Scale, and Blend option individually.",
      meta: { menu: "Relief → Create → Extrude / Two-Rail Sweep", shortcut: "—", dock: "Tool Settings" },
      sections: [
        {
          id: "p17-extrude",
          title: "Extrude Relief Individual Parameters",
          keywords: ["extrude", "drive vector", "profile", "mirror half", "height scale", "base z offset"],
          params: [
            { id: "p17-ex-drive", name: "Drive Vector & Cross Section Profile", unit: "Slot Pickers + Reverse", desc: "Sweeps the cross-section shape cleanly along the assigned Drive centerline (supports Flip/Reverse badges).", keywords: ["drive vector"] },
            { id: "p17-ex-mir", name: "Mirror Half-Profile (Symmetric)", unit: "Checkbox", desc: "Mirrors an open half-section symmetrically across the drive curve axis.", keywords: ["mirror half-profile"] },
            { id: "p17-ex-sc", name: "Height Scale", unit: "0.10 – 5.00 x", desc: "Multiplies profile Z height along the extrusion.", keywords: ["height scale"] },
            { id: "p17-ex-zoff", name: "Base Z Offset", unit: "-50.0 – 100.0 mm", desc: "Shifts the entire extruded molding vertically in Z before combining.", keywords: ["base z offset"] }
          ]
        },
        {
          id: "p17-tworail",
          title: "Two-Rail Sweep Individual Parameters",
          keywords: ["two-rail", "swap rails", "auto-align closed seam", "seam shift", "pos", "span align", "smooth section blend", "height scale"],
          params: [
            { id: "p17-2r-r12", name: "Drive Rails 1 & 2 (Reverse / Swap Rails 1 ↔ 2)", unit: "Slot Pickers", desc: "Assigns the two boundary guide rails; Flip reverses sweep direction and Swap exchanges Rail 1/2 orientation.", keywords: ["swap rails"] },
            { id: "p17-2r-seam", name: "Auto-Align Closed Seam", unit: "Checkbox", desc: "Automatically aligns start nodes on closed rail loops to prevent diagonal twisting.", keywords: ["auto-align closed seam"] },
            { id: "p17-2r-shift", name: "Seam Shift", unit: "-50.0 – 50.0 %", desc: "Manually offsets closed rail seam phase percentage when fine-tuning corner twist.", keywords: ["seam shift"] },
            { id: "p17-2r-sec", name: "Cross Section Profiles (+ Pos %)", unit: "Multi-Section List", desc: "Adds 1 or more cross-section shapes positioned at explicit 0–100% stations along the rails.", keywords: ["cross section profiles"] },
            { id: "p17-2r-span", name: "Sweep Between Spans (Node-to-Node)", unit: "Checkbox", desc: "Locks sweep interpolation synchronously to matching rail node indices.", keywords: ["sweep between spans"] },
            { id: "p17-2r-cos", name: "Smooth Section Blend (Cosine)", unit: "Checkbox", desc: "Interpolates smoothly between consecutive cross sections using an ease-in/out cosine curve.", keywords: ["smooth section blend"] },
            { id: "p17-2r-hs", name: "Height Scale & Combine Mode", unit: "0.10–5.00x + 5 Modes", desc: "Multiplies swept height or stretches cross sections proportionally to rail separation width.", keywords: ["two-rail height scale"] }
          ]
        }
      ]
    },
    {
      id: "p18-spin-weave-texture",
      title: "Spin/Turn, Weave, Texture & Emboss Relief",
      lead: "Every revolution angle, weave crossing clearance, periodic texture pitch/amplitude, and Emboss compression parameter.",
      meta: { menu: "Relief → Create / Edit → Spin / Weave / Texture / Emboss", shortcut: "—", dock: "Tool Settings" },
      sections: [
        {
          id: "p18-spin-weave",
          title: "Spin/Turn & Weave Relief Controls",
          keywords: ["spin", "turn", "mirror half-profile", "start angle", "sweep angle", "z scale", "z offset", "weave", "ribbon width", "ribbon height", "crossing gap"],
          params: [
            { id: "p18-sp-half", name: "Spin/Turn: Mirror Half-Profile", unit: "Checkbox", desc: "Draws symmetric dome/turned profiles from a half-section.", keywords: ["mirror half-profile"] },
            { id: "p18-sp-ang", name: "Spin/Turn: Start Angle & Sweep Angle", unit: "0–360° / 1–360°", desc: "Creates partial revolved sectors or complete 360° medallions and turned bowls.", keywords: ["start angle", "sweep angle"] },
            { id: "p18-sp-z", name: "Spin/Turn: Z Scale & Z Offset", unit: "0.10–5.00x / ±mm", desc: "Rescales or translates revolved Z altitude before blending.", keywords: ["z scale", "z offset"] },
            { id: "p18-wv-wh", name: "Weave: Ribbon Width & Ribbon Height", unit: "0.5–50 / 0.1–30 mm", desc: "Sets flat/crowned strand width and peak height along ribbon paths.", keywords: ["ribbon width", "ribbon height"] },
            { id: "p18-wv-gap", name: "Weave: Crossing Gap & Z Offset", unit: "0–20 mm / ±mm", desc: "Clearance gap dips/lifts strands smoothly over-and-under at ribbon intersections.", keywords: ["crossing gap"] }
          ]
        },
        {
          id: "p18-tex-emb",
          title: "Texture Relief & Emboss Relief Controls",
          keywords: ["texture", "clip to selected", "concave dimples", "pitch x", "pitch y", "amplitude", "angle", "emboss"],
          params: [
            { id: "p18-tx-clip", name: "Texture: Clip to Selected Closed Vectors", unit: "Checkbox", desc: "Confines repeating procedural textures strictly inside chosen closed boundaries.", keywords: ["clip to selected"] },
            { id: "p18-tx-dimp", name: "Texture: Concave Dimples (Stipple)", unit: "Checkbox", desc: "Inverts periodic texture domes into hammered concave dimple pockets.", keywords: ["concave dimples", "stipple"] },
            { id: "p18-tx-pitch", name: "Texture: Pitch X & Pitch Y", unit: "0.5 – 50.0 mm", desc: "Sets periodic pattern spacing along X and Y.", keywords: ["pitch x", "pitch y"] },
            { id: "p18-tx-amp", name: "Texture: Amplitude, Angle & Z Offset", unit: "0.05–20 mm / ±180°", desc: "Sets peak-to-valley relief height, pattern orientation angle, and base offset.", keywords: ["amplitude", "texture angle"] },
            { id: "p18-em-tgt", name: "Emboss: Target Height & Clip to Selected Vectors", unit: "mm + Checkbox", desc: "Compresses macro height variation into shallow Target Height while keeping fine carved details crisp.", keywords: ["emboss", "target height"] }
          ]
        }
      ]
    },
    {
      id: "p19-sculpting",
      title: "Interactive 3D Sculpting Brushes",
      lead: "Every brush mode, falloff curve, radius, strength, filter radius, negative Z, and display control.",
      meta: { menu: "Relief → Sculpt → ...", shortcut: "[ / ] (Radius)", dock: "Tool Settings & 3D View" },
      sections: [
        {
          id: "p19-params",
          title: "Sculpting Brush & Limit Parameters",
          keywords: ["smooth", "deposit", "carve", "smudge", "eraser", "falloff curve", "hermite", "radius", "strength", "max rate", "filter radius", "stroke spacing", "allow negative z", "reset baseline", "sculpt display"],
          params: [
            { id: "p19-mode-sm", name: "Brush: Smooth", unit: "Tool Button", desc: "Averages sharp jagged spikes and blends seams seamlessly.", keywords: ["smooth brush"] },
            { id: "p19-mode-dep", name: "Brush: Deposit (Raise)", unit: "Tool Button", desc: "Adds virtual clay smoothly upward along the stroke path.", keywords: ["deposit brush"] },
            { id: "p19-mode-carve", name: "Brush: Carve (Dig)", unit: "Tool Button", desc: "Removes relief material smoothly downward along the stroke.", keywords: ["carve brush"] },
            { id: "p19-mode-smudge", name: "Brush: Smudge", unit: "Tool Button", desc: "Pushes and smears existing relief heights laterally along mouse travel.", keywords: ["smudge brush"] },
            { id: "p19-mode-erase", name: "Brush: Eraser", unit: "Tool Button", desc: "Progressively restores sculpted voxels back toward the saved Reset Baseline snapshot.", keywords: ["eraser brush"] },
            { id: "p19-falloff", name: "Falloff Curve", unit: "Hermite / Cosine / Spherical / Linear / Gaussian / Flat", desc: "Controls brush radial taper profile shown live by the dual-ring 3D cursor (#D97724 outer, #38BDF8 core).", keywords: ["falloff curve", "hermite", "gaussian"] },
            { id: "p19-radius", name: "Radius", unit: "0.5–9999 mm ([ / ] or Shift+Wheel)", desc: "Sets brush footprint diameter; resize dynamically with [ and ] or Shift+ScrollWheel.", keywords: ["brush radius", "[", "]"] },
            { id: "p19-strength", name: "Strength", unit: "1 – 100 %", desc: "Controls sculpting intensity applied per stamp.", keywords: ["strength"] },
            { id: "p19-maxrate", name: "Max Rate", unit: "0.05 – 9999 mm", desc: "Caps maximum cumulative height delta deposited/carved per stroke.", keywords: ["max rate"] },
            { id: "p19-filter", name: "Filter Radius (Smooth Only)", unit: "0.5 – 9999 mm", desc: "Sets spatial smoothing kernel radius; automatically disabled when non-Smooth brushes are active.", keywords: ["filter radius"] },
            { id: "p19-spacing", name: "Stroke Spacing", unit: "5 – 50 %", desc: "Percentage of brush radius between consecutive brush stamps along drag travel.", keywords: ["stroke spacing"] },
            { id: "p19-negz", name: "Allow Negative Z (Below Zero Plane)", unit: "Checkbox", desc: "Permits carving recesses deeper than Z=0 when active; otherwise clamps cleanly at Z=0.", keywords: ["allow negative z"] },
            { id: "p19-clipmask", name: "Clip to Selected Vectors & Reset Baseline", unit: "Checkbox + Button", desc: "Confines strokes inside selected closed boundaries, or captures current relief as Eraser baseline.", keywords: ["reset baseline", "clip mask"] },
            { id: "p19-disp", name: "3D Material & Sculpt Display Resolution", unit: "Native 1:1 / 1024px / 512px", desc: "Sets visual viewport mesh resolution and shading preset while keeping underlying relief edits at full 1:1 matrix fidelity.", keywords: ["sculpt display"] }
          ]
        }
      ]
    },
    {
      id: "p20-paste-3d",
      title: "Paste / Import 3D Model (STL/OBJ/IGES/STEP)",
      lead: "Every placement, axis rotation, mirror, unit conversion, and Z-projection combine control in Paste 3D Model.",
      meta: { menu: "Relief → Import → 3D Model...", shortcut: "—", dock: "Paste3DModelDialog" },
      sections: [
        {
          id: "p20-params",
          title: "Paste 3D Model Dialog Controls",
          keywords: ["position", "center", "rotate", "orient flat", "mirror", "meters to mm", "fit to material", "link x y z", "combine mode"],
          params: [
            { id: "p20-pos-xyz", name: "Position X / Y / Z & Center", unit: "mm + Button", desc: "Translates mesh anchor X/Y in stock and drops or raises mesh Z slicing plane relative to Zero Plane.", keywords: ["position z", "center"] },
            { id: "p20-rot-xyz", name: "Rotate X / Y / Z & Mirror X / Y / Z", unit: "° + Checkboxes", desc: "Orients the 3D mesh around orthogonal axes or mirrors along X, Y, or Z.", keywords: ["rotate", "mirror"] },
            { id: "p20-orient-flat", name: "Orient Flat (Lay on Bed)", unit: "Button", desc: "Automatically rotates the mesh so its widest flat face rests level against Z=0.", keywords: ["orient flat"] },
            { id: "p20-unit-conv", name: "Meters → mm (×1000) & Fit to Material", unit: "Action Buttons", desc: "Rescales meter-authored CAD meshes by 1000× cleanly or fits model dimensions to stock bounds.", keywords: ["meters to mm", "fit to material"] },
            { id: "p20-scale-xyz", name: "Size & Scale X / Y / Z + Link X/Y/Z", unit: "mm / Multiplier + Links", desc: "Lock uniform 3D scaling or stretch Z depth independently from X/Y footprint.", keywords: ["link z", "scale"] },
            { id: "p20-comb-mode", name: "Combine Mode", unit: "Merge High / Add / Replace / Merge Low", desc: "Blends projected heightfield into the active relief layer via Apply or Paste.", keywords: ["combine mode", "merge high"] }
          ]
        }
      ]
    }
  ]
});
