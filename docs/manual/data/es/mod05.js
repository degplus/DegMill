registerDegMillManualModule("es", {
  id: "mod-5-cam2d",
  num: "05",
  title: "Base de Herramientas y CAM 2D",
  pages: [
    {
      id: "p21-tool-database",
      title: "Base de Herramientas y Parámetros de Fresa",
      lead: "Cada familia de fresas (9 geometrías), dimensiones, parámetros de corte/avance y portaherramientas en la Base SQLite.",
      meta: { menu: "Toolpaths → Tool Database...", shortcut: "Ctrl+D", dock: "ToolDatabaseDialog / ToolEditorDialog" },
      sections: [
        {
          id: "p21-types",
          title: "Geometrías de Fresa Soportadas (Los 9 Tipos)",
          keywords: ["end mill", "ball nose", "tapered ball nose", "v-bit", "engraving", "bull nose", "drill", "roundover", "form tool", "fresa plana", "esferica", "conica", "broca"],
          params: [
            { id: "p21-t-endmill", name: "Tipo: Fresa Plana (End Mill)", unit: "Cilíndrica Plana", desc: "Fresa de base plana para Perfilado 2D, Cajeras, Desbaste Z-Level y limpieza plana en Tallado V.", keywords: ["end mill", "fresa plana"] },
            { id: "p21-t-ball", name: "Tipo: Fresa Esférica (Ball Nose)", unit: "Punta Semiesférica (R = D/2)", desc: "Punta redondeada para Acabado 3D suave en relieves y transiciones biseladas continuas.", keywords: ["ball nose", "fresa esferica"] },
            { id: "p21-t-tapered", name: "Tipo: Cónica Esférica (Tapered Ball Nose)", unit: "Diám. Punta + Ángulo + Altura Corte", desc: "Flautas cónicas rígidas con micropunta esférica ideales para relieves 3D profundos de alto detalle en madera.", keywords: ["tapered ball nose", "conica esferica"] },
            { id: "p21-t-vbit", name: "Tipo: Fresa V-Bit (Cónica)", unit: "Diámetro + Ángulo V (Total)", desc: "Punta cónica afilada para Tallado V nítido, chaflanes, rotulación e incrustaciones.", keywords: ["v-bit"] },
            { id: "p21-t-engrave", name: "Tipo: Fresa de Grabado (Engraving)", unit: "Ángulo V + Diám. Punta (d_tip)", desc: "Fresa cónica con punta plana calibrada para micrograbado fino en latón, aluminio, acrílico y PCB.", keywords: ["engraving", "tip diameter", "grabado"] },
            { id: "p21-t-bull", name: "Tipo: Tórica / Radio de Esquina (Bull Nose)", unit: "Diámetro + Radio de Esquina", desc: "Centro plano con transición redondeada para fondos limpios de cajera y semi-acabado 3D.", keywords: ["bull nose", "corner radius"] },
            { id: "p21-t-drill", name: "Tipo: Broca (Drill)", unit: "Diámetro + Ángulo de Punta", desc: "Broca helicoidal dedicada para ciclos de taladrado axial simple y por pasos (Peck Drilling).", keywords: ["drill", "broca"] },
            { id: "p21-t-roundover", name: "Tipo: Redondeadora de Bordes (Roundover)", unit: "Diám. Punta + Radio + Altura Corte", desc: "Fresa de cuarto de círculo cóncavo para perfilado 2D Roundover en cantos.", keywords: ["roundover", "redondeadora"] },
            { id: "p21-t-form", name: "Tipo: Fresa de Forma (Form Tool)", unit: "Create Custom Form Tool...", desc: "Revoluciona un perfil abierto derecho seleccionado en el lienzo para crear fresas moldureras personalizadas.", keywords: ["form tool", "fresa de forma"] }
          ]
        },
        {
          id: "p21-fields",
          title: "Parámetros Individuales de Geometría, Corte y Portaherramientas",
          keywords: ["description", "tool no", "group", "material", "diameter", "stepdown", "paso vertical", "stepover", "paso lateral", "spindle speed", "feed rate", "plunge rate", "holder", "flute length", "stickout"],
          params: [
            { id: "p21-f-desc", name: "Descripción, Nº de Herramienta (T), Grupo y Material", unit: "Texto / Ent / Carbide-HSS-PCD-Ceramic", desc: "Nombre descriptivo, ranura ATC T[T], carpeta de categoría y sustrato de la fresa.", keywords: ["tool no", "carbide"] },
            { id: "p21-f-diam", name: "Diámetro (D / Diameter)", unit: "mm / in", desc: "Diámetro total exterior de corte usado para calcular todos los desfases radiales.", keywords: ["diameter", "diametro"] },
            { id: "p21-f-geom", name: "Ángulo V (Total) / Radio de Esquina / Diám. Punta / Altura de Corte", unit: "° / mm", desc: "Dimensiones geométricas propias de cada tipo verificadas en vivo en el Diagrama de Fresa.", keywords: ["v-angle", "cut height"] },
            { id: "p21-f-stepdown", name: "Paso Vertical (Stepdown)", unit: "mm / in", desc: "Profundidad vertical máxima removida por pasada en Z hasta alcanzar Finish Depth.", keywords: ["stepdown", "paso vertical"] },
            { id: "p21-f-stepover", name: "Paso Lateral (Stepover)", unit: "mm y % del Diámetro", desc: "Distancia lateral entre pasadas paralelas adyacentes. Valores bajos (8–15%) dan acabado 3D liso; altos (35–50%) aceleran cajeras y desbaste.", keywords: ["stepover", "paso lateral"] },
            { id: "p21-f-rpm", name: "Velocidad de Husillo (Spindle Speed)", unit: "RPM", desc: "Velocidad de rotación objetivo emitida como S[S] en el código G.", keywords: ["spindle speed", "rpm"] },
            { id: "p21-f-feed", name: "Velocidad de Avance (Feed Rate)", unit: "mm/min (o in/min)", desc: "Avance horizontal XY durante el corte activo (G1/G2/G3).", keywords: ["feed rate", "avance"] },
            { id: "p21-f-plunge", name: "Velocidad de Inmersión (Plunge Rate)", unit: "mm/min (o in/min)", desc: "Velocidad vertical de bajada en Z al entrar en el material.", keywords: ["plunge rate", "inmersion"] },
            { id: "p21-f-holder", name: "Portaherramientas, Diám. Pinza, Longitud de Filo y Saliente (Stickout)", unit: "ER20 / Trim / Custom (mm)", desc: "Metadatos del conjunto portaherramientas (0 = Auto) almacenados con portabilidad JSON en el catálogo.", keywords: ["holder standard", "flute length", "stickout"] }
          ]
        }
      ]
    },
    {
      id: "p22-cam-profile",
      title: "Perfilado 2D (2D Profile Toolpath — Cada Control)",
      lead: "Referencia exhaustiva 1 a 1 de cada campo dentro de ToolpathSettingsDock al crear una trayectoria de Perfilado 2D.",
      meta: { menu: "Toolpaths → New 2D Toolpath → 2D Profile Toolpath...", shortcut: "—", dock: "ToolpathSettingsDock" },
      sections: [
        {
          id: "p22-side-allow",
          title: "Lado de Perfil, Sobremetal y Pasada Final (Final Pass)",
          keywords: ["outside", "inside", "along", "allowance", "sobremetal", "sharp corners", "final pass thickness", "final pass allowance", "last pass", "final pass feed rate"],
          params: [
            { id: "p22-side-out", name: "Perfil: Exterior / Derecha (Outside / Right)", unit: "Opción de Combo", desc: "Compensa el radio de la fresa por fuera de contornos cerrados (o a la derecha en vectores abiertos).", keywords: ["outside", "cut side", "exterior"] },
            { id: "p22-side-in", name: "Perfil: Interior / Izquierda (Inside / Left)", unit: "Opción de Combo", desc: "Compensa el radio por dentro de agujeros/ventanas cerradas (o a la izquierda en vectores abiertos).", keywords: ["inside", "interior"] },
            { id: "p22-side-along", name: "Perfil: Sobre el Vector (Along)", unit: "Opción de Combo", desc: "Guía el centro de la fresa exactamente sobre el trazo con compensación radial cero (ranurado/marcado).", keywords: ["along"] },
            { id: "p22-allowance", name: "Sobremetal (Allowance)", unit: "±mm / in", desc: "Desplaza el corte radialmente: valores positivos dejan material para acabado; negativos agrandan encastres.", keywords: ["allowance", "sobremetal"] },
            { id: "p22-sharp", name: "Esquinas Agudas (Sharp Corners)", unit: "Checkbox", desc: "Pivota en bucle para mantener aristas externas nítidas en vez de redondear el trayecto alrededor del vértice.", keywords: ["sharp corners", "esquinas agudas"] },
            { id: "p22-fp-thick", name: "Espesor de Pasada Final (Final Pass Thickness)", unit: "Checkbox + mm", desc: "Divide el último paso Z para que la pasada de fondo corte solo una lámina delgada sin rebabas.", keywords: ["final pass thickness", "last pass"] },
            { id: "p22-fp-allow", name: "Sobremetal de Pasada Final (Final Pass Allowance)", unit: "Checkbox + mm", desc: "Reserva material en la pared durante todas las bajadas previas y lo recorta en una pasada de acabado a profundidad total.", keywords: ["final pass allowance", "last pass", "spring pass"] },
            { id: "p22-fp-feed", name: "Avance de Pasada Final (Final Pass Feed Rate)", unit: "Checkbox + mm/min", desc: "Reemplaza el avance XY exclusivamente durante la pasada fina Final Pass.", keywords: ["final pass feed rate", "last pass"] }
          ]
        },
        {
          id: "p22-depths-dir",
          title: "Profundidades de Corte, Dirección y Tolerancia",
          keywords: ["start depth", "finish depth", "plunge clearance", "tolerance", "climb", "conventional"],
          params: [
            { id: "p22-d-start", name: "Profundidad Inicial (Start Depth)", unit: "mm / in", desc: "Cota Z por debajo de la superficie Cero donde comienza el corte (use >0 al iniciar dentro de una cajera previa).", keywords: ["start depth"] },
            { id: "p22-d-finish", name: "Profundidad Final (Finish Depth)", unit: "mm / in", desc: "Profundidad total medida desde Z=0 (iguale al espesor del material para corte pasante).", keywords: ["finish depth"] },
            { id: "p22-d-plunge-clr", name: "Altura de Seguridad de Inmersión (Plunge Clearance)", unit: "mm / in", desc: "Altura sobre Start Depth donde el descenso rápido (G0) cambia de forma segura a Plunge Rate (G1).", keywords: ["plunge clearance"] },
            { id: "p22-d-tol", name: "Tolerancia (Tolerance)", unit: "mm / in", desc: "Tolerancia de discretización geométrica en curvas Bézier y arcos durante el cálculo de compensación.", keywords: ["tolerance"] },
            { id: "p22-dir-climb", name: "Dirección: Climb (Concordancia) vs. Conventional (Oposición)", unit: "ComboBox", desc: "Climb alinea filo y avance (borde más limpio en maderas/plásticos); Conventional empuja contra la rotación (útil con holgura mecánica).", keywords: ["climb", "conventional"] }
          ]
        },
        {
          id: "p22-leads-ramps",
          title: "Entradas/Salidas (Leads) y Rampas (Ramping Moves)",
          keywords: ["lead in", "lead out", "no lead out", "distance", "overcut", "entry angle", "exit angle", "circular arc", "radius", "ramp from surface", "automatic placement", "spiral", "zig-zag", "smooth", "max ramp angle", "max ramp length", "min ramp length", "zig start height", "ramp feed rate"],
          params: [
            { id: "p22-ld-enable", name: "Añadir Entradas / Salidas (Add Lead In / Out Moves)", unit: "Checkbox", desc: "Inicia la inmersión fuera de la pared final y entra suavemente al perfil evitando marcas verticales de fresa.", keywords: ["lead in", "lead out"] },
            { id: "p22-ld-noleadout", name: "Sin Salida (No Lead Out)", unit: "Checkbox", desc: "Aplica solo entrada Lead-In y retrae directamente al terminar el bucle (útil en ranuras estrechas).", keywords: ["no lead out"] },
            { id: "p22-ld-dist", name: "Distancia de Entrada (Lead Distance D)", unit: "mm / in", desc: "Longitud total de aproximación desde el exterior hasta tocar el contorno final.", keywords: ["distance d"] },
            { id: "p22-ld-over", name: "Sobrecorte (Overcut O)", unit: "mm / in", desc: "Superpone el corte más allá del nodo inicial a profundidad total antes de salir, eliminando costuras.", keywords: ["overcut o"] },
            { id: "p22-ld-linear", name: "Entrada Lineal (Entry/Exit Angle) + Ramp from Surface", unit: "Radio + ° + Check", desc: "Entra siguiendo un vector recto en ángulo; opcionalmente rampa en Z continuamente desde la superficie.", keywords: ["entry angle", "exit angle", "ramp from surface"] },
            { id: "p22-ld-circ", name: "Entrada en Arco Circular (Radius R) y Automatic Placement", unit: "Radio + mm + Check", desc: "Entra tangencialmente con arco de radio R; Automatic Placement elige puntos medios óptimos.", keywords: ["circular arc", "automatic placement"] },
            { id: "p22-rp-enable", name: "Añadir Rampas (Spiral / Zig-Zag / Smooth)", unit: "Checkbox + 3 Radios", desc: "Entra diagonalmente sin picada vertical: Spiral envuelve continuamente el perímetro; Zig-Zag oscila ida y vuelta; Smooth suaviza tramos inclinados.", keywords: ["spiral", "zig-zag", "smooth ramp"] },
            { id: "p22-rp-angle", name: "Ángulo Máximo de Rampa (Max Ramp Angle A)", unit: "Grados (°)", desc: "Pendiente máxima de descenso relativa al plano XY (use 2–10° en madera dura, 1–3° en aluminio).", keywords: ["max ramp angle"] },
            { id: "p22-rp-len", name: "Longitudes Máxima y Mínima de Rampa (L y Lmin)", unit: "mm / in", desc: "Limita el recorrido horizontal mínimo y máximo usado por cada tramo de rampa.", keywords: ["max ramp length", "min ramp length"] },
            { id: "p22-rp-zigs", name: "Altura Inicial Zig-Zag (Zig Start Height S)", unit: "mm / in", desc: "Margen de seguridad sobre el tope de la pasada actual donde comienza el zigzag descendente.", keywords: ["zig start height"] },
            { id: "p22-rp-feed", name: "Velocidad de Rampa (Ramp Feed Rate)", unit: "mm/min", desc: "Avance lineal dedicado exclusivamente durante la bajada diagonal en rampa.", keywords: ["ramp feed rate"] }
          ]
        },
        {
          id: "p22-tabs-seq",
          title: "Puentes de Sujeción (Holding Tabs), Secuencia y Anulaciones",
          keywords: ["holding tabs", "auto add bridges", "update bridges", "constant number", "adaptive spacing", "3d bridges", "2d bridges", "cut sequence", "optimise", "text order", "spiral out", "manual", "lock start points", "safe z", "home"],
          params: [
            { id: "p22-tb-enable", name: "Añadir Puentes / Tabs (Auto Add / Update / Edit Manual)", unit: "Checkbox + Controles", desc: "Crea y gestiona puentes de sujeción directamente en Perfilado (Cantidad constante, Espaciado adaptativo/constante, Longitud, Espesor, Rampa 3D vs. Plana 2D, Tab en Start Point).", keywords: ["holding tabs", "auto add bridges"] },
            { id: "p22-sq-auto", name: "Secuencia de Corte: Automática vs. Manual", unit: "8 Modos / Orden Selección", desc: "Automática ordena por Optimise (menor viaje), Text Order, Izquierda-Derecha, Derecha-Izquierda, Abajo-Arriba, Arriba-Abajo, Spiral Out o Spiral In; Manual sigue el orden de selección.", keywords: ["cut sequence", "optimise", "spiral out"] },
            { id: "p22-sq-lock", name: "No alterar puntos iniciales (Do not change start points of contours)", unit: "Checkbox", desc: "Bloquea los Puntos Iniciales verdes fijados en Edición de Nodos sin reoptimizar vértices de entrada.", keywords: ["lock start points"] },
            { id: "p22-tp-tool", name: "Anulación Local de Fresa, Stepover, Stepdown, Avances, RPM y Nº T", unit: "Cuadro Tool", desc: "Permite ajustar parámetros de corte solo para esta trayectoria sin alterar la base SQLite.", keywords: ["stepover", "stepdown", "tool number"] },
            { id: "p22-tp-safez", name: "Safe Z y Home X / Y / Z", unit: "mm / in", desc: "Cotas de retracción segura y estacionamiento verificadas por ToolpathSanityChecker antes de exportar.", keywords: ["safe z", "home z"] }
          ]
        }
      ]
    },
    {
      id: "p23-cam-pocket",
      title: "Cajera 2D (2D Pocket / Vaciado)",
      lead: "Cada estrategia, punto de inicio, ángulo raster, pasada de limpieza en islas, stay-down, sobremetal y rampa en Cajera 2D.",
      meta: { menu: "Toolpaths → New 2D Toolpath → 2D Pocket (Clearing)...", shortcut: "—", dock: "ToolpathSettingsDock" },
      sections: [
        {
          id: "p23-params",
          title: "Parámetros Individuales de Cajera 2D",
          keywords: ["pocket", "cajera", "offset", "raster", "cutting direction", "start point", "inside", "outside", "raster angle", "profile cleanup pass", "stay-down", "allowance", "tolerance"],
          params: [
            { id: "p23-strat-off", name: "Estrategia: Offset", unit: "Opción de Combo", desc: "Vacía la cavidad con anillos concéntricos bordeando paredes exteriores e islas internas (Corner Loops conserva esquinas limpias).", keywords: ["offset pocket"] },
            { id: "p23-strat-ras", name: "Estrategia: Raster", unit: "Opción de Combo", desc: "Limpia la cavidad mediante pasadas paralelas rápidas de ida y vuelta según Raster Angle.", keywords: ["raster pocket"] },
            { id: "p23-dir", name: "Dirección de Corte (Cutting Direction)", unit: "Climb / Conventional", desc: "Define el sentido de corte alrededor de la cajera e islas internas.", keywords: ["cutting direction"] },
            { id: "p23-start", name: "Punto de Inicio (Estrategia Offset)", unit: "Inside (Centro hacia Fuera) / Outside (Borde hacia Centro)", desc: "Elige si las espirales concéntricas parten del centro o avanzan desde el perímetro hacia adentro.", keywords: ["start point", "center out"] },
            { id: "p23-angle", name: "Ángulo Raster (Raster Angle)", unit: "Grados (°)", desc: "Orienta las pasadas paralelas Raster (alinee con la veta de la madera en 0°/90° para reducir astillado).", keywords: ["raster angle"] },
            { id: "p23-cleanup", name: "Pasada de Limpieza de Perfil (+ Avance Separado)", unit: "Checkbox + mm/min", desc: "Ejecuta una pasada continua por paredes e islas tras el Raster para borrar marcas festoneadas de giro.", keywords: ["profile cleanup pass"] },
            { id: "p23-staydown", name: "Mantener Fresa Abajo (Keep Tool Down / Stay-Down)", unit: "Checkbox", desc: "Conecta subregiones internas sin subir a Safe Z cuando ninguna isla obstruye el enlace.", keywords: ["keep tool down", "stay-down"] },
            { id: "p23-allow", name: "Sobremetal y Tolerancia (Allowance & Tolerance)", unit: "±mm / mm", desc: "Un sobremetal positivo deja material en pared/islas para una pasada final nítida; Tolerancia regula la precisión de arcos.", keywords: ["pocket allowance", "tolerance"] },
            { id: "p23-depths-ramp", name: "Start/Finish Depth, Plunge Clearance, Rampas, Fresa y Safe Z", unit: "mm / Controles de Fresa", desc: "Configura profundidad en múltiples niveles Z, rampas diagonales de entrada, velocidades y Safe Z/Home.", keywords: ["pocket depth", "ramps"] }
          ]
        }
      ]
    },
    {
      id: "p24-cam-vcarve",
      title: "Tallado en V (V-Bit Carving)",
      lead: "Cada parámetro de V-Bit Carving incluyendo Start Depth, Límite de Profundidad Máxima, Fresa de Desbaste y Medidor de Ancho.",
      meta: { menu: "Toolpaths → New 2D Toolpath → V-Bit Carving...", shortcut: "—", dock: "ToolpathSettingsDock" },
      sections: [
        {
          id: "p24-params",
          title: "Parámetros Individuales de Tallado V",
          keywords: ["v-bit", "start depth", "limit maximum cutting depth", "maximum vector width", "maximum cut depth", "tolerance", "clearance tool"],
          params: [
            { id: "p24-start", name: "Profundidad Inicial (Start Depth)", unit: "mm / in", desc: "Cota vertical bajo la superficie donde comienza el tallado V (ej. grabando sobre el fondo de una cajera previa).", keywords: ["start depth"] },
            { id: "p24-limit", name: "Limitar profundidad máxima de corte (Limit maximum cutting depth)", unit: "Checkbox + Max Z + Clearance Tool", desc: "Fija un fondo plano máximo en zonas anchas evitando que el cono atraviese el tablero (admite fresa plana de vaciado previo).", keywords: ["limit maximum cutting depth", "flat depth"] },
            { id: "p24-maxw", name: "Ancho Máximo de Vector (Inspector)", unit: "mm solo lectura + Refresh", desc: "Mide y muestra la separación cerrada más ancha entre trazos dentro de la selección actual.", keywords: ["maximum vector width"] },
            { id: "p24-maxd", name: "Profundidad Máxima de Corte (Inspector)", unit: "mm solo lectura", desc: "Calcula la inmersión teórica del vértice Z en el tramo más ancho según el ángulo de la fresa V elegida.", keywords: ["maximum cut depth"] },
            { id: "p24-tol-tool", name: "Tolerancia, Stepdown, Avances, RPM y Safe Z", unit: "mm / mm/min", desc: "Regula la precisión del eje medial Voronoi, múltiples bajadas en tallados profundos, velocidades y Safe Z.", keywords: ["v-carve tolerance", "corner lift"] }
          ]
        }
      ]
    },
    {
      id: "p25-cam-drilling",
      title: "Taladrado 2D (2D Drilling Toolpath)",
      lead: "Cada modo de detección de centros, ciclo de taladrado por pasos (Peck) y opción de ordenamiento.",
      meta: { menu: "Toolpaths → New 2D Toolpath → 2D Drilling Toolpath...", shortcut: "—", dock: "ToolpathSettingsDock" },
      sections: [
        {
          id: "p25-params",
          title: "Parámetros Individuales de Taladrado 2D",
          keywords: ["drill centre", "circular vectors", "all selected vectors", "all selected nodes", "toolpath plunges", "use peck drilling", "retract", "cut sequence"],
          params: [
            { id: "p25-mode-circ", name: "Taladrar Centro de: Vectores circulares seleccionados", unit: "Botón Radio", desc: "Detecta únicamente centros reales de vectores circulares ignorando rectángulos o líneas sueltas.", keywords: ["selected circular vectors"] },
            { id: "p25-mode-allv", name: "Taladrar Centro de: Todos los vectores seleccionados", unit: "Botón Radio", desc: "Perfora un agujero en el centro de la caja delimitadora de cada vector seleccionado.", keywords: ["all selected vectors"] },
            { id: "p25-mode-nodes", name: "Taladrar Centro de: Todos los nodos seleccionados", unit: "Botón Radio", desc: "Perfora un agujero exactamente en cada vértice de las polilíneas o figuras seleccionadas.", keywords: ["all selected nodes"] },
            { id: "p25-mode-tp", name: "Taladrar Centro de: Inmersiones de Trayectoria (Toolpath plunges)", unit: "Botón Radio", desc: "Perfora agujeros piloto en las coordenadas XY de bajada de una trayectoria existente.", keywords: ["toolpath plunges"] },
            { id: "p25-peck", name: "Taladrado por Pasos (Use Peck Drilling + Paso / Retracción)", unit: "Checkbox + mm", desc: "Retrae la broca entre bajadas incrementales Stepdown para evacuar virutas y evitar quemaduras.", keywords: ["use peck drilling", "retract"] },
            { id: "p25-depths-seq", name: "Start Depth, Finish Depth, Plunge Rate, RPM, Cut Sequence y Safe Z", unit: "mm / Secuencia", desc: "Define profundidad total de taladro, velocidad axial de bajada y optimización de recorrido.", keywords: ["finish depth", "cut sequence"] }
          ]
        }
      ]
    },
    {
      id: "p26-cam-roundover-halftone",
      title: "Redondeo de Bordes 2D (Roundover) y Semitono CNC (Halftone)",
      lead: "Cada control de redondeo de aristas y parámetro de matriz tonal Halftone documentado individualmente.",
      meta: { menu: "Toolpaths → 2D Roundover / Bitmap → CNC Halftone", shortcut: "—", dock: "ToolpathSettingsDock / ToolSettingsDock" },
      sections: [
        {
          id: "p26-roundover",
          title: "Parámetros Individuales de Redondeo 2D (Roundover)",
          keywords: ["roundover", "vector side", "auto depth", "top fillet", "radial allowance", "lead arc radius", "overcut overlap", "sharp external corners"],
          params: [
            { id: "p26-ro-side", name: "Lado del Vector (Vector Side)", unit: "Outside / Inside", desc: "Ejecuta el perfil Roundover por fuera del contorno de tabla o por dentro de ventanas interiores.", keywords: ["vector side"] },
            { id: "p26-ro-auto", name: "Profundidad Automática desde Geometría (Auto Depth)", unit: "Checkbox", desc: "Calcula Finish Depth automáticamente según la Altura de Corte (H) y Radio de la fresa Roundover.", keywords: ["auto depth"] },
            { id: "p26-ro-fil", name: "Escalón Superior (Top Fillet / Step)", unit: "mm / in", desc: "Añade un rebaje o filete decorativo superior ligeramente por encima del hombro del cuarto de círculo.", keywords: ["top fillet"] },
            { id: "p26-ro-allow", name: "Margen Radial (Radial Allowance)", unit: "mm / in", desc: "Separación horizontal respecto a la pared del vector evitando que la punta plana marque la cara vertical.", keywords: ["radial allowance"] },
            { id: "p26-ro-lead", name: "Radio de Arco de Entrada y Solape (Lead Arc Radius & Overcut Overlap)", unit: "mm / in", desc: "Radio tangencial suave de entrada/salida y distancia de solape en el cierre del contorno.", keywords: ["lead arc radius", "overcut overlap"] },
            { id: "p26-ro-sharp", name: "Esquinas Externas Agudas (Sharp External Corners)", unit: "Checkbox", desc: "Conserva ingletes vivos en las esquinas exteriores en lugar de rodearlas con radio.", keywords: ["sharp external corners"] }
          ]
        },
        {
          id: "p26-halftone",
          title: "Parámetros Individuales de Semitono CNC (Halftone)",
          keywords: ["halftone", "semitono", "grid dots", "staggered dots", "linear grooves", "sine wave", "pitch", "sample step", "wave period", "min size", "max size", "skip below", "gamma", "invert tone", "area-weighted", "pre-smooth", "bidirectional", "lift z", "modulate z", "stepdown"],
          params: [
            { id: "p26-ht-src", name: "Origen y Recorte por Contorno (Source & Clip Boundary + Margin)", unit: "Active / Merged + mm", desc: "Lee la luminancia en la capa activa o fusión oscura, recortando opcionalmente al interior de vectores + Margen.", keywords: ["boundary margin"] },
            { id: "p26-ht-pat", name: "Topología de Patrón (4 Modos)", unit: "Grid Dots | Staggered Dots | Linear Grooves | Sine Wave", desc: "Grid y Staggered punzonan puntos cónicos V-bit; Linear y Sine Wave tallan surcos continuos de ancho variable.", keywords: ["grid dots", "staggered dots", "linear grooves", "sine wave"] },
            { id: "p26-ht-geom", name: "Ángulo, Paso/Espaciado, Paso de Muestreo y Periodo de Onda", unit: "±180° / mm", desc: "Define rotación de líneas/puntos, separación entre filas, densidad de muestreo y longitud de onda senoidal.", keywords: ["pitch", "sample step", "wave period"] },
            { id: "p26-ht-sizes", name: "Tamaño Mínimo, Máximo, Omitir Menores (Skip Below) y Gamma", unit: "mm / 0.20–3.00", desc: "Fija anchos mínimo/máximo de punto o surco, omite blancos por debajo del umbral y ajusta contraste Gamma.", keywords: ["min size", "max size", "skip below", "gamma"] },
            { id: "p26-ht-tone", name: "Invert Tone, Area-Weighted Dots y Pre-Smooth", unit: "3 Checkboxes", desc: "Invierte claro/oscuro (trazo blanco sobre pintura oscura), pondera áreas geométricas y suaviza ruido fotográfico.", keywords: ["invert tone", "area-weighted", "pre-smooth"] },
            { id: "p26-ht-motion", name: "Bidirectional Zig-Zag, Lift Z on White, Modulate Z y Respect Stepdown", unit: "4 Checkboxes", desc: "Alterna sentido ida/vuelta, eleva Z sobre blancos, modula profundidad senoidal y respeta límites de Stepdown.", keywords: ["bidirectional", "lift z on white", "modulate z"] }
          ]
        }
      ]
    }
  ]
});
