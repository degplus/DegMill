registerDegMillManualModule("en", {
  id: "mod-6-cam3d",
  num: "06",
  title: "3D CAM & Production",
  pages: [
    {
      id: "p27-cam-roughing",
      title: "3D Roughing (Z-Level)",
      lead: "Every slice calculation, area boundary, machining allowance, raster angle, and profile pass control in Z-Level Roughing.",
      meta: { menu: "Toolpaths → New 3D Toolpath → 3D Roughing (Z-Level)...", shortcut: "—", dock: "ToolpathSettingsDock" },
      sections: [
        {
          id: "p27-params",
          title: "3D Roughing Individual Parameters",
          keywords: ["whole relief", "selected vector", "automatic boundary", "use model limits", "start z", "allowance", "last z layer", "slices", "offset", "raster", "climb", "conventional", "profile pass"],
          params: [
            { id: "p27-stats", name: "Relief Stats (Thickness, ZMax, ZMin)", unit: "Read-only", desc: "Displays composite relief Z span before slice setup.", keywords: ["zmax", "zmin"] },
            { id: "p27-area", name: "Machining Area", unit: "Whole Relief / Selected Vector / Automatic Boundary", desc: "Clears across full stock, inside a chosen closed boundary vector, or inside auto-detected relief edges.", keywords: ["whole relief", "automatic boundary"] },
            { id: "p27-area-off", name: "Area Boundary Offset", unit: "mm / in", desc: "Expands or contracts boundary limits horizontally around the relief silhouette.", keywords: ["boundary offset"] },
            { id: "p27-limits", name: "Use Model Limits", unit: "Checkbox", desc: "Locks Start Z and Last Z Layer automatically to composite relief min/max Z extents.", keywords: ["use model limits"] },
            { id: "p27-startz", name: "Start Z / Surface", unit: "mm / in", desc: "Top elevation where the first horizontal roughing slice begins.", keywords: ["start z"] },
            { id: "p27-allow", name: "Allowance (Finishing Skin)", unit: "mm / in", desc: "Uniform 3D stock margin preserved above the relief surface for subsequent Ball-Nose finishing.", keywords: ["roughing allowance", "skin"] },
            { id: "p27-lastz", name: "Last Z Layer & Slices Readout", unit: "mm + Slice Count/Thickness", desc: "Deepest Z floor machined by roughing; shows exact horizontal slice count & slice thickness.", keywords: ["last z layer", "number of slices"] },
            { id: "p27-strat-off", name: "Strategy: Offset (+ Climb/Conv & Outside/Inside)", unit: "Radio + Options", desc: "Clears each Z slice using concentric loops around relief islands with Climb/Conventional and Outside-In vs. Inside-Out control.", keywords: ["offset roughing"] },
            { id: "p27-strat-ras", name: "Strategy: Raster (+ Angle & Profile Pass)", unit: "Radio + ° + None/First/Last", desc: "Clears each Z slice with parallel lines at Raster Angle; optionally adds a Profile Rest Pass before (First) or after (Last) rastering.", keywords: ["raster angle", "profile pass", "first", "last"] },
            { id: "p27-ramps-tool", name: "Ramps, Tool Override & Safe Z / Home", unit: "Controls", desc: "Supports diagonal entry ramps into pockets, cutter speeds/stepdown, and Safe Z/Home clearances.", keywords: ["roughing ramps"] }
          ]
        }
      ]
    },
    {
      id: "p28-cam-finishing",
      title: "3D Finishing (Relief)",
      lead: "Every area selection, boundary offset/direction, raster/offset strategy, and stay-down link control in 3D Finishing.",
      meta: { menu: "Toolpaths → New 3D Toolpath → 3D Finishing (Relief)...", shortcut: "—", dock: "ToolpathSettingsDock" },
      sections: [
        {
          id: "p28-params",
          title: "3D Finishing Individual Parameters",
          keywords: ["whole relief", "selected vectors", "automatic boundary", "inside vector", "outside vector", "boundary offset", "inward", "outward", "raster", "offset", "climb", "conventional", "stay-down", "allowance", "stepover"],
          params: [
            { id: "p28-area", name: "Area", unit: "Whole Relief / Selected Vectors / Automatic Boundary", desc: "Machines the entire relief block, restricts passes to selected closed vectors (Inside or Outside Vector), or follows raised relief edges automatically.", keywords: ["whole relief", "selected vectors"] },
            { id: "p28-bnd-off", name: "Boundary Offset & Offset Direction", unit: "mm + Inward (Shrink) / Outward (Expand)", desc: "Shrinks or expands boundary walls (set to Tool Radius when carving full raised vertical relief walls cleanly).", keywords: ["boundary offset", "inward", "outward"] },
            { id: "p28-strat-ras", name: "Strategy: Raster (+ Angle °)", unit: "Combo + Degrees", desc: "Parallel back-and-forth surface passes rotated to Angle° (aligned along wood grain for smooth carving).", keywords: ["raster angle", "3d raster"] },
            { id: "p28-strat-off", name: "Strategy: Offset (+ Climb/Conv & Inside/Outside)", unit: "Combo + Radios", desc: "Continuous concentric contour-hugging spiral passes across rounded/medallion designs.", keywords: ["3d offset"] },
            { id: "p28-staydown", name: "Use smooth stay-down connections", unit: "Checkbox", desc: "Connects adjacent passes directly across the relief surface without jarring Z retracts/plunges.", keywords: ["stay-down"] },
            { id: "p28-allow", name: "Allowance & Stepover", unit: "mm + % (typically 6–12%)", desc: "Offset skin above surface + tight Stepover spacing controlling cusp height and finish smoothness.", keywords: ["stepover", "allowance"] }
          ]
        }
      ]
    },
    {
      id: "p29-cam-feature-templates",
      title: "Feature Machining, Templates & Kinematic Summary",
      lead: "Every Feature/Inlay parameter, multi-Z slice control, Toolpath Template (.degtpl), Batch Calculate, and Kinematic Report field.",
      meta: { menu: "Toolpaths → Feature Machining / Templates / Batch / Summary", shortcut: "—", dock: "ToolpathSettingsDock / ToolpathSummaryDialog" },
      sections: [
        {
          id: "p29-feature",
          title: "Feature / Inlay Machining Individual Controls",
          keywords: ["positive feature", "negative feature", "centerline feature", "top edge", "bottom edge", "sharpen top", "sharpen base", "feature allowance", "clear internal islands", "constant allowance", "outer vector", "profile only", "roughing", "overcut distance", "multiple z passes", "drop tool", "project tool", "stay-down"],
          params: [
            { id: "p29-ft-type", name: "Feature Type", unit: "Positive | Negative | Centerline", desc: "Raised male inlay/boss (Positive), recessed female socket (Negative), or 3D groove (Centerline).", keywords: ["positive feature", "negative feature", "centerline"] },
            { id: "p29-ft-edge", name: "Vector on Top Edge vs. Bottom Edge + Sharpen Top/Base", unit: "2 Radios + 2 Checks", desc: "Defines whether vector traces wall crest or root and lifts V-bits sharply into inside/outside corner bevels.", keywords: ["top edge", "bottom edge", "sharpen"] },
            { id: "p29-ft-posopts", name: "Feature Allowance, Clear Internal Islands & Area Rule", unit: "mm + Check + 2 Radios", desc: "Sets standoff clearance, optionally clears enclosed holes, and switches between constant margin around vector or Outer vector outer-limit.", keywords: ["clear internal islands", "feature allowance"] },
            { id: "p29-ft-cutmode", name: "Profile Only vs. Roughing (Offset / Raster + Angle)", unit: "Radios + °", desc: "Cuts strictly along feature perimeter or clears bulk pockets around raised features.", keywords: ["profile only", "roughing"] },
            { id: "p29-ft-overcut", name: "Overcut Distance, Wall Allowance & Multiple Z Passes", unit: "mm + Check + Z List", desc: "Sets inlay socket fit clearance, wall allowance, and explicit linear Z depth steps.", keywords: ["overcut distance", "multiple z passes"] },
            { id: "p29-ft-proj", name: "Drop Tool vs. Project Tool, Cutting Direction, Tolerance & Stay-Down", unit: "2 Radios + Controls", desc: "Drops cutter axially to relief surface or projects along 3D contours with continuous Stay-Down traversal.", keywords: ["drop tool", "project tool"] }
          ]
        },
        {
          id: "p29-tpl-sum",
          title: "Templates (.degtpl), Batch Calculate & Summary Dialog",
          keywords: ["save template", "load template", "degtpl", "batch calculate", "rapid rate", "scale multiplier", "accel limits", "scope", "save", "print"],
          params: [
            { id: "p29-tpl", name: "Load / Save Toolpaths as Template", unit: ".degtpl / .json", desc: "Exports and reloads complete toolpath recipes with cutter parameters across projects.", keywords: ["degtpl", "template"] },
            { id: "p29-batch", name: "Batch Calculate Toolpaths...", unit: "Toolpaths Menu", desc: "Recomputes all queued/outdated toolpaths in sequence across the active document.", keywords: ["batch calculate"] },
            { id: "p29-sum-ctrl", name: "Toolpath Summary: Rapid Rate, Scale Multiplier, Accel Limits & Scope", unit: "Dialog Controls", desc: "Calculates length, plunge count, and accurate cycle time using per-axis X/Y/Z acceleration look-ahead; exports .txt or Printable Report.", keywords: ["scale multiplier", "accel limits", "summary"] }
          ]
        }
      ]
    }
  ]
});
