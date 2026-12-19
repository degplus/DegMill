registerDegMillManualModule("es", {
  id: "mod-6-cam3d",
  num: "06",
  title: "CAM 3D y Producción",
  pages: [
    {
      id: "p27-cam-roughing",
      title: "Desbaste 3D (Niveles Z / Z-Level)",
      lead: "Cada cálculo de rebanada, límite de área, sobremetal de acabado, ángulo raster y pasada de perfil en Desbaste por Niveles Z.",
      meta: { menu: "Toolpaths → New 3D Toolpath → 3D Roughing (Z-Level)...", shortcut: "—", dock: "ToolpathSettingsDock" },
      sections: [
        {
          id: "p27-params",
          title: "Parámetros Individuales de Desbaste 3D",
          keywords: ["whole relief", "relieve completo", "selected vector", "vector seleccionado", "automatic boundary", "limite automatico", "use model limits", "start z", "allowance", "sobremetal", "last z layer", "slices", "offset", "raster", "climb", "conventional", "profile pass"],
          params: [
            { id: "p27-stats", name: "Estadísticas del Relieve (Thickness, ZMax, ZMin)", unit: "Solo lectura", desc: "Muestra el rango Z compuesto del relieve antes de configurar las rebanadas.", keywords: ["zmax", "zmin"] },
            { id: "p27-area", name: "Área de Mecanizado (Machining Area)", unit: "Whole Relief / Selected Vector / Automatic Boundary", desc: "Desbasta todo el bloque, restringe al interior de un vector cerrado o sigue los bordes automáticos elevados del relieve.", keywords: ["whole relief", "automatic boundary", "relieve completo"] },
            { id: "p27-area-off", name: "Desfase del Límite de Área (Area Boundary Offset)", unit: "mm / in", desc: "Expande o contrae horizontalmente los límites del área alrededor de la silueta del relieve.", keywords: ["boundary offset", "desfase de limite"] },
            { id: "p27-limits", name: "Usar Límites del Modelo (Use Model Limits)", unit: "Checkbox", desc: "Fija Start Z y Last Z Layer automáticamente a los extremos mínimo y máximo en Z del relieve compuesto.", keywords: ["use model limits", "limites del modelo"] },
            { id: "p27-startz", name: "Start Z / Superficie (Start Z / Surface)", unit: "mm / in", desc: "Cota superior donde comienza la primera rebanada horizontal de desbaste.", keywords: ["start z"] },
            { id: "p27-allow", name: "Sobremetal (Allowance / Finishing Skin)", unit: "mm / in", desc: "Margen 3D uniforme reservado sobre la superficie del relieve para el acabado posterior con fresa esférica.", keywords: ["roughing allowance", "sobremetal", "skin"] },
            { id: "p27-lastz", name: "Última Capa Z y Lectura de Rebanadas (Last Z Layer & Slices)", unit: "mm + Cantidad/Espesor", desc: "Piso Z más profundo del desbaste; informa exactamente la cantidad y el espesor de las rebanadas horizontales.", keywords: ["last z layer", "number of slices", "rebanadas"] },
            { id: "p27-strat-off", name: "Estrategia: Offset (+ Climb/Conv y Outside/Inside)", unit: "Radio + Opciones", desc: "Limpia cada nivel Z con anillos concéntricos alrededor de islas del relieve, eligiendo Climb/Conventional y Afuera-Adentro o Adentro-Afuera.", keywords: ["offset roughing", "desbaste offset"] },
            { id: "p27-strat-ras", name: "Estrategia: Raster (+ Ángulo y Profile Pass)", unit: "Radio + ° + None/First/Last", desc: "Desbasta cada rebanada Z con pasadas paralelas al Ángulo Raster; opcionalmente ejecuta un Perfil previo (First) o posterior (Last).", keywords: ["raster angle", "profile pass", "first", "last"] },
            { id: "p27-ramps-tool", name: "Rampas, Anulación de Fresa y Safe Z / Home", unit: "Controles", desc: "Admite rampas diagonales de entrada, velocidades/stepdown por trayectoria y alturas de Safe Z / Home.", keywords: ["roughing ramps", "safe z"] }
          ]
        }
      ]
    },
    {
      id: "p28-cam-finishing",
      title: "Acabado 3D (Relieve)",
      lead: "Cada selección de área, desfase/dirección de límite, estrategia Raster/Offset y enlace Stay-Down en Acabado 3D.",
      meta: { menu: "Toolpaths → New 3D Toolpath → 3D Finishing (Relief)...", shortcut: "—", dock: "ToolpathSettingsDock" },
      sections: [
        {
          id: "p28-params",
          title: "Parámetros Individuales de Acabado 3D",
          keywords: ["whole relief", "selected vectors", "automatic boundary", "inside vector", "outside vector", "boundary offset", "inward", "outward", "raster", "offset", "climb", "conventional", "stay-down", "allowance", "stepover", "paso lateral"],
          params: [
            { id: "p28-area", name: "Área (Area)", unit: "Whole Relief / Selected Vectors / Automatic Boundary", desc: "Mecaniza todo el bloque, restringe al interior o exterior de vectores cerrados, o detecta bordes elevados del relieve automáticamente.", keywords: ["whole relief", "selected vectors", "area"] },
            { id: "p28-bnd-off", name: "Desfase y Dirección de Límite (Boundary Offset & Direction)", unit: "mm + Inward (Encoger) / Outward (Expandir)", desc: "Contrae o expande las fronteras de corte (use igual al radio de la fresa para tallar paredes verticales sin escalones).", keywords: ["boundary offset", "inward", "outward"] },
            { id: "p28-strat-ras", name: "Estrategia: Raster (+ Ángulo °)", unit: "Combo + Grados", desc: "Pasadas paralelas de ida y vuelta sobre el relieve en el Ángulo° indicado (alinee con la veta de la madera para un acabado limpio).", keywords: ["raster angle", "3d raster"] },
            { id: "p28-strat-off", name: "Estrategia: Offset (+ Climb/Conv e Inside/Outside)", unit: "Combo + Radios", desc: "Pasadas en espiral concéntricas siguiendo el contorno, ideales para medallones y formas redondeadas.", keywords: ["3d offset"] },
            { id: "p28-staydown", name: "Conexiones Suaves sin Retracción (Use smooth stay-down connections)", unit: "Checkbox", desc: "Une pasadas adyacentes directamente sobre la superficie del relieve sin retracciones bruscas en Z.", keywords: ["stay-down", "sin retraccion"] },
            { id: "p28-allow", name: "Sobremetal y Paso Lateral (Allowance & Stepover)", unit: "mm + % (típicamente 6–12%)", desc: "Sobremetal sobre la superficie más Paso Lateral (Stepover) fino que define altura de cresta y suavidad del relieve.", keywords: ["stepover", "paso lateral", "allowance", "sobremetal"] }
          ]
        }
      ]
    },
    {
      id: "p29-cam-feature-templates",
      title: "Mecanizado de Características, Plantillas y Resumen Cinemático",
      lead: "Cada parámetro de Feature/Taracea, múltiples pasadas Z, Plantillas (.degtpl), Cálculo en Lote y Reporte Cinemático.",
      meta: { menu: "Toolpaths → Feature Machining / Templates / Batch / Summary", shortcut: "—", dock: "ToolpathSettingsDock / ToolpathSummaryDialog" },
      sections: [
        {
          id: "p29-feature",
          title: "Controles Individuales de Feature / Taracea (Inlay)",
          keywords: ["positive feature", "negative feature", "centerline feature", "top edge", "bottom edge", "sharpen top", "sharpen base", "feature allowance", "clear internal islands", "constant allowance", "outer vector", "profile only", "roughing", "overcut distance", "multiple z passes", "drop tool", "project tool", "stay-down"],
          params: [
            { id: "p29-ft-type", name: "Tipo de Característica (Feature Type)", unit: "Positive | Negative | Centerline", desc: "Taracea/macho elevado (Positive), cavidad/hembra rebajada (Negative) o ranura 3D por línea central (Centerline).", keywords: ["positive feature", "negative feature", "centerline", "taracea"] },
            { id: "p29-ft-edge", name: "Vector en Top Edge vs. Bottom Edge + Sharpen Top/Base", unit: "2 Radios + 2 Checks", desc: "Define si el vector marca cresta superior o base, y levanta fresas V en esquinas para biseles agudos nítidos.", keywords: ["top edge", "bottom edge", "sharpen"] },
            { id: "p29-ft-posopts", name: "Feature Allowance, Clear Internal Islands y Regla de Área", unit: "mm + Check + 2 Radios", desc: "Configura margen lateral, vaciado opcional de islas internas y regla de margen constante u Outer vector.", keywords: ["clear internal islands", "feature allowance"] },
            { id: "p29-ft-cutmode", name: "Profile Only vs. Roughing (Offset / Raster + Ángulo)", unit: "Radios + °", desc: "Perfila solo el contorno de la característica o desbasta todo el material excedente alrededor.", keywords: ["profile only", "roughing"] },
            { id: "p29-ft-overcut", name: "Overcut Distance, Wall Allowance y Multiple Z Passes", unit: "mm + Check + Lista Z", desc: "Define holgura de encastre en taraceas, sobremetal en pared y profundidades Z explícitas en múltiples pasadas.", keywords: ["overcut distance", "multiple z passes"] },
            { id: "p29-ft-proj", name: "Drop Tool vs. Project Tool, Dirección, Tolerancia y Stay-Down", unit: "2 Radios + Controles", desc: "Proyecta verticalmente o adapta el trayecto al relieve 3D con enlaces continuos Stay-Down.", keywords: ["drop tool", "project tool"] }
          ]
        },
        {
          id: "p29-tpl-sum",
          title: "Plantillas (.degtpl), Cálculo en Lote y Diálogo de Resumen",
          keywords: ["save template", "load template", "degtpl", "batch calculate", "rapid rate", "scale multiplier", "accel limits", "scope", "save", "print"],
          params: [
            { id: "p29-tpl", name: "Cargar / Guardar Trayectorias como Plantilla (Template)", unit: ".degtpl / .json", desc: "Exporta y recarga recetas completas de trayectorias con sus fresas entre proyectos.", keywords: ["degtpl", "template", "plantilla"] },
            { id: "p29-batch", name: "Cálculo en Lote (Batch Calculate Toolpaths...)", unit: "Menú Toolpaths", desc: "Recalcula en secuencia todas las trayectorias pendientes o desactualizadas del documento activo.", keywords: ["batch calculate", "calculo en lote"] },
            { id: "p29-sum-ctrl", name: "Resumen de Trayectorias: Rapid Rate, Scale Multiplier, Accel Limits y Scope", unit: "Controles de Diálogo", desc: "Calcula longitud, inmersiones y tiempo estimado realista usando aceleración look-ahead por ejes X/Y/Z; exporta .txt o Reporte Imprimible.", keywords: ["scale multiplier", "accel limits", "summary", "resumen"] }
          ]
        }
      ]
    }
  ]
});
