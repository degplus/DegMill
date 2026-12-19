registerDegMillManualModule("en", {
  id: "mod-5-cam2d",
  num: "05",
  title: "Tool Database & 2D CAM",
  pages: [
    {
      id: "p21-tool-database",
      title: "Tool Database & Cutter Parameters",
      lead: "Every cutter family (9 geometries), dimension, feed/speed parameter, and tool holder assembly field in SQLite Tool Database.",
      meta: { menu: "Toolpaths → Tool Database...", shortcut: "Ctrl+D", dock: "ToolDatabaseDialog / ToolEditorDialog" },
      sections: [
        {
          id: "p21-types",
          title: "Supported Cutter Geometries (All 9 Tool Types)",
          keywords: ["end mill", "ball nose", "tapered ball nose", "v-bit", "engraving", "bull nose", "drill", "roundover", "form tool"],
          params: [
            { id: "p21-t-endmill", name: "Tool Type: End Mill", unit: "Flat Cylindrical", desc: "Flat-bottomed straight flute cutter for 2D Profiling, Pockets, Z-Level Roughing, and V-Carve flat clearance.", keywords: ["end mill"] },
            { id: "p21-t-ball", name: "Tool Type: Ball Nose", unit: "Hemispherical Tip (R = D/2)", desc: "Rounded ball tip for smooth 3D Relief Finishing and contoured bevel transitions.", keywords: ["ball nose"] },
            { id: "p21-t-tapered", name: "Tool Type: Tapered Ball Nose", unit: "Tip Dia + Taper Angle + Cut Height", desc: "Tapered conical flutes with tiny ball tip providing rigid strength for deep high-detail 3D wood carvings.", keywords: ["tapered ball nose"] },
            { id: "p21-t-vbit", name: "Tool Type: V-Bit (Conical)", unit: "Diameter + V-Angle (Total)", desc: "Pointed conical cutter used for crisp V-Bit Carving, chamfers, lettering, and inlay bevels.", keywords: ["v-bit"] },
            { id: "p21-t-engrave", name: "Tool Type: Engraving", unit: "V-Angle + Tip Diameter (d_tip)", desc: "Flat-tipped conical cutter for fine micro-engraving in brass, aluminum, acrylic, and PCBs.", keywords: ["engraving", "tip diameter"] },
            { id: "p21-t-bull", name: "Tool Type: Bull Nose (Toric)", unit: "Diameter + Corner Radius", desc: "Flat center with rounded corner transition for clean pocket floors and semi-finishing.", keywords: ["bull nose", "corner radius"] },
            { id: "p21-t-drill", name: "Tool Type: Drill", unit: "Diameter + Point Angle", desc: "Dedicated twist/brad-point drill for axial plunge and peck drilling cycles.", keywords: ["drill"] },
            { id: "p21-t-roundover", name: "Tool Type: Roundover", unit: "Tip Dia + Corner Radius + Cut Height", desc: "Concave quarter-round edge-profiling bit for 2D Roundover toolpaths.", keywords: ["roundover"] },
            { id: "p21-t-form", name: "Tool Type: Form Tool", unit: "Create Custom Form Tool...", desc: "Revolves a selected open right half-profile vector from canvas into a custom architectural molding profile cutter.", keywords: ["form tool"] }
          ]
        },
        {
          id: "p21-fields",
          title: "Individual Geometry, Cutting & Holder Parameters",
          keywords: ["description", "tool no", "group", "material", "diameter", "stepdown", "stepover", "spindle speed", "feed rate", "plunge rate", "holder", "flute length", "stickout"],
          params: [
            { id: "p21-f-desc", name: "Description, Tool No (T), Group & Material", unit: "Text / Int / Carbide-HSS-PCD-Ceramic", desc: "Human-readable name, ATC slot T[T], folder category, and cutter substrate.", keywords: ["tool no", "carbide"] },
            { id: "p21-f-diam", name: "Diameter (D)", unit: "mm / in", desc: "Full outer cutting diameter used to compute all radial toolpath offsets.", keywords: ["diameter"] },
            { id: "p21-f-geom", name: "V-Angle (Total) / Corner Radius / Tip Diameter (d_tip) / Cut Height (H)", unit: "° / mm", desc: "Type-specific cutter dimensions verified live in the interactive Tool Diagram.", keywords: ["v-angle", "cut height"] },
            { id: "p21-f-stepdown", name: "Stepdown", unit: "mm / in", desc: "Maximum vertical depth removed per Z pass until reaching Finish Depth.", keywords: ["stepdown", "passo vertical", "paso vertical"] },
            { id: "p21-f-stepover", name: "Stepover", unit: "mm & % of Diameter", desc: "Lateral step distance between adjacent parallel passes. Small values (8–15%) yield smooth 3D finishes; larger (35–50%) maximize pocket/roughing removal rate.", keywords: ["stepover", "passo lateral", "paso lateral"] },
            { id: "p21-f-rpm", name: "Spindle Speed", unit: "RPM", desc: "Target spindle rotational speed emitted as S[S] to G-Code.", keywords: ["spindle speed", "rpm"] },
            { id: "p21-f-feed", name: "Feed Rate", unit: "mm/min (or in/min)", desc: "Horizontal XY cutting feed rate during active material removal (G1/G2/G3).", keywords: ["feed rate"] },
            { id: "p21-f-plunge", name: "Plunge Rate", unit: "mm/min (or in/min)", desc: "Vertical Z entry descent speed when entering stock.", keywords: ["plunge rate"] },
            { id: "p21-f-holder", name: "Holder Standard, Collet Outer Dia, Flute Length & Stickout", unit: "ER20 / Trim / Custom (mm)", desc: "Assembly envelope metadata (0 = Auto) stored alongside JSON export/import catalog portability.", keywords: ["holder standard", "flute length", "stickout"] }
          ]
        }
      ]
    },
    {
      id: "p22-cam-profile",
      title: "2D Profile Toolpath (Every Control)",
      lead: "Exhaustive 1-to-1 reference for every field inside ToolpathSettingsDock when creating a 2D Profile Toolpath.",
      meta: { menu: "Toolpaths → New 2D Toolpath → 2D Profile Toolpath...", shortcut: "—", dock: "ToolpathSettingsDock" },
      sections: [
        {
          id: "p22-side-allow",
          title: "Profile Side, Allowance & Final Pass",
          keywords: ["outside", "inside", "along", "allowance", "sharp corners", "final pass thickness", "final pass allowance", "last pass", "final pass feed rate"],
          params: [
            { id: "p22-side-out", name: "Profile: Outside / Right", unit: "Combo Option", desc: "Compensates cutter radius outside closed contours (or to the right of open vectors relative to contour direction).", keywords: ["outside", "cut side"] },
            { id: "p22-side-in", name: "Profile: Inside / Left", unit: "Combo Option", desc: "Compensates cutter radius inside closed holes/windows (or to the left of open vectors).", keywords: ["inside"] },
            { id: "p22-side-along", name: "Profile: Along", unit: "Combo Option", desc: "Drives cutter center directly on top of the vector with zero radial offset (scoring/grooving).", keywords: ["along"] },
            { id: "p22-allowance", name: "Allowance", unit: "±mm / in", desc: "Shifts radial cut further out/in: positive leaves material skin for a finish pass; negative overcuts for snug fit clearance.", keywords: ["allowance", "sobremetal"] },
            { id: "p22-sharp", name: "Sharp Corners", unit: "Checkbox", desc: "Loops/pivots cleanly to keep external corners crisp rather than rolling a radius around outer vertices.", keywords: ["sharp corners"] },
            { id: "p22-fp-thick", name: "Final Pass Thickness", unit: "Checkbox + mm", desc: "Splits the final vertical step so the bottom pass takes only a thin shaving slice for burr-free bottom edges.", keywords: ["final pass thickness", "last pass"] },
            { id: "p22-fp-allow", name: "Final Pass Allowance", unit: "Checkbox + mm", desc: "Holds radial wall stock back across roughing Z passes and trims it cleanly in one full-depth spring pass at Finish Depth.", keywords: ["final pass allowance", "last pass", "spring pass"] },
            { id: "p22-fp-feed", name: "Final Pass Feed Rate", unit: "Checkbox + mm/min", desc: "Overrides XY speed exclusively during the Final Pass finishing skim.", keywords: ["final pass feed rate", "last pass"] }
          ]
        },
        {
          id: "p22-depths-dir",
          title: "Cutting Depths, Direction & Tolerance",
          keywords: ["start depth", "finish depth", "plunge clearance", "tolerance", "climb", "conventional"],
          params: [
            { id: "p22-d-start", name: "Start Depth", unit: "mm / in", desc: "Z depth below Zero surface where cutting begins (set >0 when starting inside a previously machined pocket floor).", keywords: ["start depth"] },
            { id: "p22-d-finish", name: "Finish Depth", unit: "mm / in", desc: "Total depth cut from Z=0 (set equal to Material Thickness for full cutouts).", keywords: ["finish depth"] },
            { id: "p22-d-plunge-clr", name: "Plunge Clearance", unit: "mm / in", desc: "Height above Start Depth where rapid Z descent (G0) switches safely to Plunge Rate feed (G1).", keywords: ["plunge clearance"] },
            { id: "p22-d-tol", name: "Tolerance", unit: "mm / in", desc: "Geometric curve discretization tolerance along Béziers/arcs during offset calculation.", keywords: ["tolerance"] },
            { id: "p22-dir-climb", name: "Direction: Climb vs. Conventional", unit: "ComboBox", desc: "Climb aligns cutter tooth sweep with feed direction (cleaner edge on hardwoods/plastics); Conventional pushes against tooth rotation (reduces backlash pull).", keywords: ["climb", "conventional"] }
          ]
        },
        {
          id: "p22-leads-ramps",
          title: "Leads (Lead-In / Out) & Ramping Moves",
          keywords: ["lead in", "lead out", "no lead out", "distance", "overcut", "entry angle", "exit angle", "circular arc", "radius", "ramp from surface", "automatic placement", "spiral", "zig-zag", "smooth", "max ramp angle", "max ramp length", "min ramp length", "zig start height", "ramp feed rate"],
          params: [
            { id: "p22-ld-enable", name: "Add Lead In / Out Moves", unit: "Checkbox", desc: "Starts tool plunge off the finished contour wall and walks smoothly onto the profile path to avoid vertical dwell witness marks.", keywords: ["lead in", "lead out"] },
            { id: "p22-ld-noleadout", name: "No Lead Out", unit: "Checkbox", desc: "Applies approach lead-in only and retracts directly at end of loop (handy inside tight clearances).", keywords: ["no lead out"] },
            { id: "p22-ld-dist", name: "Lead Distance (D)", unit: "mm / in", desc: "Total approach length leading off the part wall before engaging final profile contour.", keywords: ["distance d"] },
            { id: "p22-ld-over", name: "Overcut (O)", unit: "mm / in", desc: "Overlaps past start node at full depth before exiting, removing tiny uncut witness seams.", keywords: ["overcut o"] },
            { id: "p22-ld-linear", name: "Linear Lead (Entry Angle / Exit Angle) + Ramp from Surface", unit: "Radio + ° + Check", desc: "Enters along a straight angled vector; optionally ramps Z continuously from top surface down the lead.", keywords: ["entry angle", "exit angle", "ramp from surface"] },
            { id: "p22-ld-circ", name: "Circular Arc Lead (Radius R) & Automatic Placement", unit: "Radio + mm + Check", desc: "Enters tangentially along an arc of radius R; Automatic Placement picks optimal span midpoints.", keywords: ["circular arc", "automatic placement"] },
            { id: "p22-rp-enable", name: "Add Ramping Moves (Spiral / Zig-Zag / Smooth)", unit: "Checkbox + 3 Radios", desc: "Enters material diagonally instead of vertical straight plunge: Spiral wraps continuously around perimeter; Zig-Zag oscillates forward/back; Smooth slopes entry spans cleanly.", keywords: ["spiral", "zig-zag", "smooth ramp"] },
            { id: "p22-rp-angle", name: "Max Ramp Angle (A)", unit: "Degrees (°)", desc: "Maximum downward slope angle relative to XY bed (keep 2–10° for hardwood, 1–3° for aluminum).", keywords: ["max ramp angle"] },
            { id: "p22-rp-len", name: "Max Ramp Length (L) & Min Ramp Length (Lmin)", unit: "mm / in", desc: "Constrains minimum and maximum horizontal run length used by each ramp stroke.", keywords: ["max ramp length", "min ramp length"] },
            { id: "p22-rp-zigs", name: "Zig Start Height (S)", unit: "mm / in", desc: "Safety standoff height above current pass top where Zig-Zag oscillation begins descending.", keywords: ["zig start height"] },
            { id: "p22-rp-feed", name: "Ramp Feed Rate", unit: "mm/min", desc: "Dedicated linear speed used specifically while ramping diagonally into stock.", keywords: ["ramp feed rate"] }
          ]
        },
        {
          id: "p22-tabs-seq",
          title: "Holding Tabs, Cut Sequence & Per-Toolpath Overrides",
          keywords: ["holding tabs", "auto add bridges", "update bridges", "constant number", "adaptive spacing", "3d bridges", "2d bridges", "cut sequence", "optimise", "text order", "spiral out", "manual", "lock start points", "safe z", "home"],
          params: [
            { id: "p22-tb-enable", name: "Add Holding Tabs (Auto Add / Update / Edit Manual)", unit: "Checkbox + Controls", desc: "Creates and manages holding tabs directly in the Profile toolpath (Constant number, Adaptive/Constant spacing, Length, Thickness, 3D Ramp vs. 2D Flat, Start Point tab).", keywords: ["holding tabs", "auto add bridges"] },
            { id: "p22-sq-auto", name: "Cut Sequence: Automatic vs. Manual", unit: "8 Sort Modes / Selection Order", desc: "Automatic sorts contours via Optimise (shortest travel), Text Order, Left-to-Right, Right-to-Left, Bottom-to-Top, Top-to-Bottom, Spiral Out, or Spiral In; Manual cuts in vector selection order.", keywords: ["cut sequence", "optimise", "spiral out"] },
            { id: "p22-sq-lock", name: "Do not change start points of contours", unit: "Checkbox", desc: "Locks custom green Start Points set in Node Editing rather than re-optimizing plunge vertices.", keywords: ["lock start points"] },
            { id: "p22-tp-tool", name: "Per-Toolpath Tool, Stepover, Stepdown, Feed/Plunge/RPM, Tool #", unit: "Tool Box", desc: "Overrides SQLite database cutter feeds or passes locally for this toolpath only.", keywords: ["stepover", "stepdown", "tool number"] },
            { id: "p22-tp-safez", name: "Safe Z & Home X / Y / Z", unit: "mm / in", desc: "Toolpath-level clearance and Home park coordinates checked by ToolpathSanityChecker before export.", keywords: ["safe z", "home z"] }
          ]
        }
      ]
    },
    {
      id: "p23-cam-pocket",
      title: "2D Pocket (Area Clearance)",
      lead: "Every strategy, start point, raster angle, island cleanup pass, stay-down, allowance, and ramp field inside 2D Pocket.",
      meta: { menu: "Toolpaths → New 2D Toolpath → 2D Pocket (Clearing)...", shortcut: "—", dock: "ToolpathSettingsDock" },
      sections: [
        {
          id: "p23-params",
          title: "2D Pocket Individual Parameters",
          keywords: ["pocket", "offset", "raster", "cutting direction", "start point", "inside", "outside", "raster angle", "profile cleanup pass", "stay-down", "allowance", "tolerance"],
          params: [
            { id: "p23-strat-off", name: "Strategy: Offset", unit: "Combo Option", desc: "Clears cavity via concentric offset rings hugging outer walls and internal islands cleanly (Corner Loops keep direction crisp).", keywords: ["offset pocket"] },
            { id: "p23-strat-ras", name: "Strategy: Raster", unit: "Combo Option", desc: "Clears cavity using fast back-and-forth parallel passes along Raster Angle.", keywords: ["raster pocket"] },
            { id: "p23-dir", name: "Cutting Direction", unit: "Climb / Conventional", desc: "Sets rotational engagement around pocket contours and islands.", keywords: ["cutting direction"] },
            { id: "p23-start", name: "Start Point (Offset Strategy)", unit: "Inside (Center Out) / Outside (Boundary In)", desc: "Choose whether concentric loops spiral outward from pocket center or step inward from the perimeter wall.", keywords: ["start point", "center out"] },
            { id: "p23-angle", name: "Raster Angle", unit: "Degrees (°)", desc: "Rotates parallel Raster clearing strokes (match wood grain at 0°/90° to minimize tear-out).", keywords: ["raster angle"] },
            { id: "p23-cleanup", name: "Profile Cleanup Pass + Separate Feed Rate", unit: "Checkbox + mm/min", desc: "Runs a continuous perimeter & island contour pass after Raster clearing to remove scalloped turnaround marks.", keywords: ["profile cleanup pass"] },
            { id: "p23-staydown", name: "Keep Tool Down (Stay-Down)", unit: "Checkbox", desc: "Links cleared sub-regions internally without retracting to Safe Z when no islands obstruct travel.", keywords: ["keep tool down", "stay-down"] },
            { id: "p23-allow", name: "Allowance & Tolerance", unit: "±mm / mm", desc: "Positive wall/island Allowance leaves stock for a crisp finishing pass; Tolerance sets curve approximation error.", keywords: ["pocket allowance", "tolerance"] },
            { id: "p23-depths-ramp", name: "Start/Finish Depth, Plunge Clearance, Ramps, Tool & Safe Z", unit: "mm / Tool Controls", desc: "Configures multi-pass Z pocket depth, diagonal ramp entry, cutter speeds, and Safe Z/Home clearances.", keywords: ["pocket depth", "ramps"] }
          ]
        }
      ]
    },
    {
      id: "p24-cam-vcarve",
      title: "V-Bit Carving Toolpath",
      lead: "Every V-Bit Carving parameter including Start Depth, Max Depth Limit, Clearance Tool, and Span Width Feedback.",
      meta: { menu: "Toolpaths → New 2D Toolpath → V-Bit Carving...", shortcut: "—", dock: "ToolpathSettingsDock" },
      sections: [
        {
          id: "p24-params",
          title: "V-Bit Carving Individual Parameters",
          keywords: ["v-bit", "start depth", "limit maximum cutting depth", "maximum vector width", "maximum cut depth", "tolerance", "clearance tool"],
          params: [
            { id: "p24-start", name: "Start Depth", unit: "mm / in", desc: "Vertical depth below surface where V-carving starts (e.g. carving inside an already recessed pocket floor).", keywords: ["start depth"] },
            { id: "p24-limit", name: "Limit maximum cutting depth", unit: "Checkbox + Max Z + Clearance Tool", desc: "Caps Z plunge cleanly at flat bottom depth on wide regions instead of letting the cone plunge through the stock bottom (supports flat-end clearance pocket).", keywords: ["limit maximum cutting depth", "flat depth"] },
            { id: "p24-maxw", name: "Maximum Vector Width (Inspector)", unit: "Read-only mm + Refresh", desc: "Measures and displays the widest closed span width found inside currently selected vectors.", keywords: ["maximum vector width"] },
            { id: "p24-maxd", name: "Maximum Cut Depth (Inspector)", unit: "Read-only mm", desc: "Calculates theoretical apex Z plunge depth at widest span for the selected V-Bit included angle.", keywords: ["maximum cut depth"] },
            { id: "p24-tol-tool", name: "Tolerance, Stepdown, Feeds, RPM & Safe Z", unit: "mm / mm/min", desc: "Controls Voronoi medial-axis resolution, multiple Z stepdowns on deep carves, feed speeds, and Safe Z.", keywords: ["v-carve tolerance", "corner lift"] }
          ]
        }
      ]
    },
    {
      id: "p25-cam-drilling",
      title: "2D Drilling Toolpath",
      lead: "Every target center selection mode, peck drilling cycle setting, and hole sequence option.",
      meta: { menu: "Toolpaths → New 2D Toolpath → 2D Drilling Toolpath...", shortcut: "—", dock: "ToolpathSettingsDock" },
      sections: [
        {
          id: "p25-params",
          title: "2D Drilling Individual Parameters",
          keywords: ["drill centre", "circular vectors", "all selected vectors", "all selected nodes", "toolpath plunges", "use peck drilling", "retract", "cut sequence"],
          params: [
            { id: "p25-mode-circ", name: "Drill Centre of: Selected circular vectors", unit: "Radio Button", desc: "Detects true circle centers strictly on circular vectors ignoring arbitrary rectangles/lines.", keywords: ["selected circular vectors"] },
            { id: "p25-mode-allv", name: "Drill Centre of: All selected vectors", unit: "Radio Button", desc: "Drills a single hole at the bounding-box center of every selected closed/open vector.", keywords: ["all selected vectors"] },
            { id: "p25-mode-nodes", name: "Drill Centre of: All selected nodes", unit: "Radio Button", desc: "Drills one hole cleanly at every vertex coordinate of selected polylines/shapes.", keywords: ["all selected nodes"] },
            { id: "p25-mode-tp", name: "Drill Centre of: Toolpath plunges", unit: "Radio Button", desc: "Drills pilot entry holes matching XY plunge vertices of an existing toolpath.", keywords: ["toolpath plunges"] },
            { id: "p25-peck", name: "Use Peck Drilling (+ Peck Step / Retract)", unit: "Checkbox + mm", desc: "Retracts the drill between incremental Stepdown plunges to clear deep wood/metal chips and prevent bit scorch.", keywords: ["use peck drilling", "retract"] },
            { id: "p25-depths-seq", name: "Start Depth, Finish Depth, Plunge Rate, RPM, Cut Sequence & Safe Z", unit: "mm / Sequence", desc: "Configures total hole Z depth, axial plunge rate, and path travel sorting.", keywords: ["finish depth", "cut sequence"] }
          ]
        }
      ]
    },
    {
      id: "p26-cam-roundover-halftone",
      title: "2D Roundover & CNC Halftone Toolpaths",
      lead: "Every edge-rounding control and tonal halftone matrix parameter individually documented.",
      meta: { menu: "Toolpaths → 2D Roundover / Bitmap → CNC Halftone", shortcut: "—", dock: "ToolpathSettingsDock / ToolSettingsDock" },
      sections: [
        {
          id: "p26-roundover",
          title: "2D Roundover Individual Parameters",
          keywords: ["roundover", "vector side", "auto depth", "top fillet", "radial allowance", "lead arc radius", "overcut overlap", "sharp external corners"],
          params: [
            { id: "p26-ro-side", name: "Vector Side", unit: "Outside / Inside", desc: "Runs Roundover profile around outside board edges or interior window openings.", keywords: ["vector side"] },
            { id: "p26-ro-auto", name: "Auto Depth from Tool Geometry", unit: "Checkbox", desc: "Automatically sets Finish Depth from the selected Roundover cutter's Cut Height (H) and Corner Radius.", keywords: ["auto depth"] },
            { id: "p26-ro-fil", name: "Top Fillet / Step", unit: "mm / in", desc: "Adds a deliberate upper decorative step/fillet offset slightly above the quarter-round shoulder.", keywords: ["top fillet"] },
            { id: "p26-ro-allow", name: "Radial Allowance", unit: "mm / in", desc: "Horizontal radial standoff from the vector wall preventing the pilot tip/flat from scoring the vertical side.", keywords: ["radial allowance"] },
            { id: "p26-ro-lead", name: "Lead Arc Radius & Overcut Overlap", unit: "mm / in", desc: "Smooth tangent entry/exit arc radius and closed-contour seam overlap distance.", keywords: ["lead arc radius", "overcut overlap"] },
            { id: "p26-ro-sharp", name: "Sharp External Corners", unit: "Checkbox", desc: "Keeps sharp mitered corners around outer edges rather than rolling rounded transitions.", keywords: ["sharp external corners"] }
          ]
        },
        {
          id: "p26-halftone",
          title: "CNC Halftone Individual Parameters",
          keywords: ["halftone", "grid dots", "staggered dots", "linear grooves", "sine wave", "pitch", "sample step", "wave period", "min size", "max size", "skip below", "gamma", "invert tone", "area-weighted", "pre-smooth", "bidirectional", "lift z", "modulate z", "stepdown"],
          params: [
            { id: "p26-ht-src", name: "Source & Clip Boundary (+ Margin)", unit: "Active / Merged + mm", desc: "Reads image luminance across active or darkened-merged layers, optionally clipped within selected vectors + Boundary Margin.", keywords: ["boundary margin"] },
            { id: "p26-ht-pat", name: "Pattern Topology (4 Modes)", unit: "Grid Dots | Staggered Dots | Linear Grooves | Sine Wave", desc: "Grid & Staggered punch conical V-bit dots; Linear & Sine Wave cut continuous variable-width V grooves.", keywords: ["grid dots", "staggered dots", "linear grooves", "sine wave"] },
            { id: "p26-ht-geom", name: "Angle, Pitch/Spacing, Sample Step & Wave Period", unit: "±180° / mm", desc: "Sets groove/dot rotation angle, center spacing between rows, along-line sampling density, and sine wavelength.", keywords: ["pitch", "sample step", "wave period"] },
            { id: "p26-ht-sizes", name: "Min Size, Max Size, Skip Below & Gamma", unit: "mm / 0.20–3.00", desc: "Sets minimum/maximum carved dot/groove width, omits sub-threshold highlights, and tunes midtone contrast Gamma.", keywords: ["min size", "max size", "skip below", "gamma"] },
            { id: "p26-ht-tone", name: "Invert Tone, Area-Weighted Dots & Pre-Smooth", unit: "3 Checkboxes", desc: "Inverts light/dark (white ink on dark paint), uses true geometric area weighting, and reduces photo noise before tracing.", keywords: ["invert tone", "area-weighted", "pre-smooth"] },
            { id: "p26-ht-motion", name: "Bidirectional Zig-Zag, Lift Z on White, Modulate Z & Respect Stepdown", unit: "4 Checkboxes", desc: "Alternates groove sweep direction, retracts Z over white margins, modulates sine depth smoothly, and enforces multi-pass Stepdown limits.", keywords: ["bidirectional", "lift z on white", "modulate z"] }
          ]
        }
      ]
    }
  ]
});
