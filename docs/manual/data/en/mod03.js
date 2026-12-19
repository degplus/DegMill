registerDegMillManualModule("en", {
  id: "mod-3-vectors",
  num: "03",
  title: "2D Vector CAD & Editing",
  pages: [
    {
      id: "p07-primitives-text",
      title: "Drawing Primitives & Text Tool",
      lead: "Every creation parameter for Lines, Polylines, Béziers, Arcs, Rectangles, Circles, Ellipses, Polygons, Stars, and Text.",
      meta: { menu: "Vectors → Create → ...", shortcut: "Shift+Q / Q / Shift+R / Shift+C...", dock: "Tool Settings" },
      sections: [
        {
          id: "p07-prim",
          title: "2D Primitives Individual Parameters",
          keywords: ["line", "polyline", "bezier", "arc", "rectangle", "circle", "ellipse", "polygon", "star"],
          params: [
            { id: "p07-line-xy", name: "Single Line: Start X/Y, End X/Y, Length, Angle", unit: "Shift+Q", desc: "Creates a 2-node straight segment specified either by endpoints or polar Length and Angle°.", keywords: ["single line", "shift+q"] },
            { id: "p07-poly", name: "Polyline: Next Point X / Y", unit: "Q", desc: "Places connected linear vertices sequentially via canvas clicks or exact coordinate typing.", keywords: ["polyline", "q"] },
            { id: "p07-bez", name: "Bézier Curve", unit: "Shift+B", desc: "Plots smooth cubic Bézier splines directly on canvas by clicking control points.", keywords: ["bezier", "shift+b"] },
            { id: "p07-arc-3pt", name: "Arc: 3 Points (Start, End, On-Arc)", unit: "Shift+A", desc: "Constructs an arc passing through clicked start, end, and mid-arc points.", keywords: ["arc 3 points"] },
            { id: "p07-arc-cen", name: "Arc: Center X/Y, Radius, Start/End Angle", unit: "Shift+A", desc: "Constructs an exact circular arc from center coordinates, radius, and angular sweep.", keywords: ["start angle", "end angle"] },
            { id: "p07-rect-wh", name: "Rectangle: Width, Height, Center X/Y, Corner Radius", unit: "Shift+R", desc: "Draws rectangles with positive external rounded corners or negative concave notched corners.", keywords: ["rectangle", "corner radius", "shift+r"] },
            { id: "p07-circ", name: "Circle: Radius, Diameter, Center X/Y", unit: "Shift+C", desc: "Draws closed circles controlled symmetrically by Radius or Diameter.", keywords: ["circle", "diameter", "shift+c"] },
            { id: "p07-ellip", name: "Ellipse: Radius X (Major), Radius Y (Minor), Center X/Y, Rotation Angle", unit: "Shift+E", desc: "Draws tilted closed ellipses with independent major and minor radii.", keywords: ["ellipse", "radius x", "shift+e"] },
            { id: "p07-poly-sides", name: "Polygon: Number of Sides, Radius, Center X/Y, Rotation Angle", unit: "Create Menu", desc: "Generates N-sided closed regular polygons.", keywords: ["polygon", "number of sides"] },
            { id: "p07-star-pts", name: "Star: Points, Outer Radius, Inner Radius, Center X/Y, Rotation Angle", unit: "Create Menu", desc: "Generates stars defined by point count and inner/outer radial ratio.", keywords: ["star", "outer radius", "inner radius"] }
          ]
        },
        {
          id: "p07-text",
          title: "Text Vector Tool Individual Parameters",
          keywords: ["text", "font type", "ttf", "hershey", "bold", "italic", "height", "tracking", "origin"],
          params: [
            { id: "p07-txt-str", name: "Text", unit: "Text Box", desc: "Multi-line string content converted into editable CAD curves on Apply.", keywords: ["text input"] },
            { id: "p07-txt-ftype", name: "Font Type", unit: "TrueType / Hershey Single-Line", desc: "Selects filled outline fonts (V-Bit / Pocket carving) or single-stroke Hershey fonts (fast On-Vector scoring).", keywords: ["hershey", "truetype"] },
            { id: "p07-txt-fam", name: "TTF Family / Bold / Italic", unit: "Font Selector + Toggles", desc: "Picks installed system font family and optional Bold / Italic weights.", keywords: ["bold", "italic"] },
            { id: "p07-txt-height", name: "Height", unit: "mm / in", desc: "Physical cap height of uppercase characters.", keywords: ["text height"] },
            { id: "p07-txt-track", name: "Tracking (Letter Spacing)", unit: "% / mm", desc: "Adjusts horizontal spacing between adjacent glyphs.", keywords: ["tracking"] },
            { id: "p07-txt-orig", name: "Origin X / Y", unit: "mm / in", desc: "Places text anchor coordinates with live dashed preview on canvas.", keywords: ["origin x", "origin y"] }
          ]
        }
      ]
    },
    {
      id: "p08-transform-align",
      title: "Transform, Align Vectors & Mirror Vectors",
      lead: "Every individual parameter in Transform (T), all 9 Align Vector commands, and all 11 Mirror Vector actions.",
      meta: { menu: "Vectors → Transform / Align / Mirror", shortcut: "T / F9 / Shift+F9", dock: "Tool Settings" },
      sections: [
        {
          id: "p08-transform",
          title: "Transform & Selection Properties (T)",
          keywords: ["transform", "x", "y", "width", "height", "aspect ratio", "angle", "pivot"],
          params: [
            { id: "p08-tr-xy", name: "Position X / Y", unit: "mm / in", desc: "Moves the selection's combined bounding-box center to exact Cartesian X/Y coordinates.", keywords: ["position x", "position y", "bbox center"] },
            { id: "p08-tr-wh", name: "Width / Height", unit: "mm / in", desc: "Resizes selection dimensions horizontally and vertically.", keywords: ["width", "height"] },
            { id: "p08-tr-aspect", name: "Maintain Aspect Ratio", unit: "Checkbox", desc: "Locks proportional scaling between Width and Height.", keywords: ["maintain aspect ratio"] },
            { id: "p08-tr-rot", name: "Angle / Pivot X / Pivot Y", unit: "° + mm", desc: "Rotates geometry around its bounding center or custom Pivot X/Y coordinates.", keywords: ["angle", "pivot x"] }
          ]
        },
        {
          id: "p08-align",
          title: "Align Vectors (All 9 Individual Commands)",
          keywords: ["align left", "align horizontal center", "align right", "align top", "align vertical center", "align bottom", "align center mutual", "anchor", "center in model", "f9", "shift+f9"],
          params: [
            { id: "p08-al-left", name: "Align Left", unit: "Vectors → Align Vectors", desc: "Aligns the left bounding edge of selected vectors to the anchor (last selected) vector's left edge.", keywords: ["align left", "alinhar a esquerda", "alinear izquierda"] },
            { id: "p08-al-hcen", name: "Align Horizontal Center", unit: "Vectors → Align Vectors", desc: "Aligns horizontal X centers of selected vectors onto the anchor vector's X center.", keywords: ["align horizontal center"] },
            { id: "p08-al-right", name: "Align Right", unit: "Vectors → Align Vectors", desc: "Aligns right bounding edges of selected vectors to the anchor vector's right edge.", keywords: ["align right"] },
            { id: "p08-al-top", name: "Align Top", unit: "Vectors → Align Vectors", desc: "Aligns top bounding edges of selected vectors to the anchor vector's top edge.", keywords: ["align top"] },
            { id: "p08-al-vcen", name: "Align Vertical Center", unit: "Vectors → Align Vectors", desc: "Aligns vertical Y centers of selected vectors onto the anchor vector's Y center.", keywords: ["align vertical center"] },
            { id: "p08-al-bot", name: "Align Bottom", unit: "Vectors → Align Vectors", desc: "Aligns bottom bounding edges of selected vectors to the anchor vector's bottom edge.", keywords: ["align bottom"] },
            { id: "p08-al-mutual", name: "Align Center (Mutual / Combined)", unit: "Vectors → Align Vectors", desc: "Requires ≥3 entities: keeps the last anchor stationary and translates all earlier vectors together as one rigid combined bounding box to the anchor center.", keywords: ["mutual", "combined"] },
            { id: "p08-al-anchor", name: "Align to Center of Last Selected (Anchor)", unit: "Shift+F9", desc: "Centers each selected vector individually onto the center of the last selected anchor vector.", keywords: ["shift+f9", "align to anchor"] },
            { id: "p08-al-model", name: "Center in Model", unit: "F9", desc: "Translates the selected vector(s) so their combined bounding-box center sits exactly at the model center.", keywords: ["f9", "center in model"] }
          ]
        },
        {
          id: "p08-mirror",
          title: "Mirror Vectors (All 11 Individual Commands & Options)",
          keywords: ["mirror top", "mirror center", "mirror bottom", "mirror left", "mirror right", "mirror across model", "across selected line", "copy original", "join mirrored"],
          params: [
            { id: "p08-mir-top", name: "Mirror Over Top (Vertical)", unit: "Menu / Tool Panel", desc: "Flips selected vector(s) vertically across the top edge of their bounding box.", keywords: ["mirror top"] },
            { id: "p08-mir-cv", name: "Mirror Over Center (V)", unit: "Menu / Tool Panel", desc: "Flips selected vector(s) vertically in place across their horizontal centerline.", keywords: ["mirror center v"] },
            { id: "p08-mir-bot", name: "Mirror Over Bottom (Vertical)", unit: "Menu / Tool Panel", desc: "Flips selected vector(s) vertically across their bottom edge.", keywords: ["mirror bottom"] },
            { id: "p08-mir-left", name: "Mirror Over Left (Horizontal)", unit: "Menu / Tool Panel", desc: "Flips selected vector(s) horizontally across their left edge.", keywords: ["mirror left"] },
            { id: "p08-mir-ch", name: "Mirror Over Center (H)", unit: "Menu / Tool Panel", desc: "Flips selected vector(s) horizontally in place across their vertical centerline.", keywords: ["mirror center h"] },
            { id: "p08-mir-right", name: "Mirror Over Right (Horizontal)", unit: "Menu / Tool Panel", desc: "Flips selected vector(s) horizontally across their right edge.", keywords: ["mirror right"] },
            { id: "p08-mir-modh", name: "Over Model (H) / Mirror Across Model (H)", unit: "Menu / Tool Panel", desc: "Mirrors geometry horizontally across the model's vertical X centerline.", keywords: ["across model h"] },
            { id: "p08-mir-modv", name: "Across Model (V) / Mirror Across Model (V)", unit: "Menu / Tool Panel", desc: "Mirrors geometry vertically across the model's horizontal Y centerline.", keywords: ["across model v"] },
            { id: "p08-mir-line", name: "Across Selected Line", unit: "Tool Panel", desc: "Mirrors target vectors across the last selected 2-point construction guide line.", keywords: ["across selected line"] },
            { id: "p08-mir-copy", name: "Copy original vectors (Ctrl)", unit: "Checkbox", desc: "Keeps originals untouched and produces mirrored duplicates (also toggled transiently while holding Ctrl).", keywords: ["copy original vectors"] },
            { id: "p08-mir-join", name: "Join mirrored vectors", unit: "Checkbox", desc: "Automatically welds coincident endpoints between original and mirrored halves into one closed contour.", keywords: ["join mirrored vectors"] }
          ]
        }
      ]
    },
    {
      id: "p09-node-bridges",
      title: "Node Editing (N) & Holding Bridges / Tabs",
      lead: "Every single Node Editing hotkey (S/K/Y/L/A/B/I/P/C/R/D), coordinate field, and Holding Bridge control.",
      meta: { menu: "Vectors → Node Editing / Bridges", shortcut: "N", dock: "Tool Settings" },
      sections: [
        {
          id: "p09-nodes",
          title: "Node Editing Individual Controls (N)",
          keywords: ["node", "smooth", "cusp", "corner", "symmetric", "span", "start point", "cut vector", "insert", "remove span", "delete node"],
          params: [
            { id: "p09-n-xy", name: "Node # / X / Y", unit: "SpinBoxes (mm)", desc: "Inspects active vertex index and moves the selected node to exact X/Y coordinates.", keywords: ["node x", "node y"] },
            { id: "p09-n-s", name: "Smooth Node", unit: "S", desc: "Converts selected vertex into C1 smooth tangent continuity across adjacent spans.", keywords: ["smooth", "s"] },
            { id: "p09-n-k", name: "Corner / Cusp Node", unit: "K", desc: "Unlinks Bézier control handles so each side pivots independently for sharp corners.", keywords: ["corner", "cusp", "k"] },
            { id: "p09-n-y", name: "Symmetric Node", unit: "Y", desc: "Forces collinear opposite Bézier handles of equal length.", keywords: ["symmetric", "y"] },
            { id: "p09-n-l", name: "Span to Line", unit: "L", desc: "Converts the clicked/hovered curved span into a straight line segment.", keywords: ["line", "l"] },
            { id: "p09-n-a", name: "Span to Arc", unit: "A", desc: "Converts the hovered span into a circular arc with interactive bulge handle.", keywords: ["arc", "a"] },
            { id: "p09-n-b", name: "Span to Bézier", unit: "B", desc: "Converts a straight line or arc span into a cubic Bézier curve with twin control handles.", keywords: ["bezier", "b"] },
            { id: "p09-n-i", name: "Insert Node / Bridge", unit: "I", desc: "Splits the hovered span by inserting a new node at cursor position without altering shape.", keywords: ["insert node", "i"] },
            { id: "p09-n-p", name: "Set Start Point", unit: "P", desc: "Marks the clicked node as the green Start Point where CAM toolpaths plunge first.", keywords: ["start point", "p"] },
            { id: "p09-n-c", name: "Cut Vector", unit: "C", desc: "Opens or splits the contour cleanly at the hovered node or span point.", keywords: ["cut vector", "c"] },
            { id: "p09-n-r", name: "Remove Span", unit: "R", desc: "Deletes the hovered segment between two nodes, leaving an open gap.", keywords: ["remove span", "r"] },
            { id: "p09-n-d", name: "Delete Node / Bridge", unit: "D", desc: "Removes the selected node cleanly and re-links neighboring nodes.", keywords: ["delete node", "d"] },
            { id: "p09-n-arrows", name: "Show Vector Direction Arrows", unit: "Checkbox", desc: "Draws directional chevrons specifically while Node Editing without affecting View menu arrows.", keywords: ["direction arrows"] }
          ]
        },
        {
          id: "p09-bridges",
          title: "Create Bridges / Holding Tabs Individual Parameters",
          keywords: ["bridges", "tabs", "constant number", "adaptive spacing", "constant spacing", "length", "thickness", "3d ramp", "2d flat", "start points"],
          params: [
            { id: "p09-br-method", name: "Method", unit: "Constant number / Adaptive spacing / Constant spacing", desc: "Places a fixed tab count per vector, adjusts density around corners/length, or spaces tabs at fixed mm pitch.", keywords: ["method", "adaptive spacing"] },
            { id: "p09-br-num", name: "Number / Distance", unit: "Count / mm", desc: "Target tab count (Constant number) or pitch spacing (Constant/Adaptive spacing).", keywords: ["number", "distance"] },
            { id: "p09-br-start", name: "Add bridge on start points", unit: "Checkbox", desc: "Forces a holding tab right on each vector's green plunge vertex.", keywords: ["bridge on start points"] },
            { id: "p09-br-len", name: "Length", unit: "mm / in", desc: "Horizontal tab span left uncut along the contour.", keywords: ["bridge length"] },
            { id: "p09-br-thick", name: "Thickness", unit: "mm / in", desc: "Remaining Z tab height above finish depth holding the part to the sheet.", keywords: ["bridge thickness"] },
            { id: "p09-br-type", name: "Type: 3D (Ramp) vs. 2D (Flat)", unit: "Radio Buttons", desc: "3D Ramp ramps Z smoothly up and down over the tab (cleaner walls); 2D Flat steps vertically.", keywords: ["3d ramp", "2d flat"] },
            { id: "p09-br-canvas", name: "Canvas Drag & Hotkeys", unit: "I / Drag / D", desc: "Press I to insert manually at cursor, drag turquoise circle along contour, drag white handles to resize length, press D or right-click to delete.", keywords: ["turquoise", "drag"] }
          ]
        }
      ]
    },
    {
      id: "p10-offset-fillet",
      title: "Offset, Fillet, Spline Smooth & Fit Arcs",
      lead: "Every direction, corner mode, Dog-Bone/T-Bone fillet mode, and curve smoothing tolerance individually explained.",
      meta: { menu: "Vectors → Offset / Fillet / Spline / Fit Arcs", shortcut: "Shift+O (Offset)", dock: "Tool Settings" },
      sections: [
        {
          id: "p10-offset",
          title: "Offset Vectors Individual Controls (Shift+O)",
          keywords: ["offset", "outwards", "inwards", "both sides", "radiused", "sharp", "miter", "bevelled", "tolerance", "delete original"],
          params: [
            { id: "p10-off-dir-out", name: "Outwards / Right", unit: "Radio Button", desc: "Offsets closed contours outward (or open contours to their right relative to direction).", keywords: ["outwards"] },
            { id: "p10-off-dir-in", name: "Inwards / Left", unit: "Radio Button", desc: "Offsets closed contours inward (shrinking) or open contours to their left.", keywords: ["inwards"] },
            { id: "p10-off-dir-both", name: "Both Sides", unit: "Radio Button", desc: "Generates simultaneous parallel offsets on both sides of the vector.", keywords: ["both sides"] },
            { id: "p10-off-round", name: "Corner: Radiused (Round)", unit: "Radio Button", desc: "Rolls circular fillets around convex corners at exact offset distance.", keywords: ["radiused"] },
            { id: "p10-off-sharp", name: "Corner: Sharp (Miter) + Max Sharp Offset Distance", unit: "Radio + mm", desc: "Extends pointed miter corners up to the maximum distance limit before beveling.", keywords: ["miter", "sharp"] },
            { id: "p10-off-bevel", name: "Corner: Bevelled (Chamfer)", unit: "Radio Button", desc: "Clips convex vertices with a straight chamfer line.", keywords: ["bevelled", "chamfer"] },
            { id: "p10-off-tol", name: "Curve tolerance", unit: "mm", desc: "Discretization precision when offsetting Béziers and circular arcs.", keywords: ["curve tolerance"] },
            { id: "p10-off-del", name: "Delete original vectors", unit: "Checkbox", desc: "Removes source contours immediately after creating the offset geometry.", keywords: ["delete original"] },
            { id: "p10-off-sel", name: "Select new vectors", unit: "Checkbox", desc: "Automatically transfers canvas selection to the generated offset curves.", keywords: ["select new vectors"] }
          ]
        },
        {
          id: "p10-fillet",
          title: "Fillet Corners (All 5 Interactive Modes)",
          keywords: ["fillet radius", "fillet arc", "dog bone", "t-bone", "external arc", "extend to sharp corner"],
          params: [
            { id: "p10-fil-rad", name: "Fillet Radius", unit: "mm / in", desc: "Target arc/relief radius; match to Tool Diameter ÷ 2 for CNC joinery slots.", keywords: ["fillet radius"] },
            { id: "p10-fil-norm", name: "Fillet Arc (Normal)", unit: "Radio Mode", desc: "Inserts an internal tangent circular arc blending two intersecting spans.", keywords: ["fillet arc"] },
            { id: "p10-fil-dog", name: "Dog Bone (CNC Relief)", unit: "Radio Mode", desc: "Cuts a diagonal circular relief pocket at 45° into sharp inside corners so square tenons seat flush.", keywords: ["dog bone"] },
            { id: "p10-fil-tbone", name: "T-Bone (Edge Relief)", unit: "Radio Mode", desc: "Extends a semicircular relief notch inline along one edge of a slot corner (hidden along one wall).", keywords: ["t-bone"] },
            { id: "p10-fil-ext", name: "External Arc", unit: "Radio Mode", desc: "Rounds convex outward intersections.", keywords: ["external arc"] },
            { id: "p10-fil-sharp", name: "Extend to Sharp Corner", unit: "Radio Mode", desc: "Trims/extends adjacent spans to meet at a crisp geometric apex with zero radius.", keywords: ["extend to sharp corner"] }
          ]
        },
        {
          id: "p10-spline-arcs",
          title: "Spline Vectors & Fit Arcs to Vectors",
          keywords: ["spline", "keep lines longer than", "ignore straight spans", "fit arcs", "preserve sharp corners", "corner angle threshold"],
          params: [
            { id: "p10-sp-tol", name: "Spline Tolerance", unit: "mm", desc: "Max chord deviation allowed when fitting smooth cubic Bézier spans.", keywords: ["spline tolerance"] },
            { id: "p10-sp-straight", name: "Preserve / Ignore Straight Spans + Keep Lines Longer Than", unit: "Radio + mm", desc: "Protects intentional straight CAD walls longer than threshold from being bowed into splines.", keywords: ["keep lines longer than"] },
            { id: "p10-fa-tol", name: "Fit Arcs Tolerance", unit: "mm", desc: "Approximates dense linear polygons using true circular arcs for smoother G2/G3 CNC motion.", keywords: ["fit arcs tolerance"] },
            { id: "p10-fa-corner", name: "Preserve Sharp Corners + Corner Angle Threshold", unit: "Checkbox + °", desc: "Breaks arc fitting at corners sharper than the specified angle threshold.", keywords: ["corner angle threshold"] }
          ]
        }
      ]
    },
    {
      id: "p11-booleans-trim",
      title: "Join, Close, Booleans, Trim, Slice & Clip",
      lead: "Every contour connection, Clipper2 boolean operation, interactive cutting tool, and boundary clipping mode.",
      meta: { menu: "Vectors → Join / Close / Booleans / Trim / Slice / Clip", shortcut: "Shift+X / Shift+S", dock: "Menu & Tool Settings" },
      sections: [
        {
          id: "p11-join-close",
          title: "Join & Close Vectors (7 Individual Modes)",
          keywords: ["join", "close", "smooth curve", "straight line", "move ends", "coincident"],
          params: [
            { id: "p11-jn-smooth", name: "Join: Smooth Curve", unit: "Vectors → Join", desc: "Connects selected open vectors using smooth tangent Bézier bridge spans.", keywords: ["join smooth"] },
            { id: "p11-jn-line", name: "Join: Straight Line", unit: "Vectors → Join", desc: "Connects endpoints within tolerance using straight line segments.", keywords: ["join line"] },
            { id: "p11-jn-move", name: "Join: Move Ends", unit: "Vectors → Join", desc: "Snaps nearby open endpoints directly together at their midpoint without adding extra spans.", keywords: ["move ends"] },
            { id: "p11-jn-coinc", name: "Join: Coincident Nodes", unit: "Vectors → Join", desc: "Fuses overlapping endpoints sitting within spatial tolerance.", keywords: ["coincident"] },
            { id: "p11-cl-modes", name: "Close Vectors (Smooth / Line / Move End)", unit: "Vectors → Close", desc: "Closes a single open contour back onto itself using a Bézier curve, straight line, or endpoint snap.", keywords: ["close vectors"] }
          ]
        },
        {
          id: "p11-bool-cut",
          title: "Combine / Booleans, Trim, Slice & Clip Boundary",
          keywords: ["weld", "union", "subtract", "intersect", "explode", "trim", "scissors", "slice", "clip inside", "clip outside", "delete boundary"],
          params: [
            { id: "p11-bo-weld", name: "Weld (Union)", unit: "Booleans", desc: "Fuses all overlapping closed vectors into one combined outer outline.", keywords: ["weld", "union"] },
            { id: "p11-bo-sub", name: "Subtract", unit: "Booleans", desc: "Subtracts overlapping shapes from the first/base closed vector.", keywords: ["subtract"] },
            { id: "p11-bo-int", name: "Intersect", unit: "Booleans", desc: "Preserves only the overlapping region common to selected closed contours.", keywords: ["intersect"] },
            { id: "p11-bo-exp", name: "Explode", unit: "Booleans", desc: "Breaks grouped or compound multi-island vectors into separate independent contours.", keywords: ["explode"] },
            { id: "p11-trim", name: "Trim Vectors (Scissors)", unit: "Shift+X", desc: "Click any vector segment to trim it cleanly back to the nearest intersections with neighboring geometry.", keywords: ["trim", "scissors", "shift+x"] },
            { id: "p11-slice", name: "Slice Vectors (Cut by Line)", unit: "Shift+S", desc: "Splits all intersecting vectors cleanly along a drawn straight cutting line.", keywords: ["slice", "shift+s"] },
            { id: "p11-clip-in", name: "Clip: Keep Inside Boundary (Crop)", unit: "Radio Mode", desc: "Discards geometry lying outside the last selected closed clipping frame.", keywords: ["keep inside boundary", "crop"] },
            { id: "p11-clip-out", name: "Clip: Keep Outside Boundary (Punch)", unit: "Radio Mode", desc: "Punches a clean void inside geometry using the last selected closed vector.", keywords: ["keep outside boundary", "punch"] },
            { id: "p11-clip-del", name: "Clip: Delete clipping boundary vector", unit: "Checkbox", desc: "Automatically deletes the boundary frame after clipping completes.", keywords: ["delete clipping boundary"] }
          ]
        }
      ]
    },
    {
      id: "p12-arrays-envelope",
      title: "Block Array, Rotate Copy, Along Curve & Envelope",
      lead: "Every replication spacing field, rotational copy control, curve distribution switch, and distortion preset.",
      meta: { menu: "Vectors → Block/Rotate Copy / Paste Along Curve / Envelope", shortcut: "—", dock: "Tool Settings" },
      sections: [
        {
          id: "p12-arrays",
          title: "Block Array, Rotate Copy & Paste Along Curve Controls",
          keywords: ["rows", "columns", "gap spacing", "offset spacing", "spacing x", "row shift", "column shift", "center x", "total angle", "rotate objects", "align tangentially"],
          params: [
            { id: "p12-rows-cols", name: "Rows (Y) & Columns (X)", unit: "Integer Counts", desc: "Number of Y rows and X columns generated in Block Array mode.", keywords: ["rows", "columns"] },
            { id: "p12-gap-off", name: "Gap Spacing (Clearance) vs. Offset Spacing (Pitch)", unit: "Radio Buttons", desc: "Gap measures clear distance between adjacent bounding boxes; Offset measures center-to-center pitch.", keywords: ["gap spacing", "offset spacing"] },
            { id: "p12-sp-xy", name: "Spacing X & Spacing Y", unit: "mm / in", desc: "Horizontal and vertical array gap or pitch values.", keywords: ["spacing x", "spacing y"] },
            { id: "p12-shifts", name: "Row Shift (X) & Column Shift (Y)", unit: "mm / in", desc: "Creates brick-like staggered rows or columns across each step.", keywords: ["row shift", "column shift"] },
            { id: "p12-rot-cen", name: "Rotate Copy: Center X / Center Y", unit: "mm / in", desc: "Pivot coordinate around which circular duplicates are arrayed.", keywords: ["rotate center x"] },
            { id: "p12-rot-cnt", name: "Rotate Copy: Number of Copies & Total Angle", unit: "Count + °", desc: "Number of copies distributed across 360° or a partial angular sector.", keywords: ["number of copies", "total angle"] },
            { id: "p12-rot-obj", name: "Rotate objects with curve", unit: "Checkbox", desc: "Reorients each copy proportionally with its angular position around the circle.", keywords: ["rotate objects with curve"] },
            { id: "p12-pac-mode", name: "Paste Along Curve: Specify Number vs. Specify Distance", unit: "Radio + Value", desc: "Select subject(s) first and guide curve last; space items by exact count or fixed mm pitch along path.", keywords: ["paste along curve", "item count"] },
            { id: "p12-pac-align", name: "Align objects tangentially to curve", unit: "Checkbox", desc: "Rotates each duplicated object to follow the local guide curve tangent.", keywords: ["tangentially"] }
          ]
        },
        {
          id: "p12-env",
          title: "Envelope Distortion Controls",
          keywords: ["envelope distortion", "arc top", "trapezoid", "hourglass", "intensity"],
          params: [
            { id: "p12-env-preset", name: "Preset", unit: "Arc Top/Bottom | Trapezoid | Hourglass", desc: "Chooses mathematical envelope deformation: Curved Banner, Perspective Taper, or Waist Pinch.", keywords: ["arc top", "trapezoid", "hourglass"] },
            { id: "p12-env-int", name: "Intensity", unit: "Slider / Spin", desc: "Controls magnitude and sign (concave vs. convex bulge) of the non-linear warp.", keywords: ["intensity"] }
          ]
        }
      ]
    },
    {
      id: "p13-nesting-doctor",
      title: "Nesting, Vector Doctor & Measure Tool",
      lead: "Every Nesting algorithm control, Vector Doctor diagnostic & auto-repair button, and Measure readout.",
      meta: { menu: "Vectors → Nest Vectors / Vector Doctor / Measure", shortcut: "—", dock: "Tool Settings" },
      sections: [
        {
          id: "p13-nest",
          title: "Nest Vectors Individual Controls",
          keywords: ["nesting", "sheet width", "sheet height", "container vector", "part clearance", "border margin", "rotation", "rotation step", "mirroring", "nest in holes", "guillotine", "utilization"],
          params: [
            { id: "p13-ns-mode", name: "Sheet Mode: Model/Custom Sheet vs. Within Container Vector", unit: "Radio Buttons", desc: "Packs into rectangular stock sheets (spawning multiple sheets as needed) or inside an irregular closed boundary vector.", keywords: ["container vector", "custom sheet"] },
            { id: "p13-ns-dims", name: "Sheet Width (X) & Sheet Height (Y)", unit: "mm / in", desc: "Physical dimensions of custom nesting sheets.", keywords: ["sheet width", "sheet height"] },
            { id: "p13-ns-clear", name: "Part Clearance", unit: "mm / in", desc: "Minimum tool-path margin maintained between neighboring nested parts (typically ≥ tool diameter).", keywords: ["part clearance"] },
            { id: "p13-ns-margin", name: "Border Margin", unit: "mm / in", desc: "Unusable edge keep-out inset around all 4 sheet borders (protects clamps).", keywords: ["border margin"] },
            { id: "p13-ns-rot", name: "Allow Part Rotation & Rotation Step (°)", unit: "Checkbox + °", desc: "Rotates parts in angular increments to maximize fit (warns when Step < 10° tests 36+ orientations).", keywords: ["allow part rotation", "rotation step"] },
            { id: "p13-ns-mir", name: "Allow Part Mirroring (Flip)", unit: "Checkbox", desc: "Allows testing horizontally mirrored orientations when grain/face symmetry permits.", keywords: ["allow part mirroring"] },
            { id: "p13-ns-holes", name: "Nest in holes (Part-in-Part)", unit: "Checkbox", desc: "Places smaller parts cleanly inside large hollow cutout openings of outer parts.", keywords: ["nest in holes", "part-in-part"] },
            { id: "p13-ns-guil", name: "Guillotine Cuts + Cut Direction (Along X / Along Y)", unit: "Checkbox + Combo", desc: "Aligns cuts into straight edge-to-edge horizontal strips or vertical columns for panel saw breakdown; reports Sheets Used, Placed/Unplaced count & Material Utilization %.", keywords: ["guillotine cuts", "utilization"] }
          ]
        },
        {
          id: "p13-doc-meas",
          title: "Vector Doctor & Measure Tool Controls",
          keywords: ["vector doctor", "all visible layers", "active layer only", "selected vectors", "tolerance", "open", "coincident", "self-intersection", "duplicate", "measure", "distance", "dx", "dy"],
          params: [
            { id: "p13-vd-scope", name: "Scope: All Visible Layers / Active Layer Only / Selected Vectors", unit: "Radio Buttons", desc: "Restricts geometry diagnostics to the whole canvas, current layer, or active selection.", keywords: ["active layer only"] },
            { id: "p13-vd-tol", name: "Tolerance (mm)", unit: "mm", desc: "Gap and coincidence threshold used to flag nearly-closed ends or overlapping duplicate nodes/vectors.", keywords: ["doctor tolerance"] },
            { id: "p13-vd-repairs", name: "Diagnose & Auto-Repair Actions", unit: "Fix Buttons", desc: "Highlights and repairs open contours (close within tolerance), coincident duplicate nodes, self-intersections, and duplicate vectors.", keywords: ["self-intersections", "duplicate vectors"] },
            { id: "p13-ms-read", name: "Measure: Distance, Angle, dX, dY", unit: "Readouts", desc: "Measures exact point-to-point distance, bearing angle, horizontal delta (dX), and vertical delta (dY) with active Object Snap.", keywords: ["measure", "dx", "dy"] }
          ]
        }
      ]
    }
  ]
});
