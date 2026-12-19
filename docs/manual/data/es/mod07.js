registerDegMillManualModule("es", {
  id: "mod-7-simpost",
  num: "07",
  title: "Simulación, Posprocesador y Referencia",
  pages: [
    {
      id: "p30-simulation",
      title: "Simulación Sólida 3D (Dexel)",
      lead: "Cada alcance de simulación, nivel de resolución Dexel, control de reproducción, eliminación de desperdicios y extracción de relieve.",
      meta: { menu: "Toolpaths → Simulation → ...", shortcut: "Alt+1 .. Alt+6", dock: "SimulationDialog & SimulationControlWidget" },
      sections: [
        {
          id: "p30-params",
          title: "Controles Individuales del Diálogo de Simulación y Viewport",
          keywords: ["whole model", "inside selected vector", "top of block", "bottom of block", "fast", "standard", "high detail", "custom", "alt+1", "alt+2", "alt+3", "alt+4", "alt+5", "alt+6", "delete waste", "create relief from simulation"],
          params: [
            { id: "p30-scope", name: "Alcance del Bloque: Whole Model vs. Inside Selected Vector", unit: "2 Botones Radio", desc: "Asigna la malla Dexel a todo el material o estrictamente dentro de un vector cerrado seleccionado.", keywords: ["whole model", "inside selected vector"] },
            { id: "p30-zbounds", name: "Altura Superior e Inferior del Bloque (Top / Bottom of block height)", unit: "mm / in", desc: "Define los límites verticales Z del bloque Dexel coincidiendo con Material Setup.", keywords: ["top of block", "bottom of block"] },
            { id: "p30-res-fast", name: "Resolución: Fast (~0.250 mm)", unit: "Botón Radio", desc: "Paso de voxel rápido y grueso para verificación veloz de trayectorias.", keywords: ["fast voxel"] },
            { id: "p30-res-std", name: "Resolución: Standard (~0.124 mm)", unit: "Botón Radio", desc: "Resolución equilibrada para perfiles, cajeras y letreros en carpintería CNC.", keywords: ["standard voxel"] },
            { id: "p30-res-high", name: "Resolución: High Detail (~0.062 mm) & Custom", unit: "2 Radios", desc: "Malla ultrafina que revela remates delicados de tallado V y pasadas 3D de detalle (Custom permite paso manual).", keywords: ["high detail", "custom"] },
            { id: "p30-sim-anim", name: "Simular Trayectoria Animada (Simulate Toolpath Animated)", unit: "Alt+1", desc: "Reproducción interactiva con Pausa/Play, Paso a Paso, línea de tiempo y control deslizante de velocidad.", keywords: ["alt+1", "animated"] },
            { id: "p30-sim-fast", name: "Simular Trayectoria Rápida (Simulate Toolpath Fast)", unit: "Alt+2", desc: "Calcula de inmediato en hilos secundarios el estado sólido final mecanizado.", keywords: ["alt+2"] },
            { id: "p30-sim-all", name: "Simulate All Toolpaths / Select Toolpaths...", unit: "Alt+3 / Menú", desc: "Ejecuta todas las trayectorias activas en orden o permite elegir trayectorias puntuales para simular.", keywords: ["alt+3", "simulate all"] },
            { id: "p30-sim-rst", name: "Reset Simulation / Delete Simulation", unit: "Alt+4 / Alt+5", desc: "Restaura el bloque en bruto sin cortar (Alt+4) o libera por completo la memoria Dexel (Alt+5).", keywords: ["alt+4", "alt+5"] },
            { id: "p30-waste", name: "Eliminar Material Sobrante (Delete Waste Material)", unit: "Alt+6", desc: "Herramienta interactiva: haga clic en recortes o marcos desprendidos tras cortes pasantes en 3D para retirarlos visualmente.", keywords: ["delete waste", "alt+6"] },
            { id: "p30-create-rel", name: "Crear Relieve desde Simulación (Create Relief from Simulation)", unit: "Toolpaths → Simulation", desc: "Convierte el resultado Dexel simulado actual en una capa de relieve 3D editable.", keywords: ["create relief from simulation"] }
          ]
        }
      ]
    },
    {
      id: "p31-postp-safety",
      title: "Guardar Trayectorias, Posprocesadores (.degpost) y Seguridad CNC",
      lead: "Cada opción de exportación, interruptores de máquina M7/M8/G4/M0/G64, los 12 posprocesadores .degpost integrados, marcadores JSON y chequeo de seguridad.",
      meta: { menu: "Toolpaths → Save Toolpaths (G-Code)...", shortcut: "Ctrl+T", dock: "SaveToolpathsDialog" },
      sections: [
        {
          id: "p31-save-opts",
          title: "Controles Individuales de Guardar Trayectorias (Ctrl+T)",
          keywords: ["separate files", "append details", "home move", "spool directory", "m7", "m8", "g4", "m0", "g64", "machine file format", "safety check"],
          params: [
            { id: "p31-lists", name: "Cola de Trayectorias ↔ Trayectorias a Guardar", unit: "Lista Dual", desc: "Mueve trayectorias activas a la cola de exportación y reordena la secuencia ATC multi-herramienta.", keywords: ["toolpaths to save"] },
            { id: "p31-sep", name: "Guardar trayectorias en archivos separados (Save toolpaths to separate files)", unit: "Checkbox", desc: "Genera un archivo por trayectoria (recomendado en routers sin ATC) en vez de un único programa combinado.", keywords: ["separate files", "archivos separados"] },
            { id: "p31-app", name: "Anexar detalles de trayectoria al nombre (Append toolpath details to file name)", unit: "Checkbox", desc: "Agrega diámetro de fresa, estrategia y profundidad al nombre del archivo exportado.", keywords: ["append details"] },
            { id: "p31-home", name: "Añadir retorno a Home al final (Add home move at end of file)", unit: "Checkbox", desc: "Emite movimiento rápido a la posición Home X/Y/Z antes de finalizar el programa (M30/M2).", keywords: ["home move"] },
            { id: "p31-m7", name: "Activar Aire / Neblina (Enable Air / Mist M7)", unit: "Checkbox", desc: "Emite comando M7 tras el arranque del husillo y M9 al detenerlo.", keywords: ["m7", "mist"] },
            { id: "p31-m8", name: "Activar Refrigerante Líquido (Enable Flood Coolant M8)", unit: "Checkbox", desc: "Emite comando M8 tras el arranque del husillo y M9 al detenerlo.", keywords: ["m8", "flood coolant"] },
            { id: "p31-g4", name: "Espera de Arranque de Husillo (Spindle Start Dwell G4)", unit: "Checkbox + Segundos", desc: "Inserta una pausa G4 en segundos para que husillos de alta inercia alcancen RPM plenas antes de cortar.", keywords: ["g4", "spindle dwell"] },
            { id: "p31-m0", name: "Pausa en Cambio de Herramienta (Pause on Tool Change M0)", unit: "Checkbox", desc: "Inserta parada M0 de operador en líneas de cambio de fresa para cambio manual de pinza.", keywords: ["m0", "tool change pause"] },
            { id: "p31-g64", name: "Velocidad Constante (Constant Velocity G64)", unit: "Checkbox", desc: "Emite el modo de suavizado G64 para movimiento continuo fluido en relieves 3D bajo LinuxCNC/Mach3.", keywords: ["g64", "constant velocity"] },
            { id: "p31-fmt", name: "Formato de máquina (.degpost) y Carpeta de Salida", unit: "Dropdown + Dir", desc: "Selecciona el posprocesador destino de la máquina CNC y el directorio de exportación.", keywords: ["machine file format", "spool directory"] }
          ]
        },
        {
          id: "p31-degpost",
          title: "Los 12 Posprocesadores .degpost Integrados y Marcadores JSON",
          keywords: ["degpost", "grbl", "mach3", "linuxcnc", "syntec", "tap", "ngc", "nc", "gcode", "program_name", "material_x", "safe_z", "home_z", "max_depth"],
          body: `
            <div class="table-wrap"><table class="manual-table">
              <thead><tr><th>Archivo Preset (<code>postp/</code>)</th><th>Extensión</th><th>Unidad</th><th>Arcos (G2/G3)</th><th>Cambio ATC</th></tr></thead>
              <tbody>
                <tr><td><code>GCode_Arcs_mm.degpost</code></td><td><code>.tap</code></td><td>mm</td><td>Sí</td><td>No</td></tr>
                <tr><td><code>GCode_NoArcs_mm.degpost</code></td><td><code>.tap</code></td><td>mm</td><td>Solo Lineal</td><td>No</td></tr>
                <tr><td><code>GRBL_Arcs_mm.degpost</code></td><td><code>.gcode</code></td><td>mm</td><td>Sí</td><td>No</td></tr>
                <tr><td><code>GRBL_NoArcs_mm.degpost</code></td><td><code>.gcode</code></td><td>mm</td><td>Solo Lineal</td><td>No</td></tr>
                <tr><td><code>LinuxCNC_Arcs_mm.degpost</code></td><td><code>.ngc</code></td><td>mm</td><td>Sí</td><td>Sí</td></tr>
                <tr><td><code>LinuxCNC_NoArcs_mm.degpost</code></td><td><code>.ngc</code></td><td>mm</td><td>Solo Lineal</td><td>Sí</td></tr>
                <tr><td><code>Mach3_Arcs_mm.degpost</code></td><td><code>.tap</code></td><td>mm</td><td>Sí</td><td>No</td></tr>
                <tr><td><code>Mach3_NoArcs_mm.degpost</code></td><td><code>.tap</code></td><td>mm</td><td>Solo Lineal</td><td>No</td></tr>
                <tr><td><code>Mach3_ATC_Arcs_mm.degpost</code></td><td><code>.tap</code></td><td>mm</td><td>Sí</td><td>Sí</td></tr>
                <tr><td><code>Mach3_ATC_NoArcs_mm.degpost</code></td><td><code>.tap</code></td><td>mm</td><td>Solo Lineal</td><td>Sí</td></tr>
                <tr><td><code>Syntec_ATC_Arcs_mm.degpost</code></td><td><code>.nc</code></td><td>mm</td><td>Sí</td><td>Sí</td></tr>
                <tr><td><code>Syntec_ATC_NoArcs_mm.degpost</code></td><td><code>.nc</code></td><td>mm</td><td>Solo Lineal</td><td>Sí</td></tr>
              </tbody>
            </table></div>
            <p><strong>Marcadores JSON Personalizados:</strong> <code>[PROGRAM_NAME]</code>, <code>[MATERIAL_X]</code>, <code>[MATERIAL_Y]</code>, <code>[MATERIAL_Z]</code>, <code>[T]</code>, <code>[TOOL_NAME]</code>, <code>[TOOL_DESCRIPTION]</code>, <code>[S]</code>, <code>[X]</code>, <code>[Y]</code>, <code>[Z]</code>, <code>[I]</code>, <code>[J]</code>, <code>[F]</code>, <code>[SAFE_Z]</code>, <code>[HOME_Z]</code>, <code>[MAX_DEPTH]</code>.</p>
            <div class="callout callout-safety">
              <span class="callout-title">Seguridad CNC y Exención de Garantía (GNU GPL v3 Secciones 15 y 16)</span>
              <p>DegMill se distribuye TAL CUAL (AS IS) sin garantías. Verifique siempre la Comprobación Pre-Exportación, confirme que el Cero Z coincide con su pieza, asegure mordazas por debajo de Safe Z y ejecute un ensayo en vacío elevado.</p>
            </div>
          `
        }
      ]
    },
    {
      id: "p32-files-print",
      title: "Archivos, Importación Vectorial e Impresión PDF 1:1 en Mosaico",
      lead: "Cada formato compatible, opción de VectorImportDialog, interoperabilidad con archivos legados .art / .rlf e impresión 1:1 en PrintOptionsDialog.",
      meta: { menu: "File → Open / Import / Print / Export PDF...", shortcut: "Ctrl+O / Ctrl+P", dock: "VectorImportDialog & PrintOptionsDialog" },
      sections: [
        {
          id: "p32-import",
          title: "Diálogo de Importación Vectorial (DXF / SVG) y Formatos",
          keywords: ["import unit", "96 dpi", "72 dpi", "scale mode", "placement", "keep file layers", "active layer", "auto-join", "deg", "stl", "step", "iges", "art", "rlf"],
          params: [
            { id: "p32-vi-unit", name: "Unidad de Importación (Import Unit)", unit: "mm / in / cm / 96 DPI / 72 DPI / Raw", desc: "Interpreta píxeles SVG (96 DPI estándar, 72 DPI impresión) o unidades crudas DXF.", keywords: ["96 dpi", "72 dpi"] },
            { id: "p32-vi-scale", name: "Modo de Escala: Reset 1:1 Original vs. Fit to Model", unit: "Botones de Acción", desc: "Preserva medidas físicas 1:1 exactas o ajusta la selección proporcionalmente al bloque.", keywords: ["1:1 original", "fit to model"] },
            { id: "p32-vi-place", name: "Ubicación (Placement): Center / Origin (0,0) / File Coords", unit: "Control Segmentado", desc: "Centra la geometría importada, la ancla al origen (0,0) o conserva las coordenadas originales del archivo.", keywords: ["file coords", "placement"] },
            { id: "p32-vi-layers", name: "Capas: Keep File Layers vs. Active Layer", unit: "Control Segmentado", desc: "Recrea la estructura de capas del DXF/SVG en Vector Layers o unifica todo en la capa activa.", keywords: ["keep file layers"] },
            { id: "p32-vi-join", name: "Unión automática de segmentos (Auto-join 0.01 mm)", unit: "Checkbox", desc: "Suelda automáticamente extremos de líneas/arcos adyacentes en DXF dentro de 0.01 mm para cerrar contornos.", keywords: ["auto-join"] }
          ],
          body: "<p>Formatos soportados: Nativo <code>.deg</code>; 2D <code>.dxf</code>, <code>.svg</code>; Imágenes <code>.png</code>, <code>.jpg</code>, <code>.bmp</code>, <code>.tif</code>, <code>.webp</code> (+ exportación PNG de mapa de alturas 16-bit); 3D <code>.stl</code>, <code>.obj</code>, <code>.igs/.iges</code>, <code>.step/.stp</code>; Plantillas <code>.degtpl</code>, <code>.json</code>; Importación de archivo legado solo lectura <code>.art</code> / <code>.rlf</code>.</p>"
        },
        {
          id: "p32-legacy-interop",
          title: "Importación de Archivos Legados (.art / .rlf — Solo Lectura)",
          keywords: ["art", "rlf", "legacy", "legado", "interoperability", "interoperabilidade", "interoperabilidad", "migration", "migracao", "migracion", "read-only", "somente leitura", "solo lectura", "legacy art import assistant", "deg", "double-click", "duplo clique", "doble clic", "legacy toolpath reference", "auto-fill", "preenchimento automatico", "autocompletar", "create as", "select linked vectors", "copy summary"],
          intro: "La interoperabilidad de solo lectura permite abrir y recuperar proyectos personales antiguos del taller sin redibujar diseños desde cero.",
          params: [
            { id: "p32-leg-art", name: "Importación de Proyectos Legados .art (Solo Lectura)", unit: "File → Open / Arrastrar", desc: "Extrae vectores 2D, capas de relieve 3D y dimensiones base de archivos .art legados para migrarlos al formato nativo .deg.", keywords: ["art", "legado", "migracion", "solo lectura"] },
            { id: "p32-leg-rlf", name: "Importación de Relieves 3D Legados .rlf (Solo Lectura)", unit: "Relief → Import .rlf...", desc: "Carga relieves heightfield independientes .rlf en la pila de capas Frente/Dorso de DegMill para esculpir, combinar y mecanizar en 3D.", keywords: ["rlf", "legado", "interoperabilidad"] },
            { id: "p32-leg-assist", name: "Asistente de Importación .art (Legacy .art Import Assistant)", unit: "Edit → Preferences", desc: "Flujo guiado opcional mostrado al abrir archivos .art para verificar contornos extraídos, alineación de capas y escala antes de editar.", keywords: ["legacy art import assistant", "art"] },
            { id: "p32-leg-tp-ref", name: "Referencia de Trayectoria Legada (Doble Clic en el Panel de Trayectorias)", unit: "Diálogo No Modal (READ-ONLY)", desc: "Las trayectorias importadas de .art se cargan como referencia READ-ONLY (bloqueadas de simulación Dexel y exportación G-Code por seguridad CNC). Al hacer doble clic en una trayectoria legada se abre Legacy Toolpath Reference con 4 tarjetas: Legacy Operation, Tool Specification (tipo, diámetro, stepdown/stepover, RPM, avances), Cutting Parameters (profundidades, Safe Z, Home Z, sobremetal, rampas, puentes, taladrado por pasos, límites) y Linked Vectors.", keywords: ["doble clic", "double-click", "legacy toolpath reference", "read-only"] },
            { id: "p32-leg-autofill", name: "Crear Como (Create As) y Autocompletar Panel (Auto-Fill Toolpath Panel)", unit: "Combo + Botón Principal", desc: "Elige la estrategia nativa destino (preseleccionada entre 2D Profile, 2D Pocket, V-Bit Carving, 2D Drilling, 3D Machine Relief, 3D Z-Level Roughing, 3D Feature Machining o 2D Edge Roundover) y pulsa Auto-Fill Toolpath Panel para seleccionar los vectores vinculados automáticamente, rellenar ToolpathSettingsDock con todos los parámetros, emparejar una fresa exacta en la base SQLite (o avisar en la barra de estado para pulsar Select...) y dejar todo listo para verificar y pulsar Calculate Now.", keywords: ["autocompletar", "auto-fill", "create as"] },
            { id: "p32-leg-selvec", name: "Seleccionar Vectores Vinculados (Select Linked Vectors)", unit: "Botón de Acción", desc: "Selecciona en el Viewport 2D los vectores asociados a la operación legada, mostrando automáticamente las capas ocultas si hace falta.", keywords: ["select linked vectors"] },
            { id: "p32-leg-copy", name: "Copiar Resumen (Copy Summary)", unit: "Botón de Acción", desc: "Copia al portapapeles un resumen estructurado con todos los parámetros leídos de la trayectoria legada para consulta en taller.", keywords: ["copy summary"] },
            { id: "p32-leg-workflow", name: "Flujo Recomendado de Migración (Inspeccionar → Guardar como .deg)", unit: "Buena Práctica Solo Lectura", desc: "Dado que la lectura de .art/.rlf es interoperabilidad de solo lectura sin garantía del 100% de funciones propietarias históricas, inspeccione geometría, altura Z del relieve y Cero Z y guarde en formato nativo .deg.", keywords: ["deg", "migracion", "interoperabilidad", "solo lectura"] }
          ]
        },
        {
          id: "p32-print",
          title: "Controles de Impresión y Exportación PDF (Ctrl+P)",
          keywords: ["2d vector drawing", "stock border", "bitmap layer", "toolpaths overlay", "color legend", "3d model snapshot", "summary sheet", "client mode", "real scale 1:1", "tile overlap", "crop marks", "paper size", "margins"],
          params: [
            { id: "p32-pr-vec", name: "Contenido: Dibujo Vectorial 2D (+ Colores, Borde de Bloque, Bitmaps)", unit: "Checkbox + Subs", desc: "Incluye geometría 2D, opción de colores vs. tinta negra, borde de bloque/ejes e imágenes bitmap.", keywords: ["2d vector drawing"] },
            { id: "p32-pr-tp", name: "Contenido: Superposición de Trayectorias 2D (+ Leyenda de Colores)", unit: "Checkbox + Sub", desc: "Dibuja las trayectorias calculadas sobre el plano junto a su leyenda automática por herramienta/estrategia.", keywords: ["toolpaths overlay"] },
            { id: "p32-pr-3d", name: "Contenido: Captura del Modelo 3D (Vista Actual)", unit: "Checkbox", desc: "Captura la vista Viewport3D actual renderizada limpiamente sobre fondo blanco forzado para papel.", keywords: ["3d model snapshot"] },
            { id: "p32-pr-sum", name: "Contenido: Hoja de Resumen de Trabajo (+ Modo Cliente / Client Mode)", unit: "Checkbox + Sub", desc: "Tabla de material/Z-Zero/trayectorias; Client Mode oculta RPM, avances y tiempos internos para presupuestos.", keywords: ["client mode", "summary sheet", "modo cliente"] },
            { id: "p32-pr-scale", name: "Escala 2D: Ajustar a Página vs. Escala Real 1:1 (Mosaico)", unit: "Combo", desc: "Escala a una hoja única o divide automáticamente en múltiples páginas en escala exacta 1:1 para plantillas.", keywords: ["real scale 1:1", "escala real"] },
            { id: "p32-pr-tile", name: "Solape de Mosaico (Tile Overlap) y Marcas de Corte/Alineación", unit: "mm + Checkbox", desc: "Agrega margen de solape y cruces/índices de cuadrícula para ensamblar hojas con precisión.", keywords: ["tile overlap", "crop marks"] },
            { id: "p32-pr-page", name: "Tamaño de Papel (A4/A3/Letter), Orientación, Márgenes y Metadatos", unit: "Configuración", desc: "Elige formato de hoja, márgenes (5/10/15 mm), Título del Documento, Nombre del Cliente y Notas de Taller.", keywords: ["a4", "letter", "margins"] }
          ]
        }
      ]
    },
    {
      id: "p33-shortcuts-troubleshoot",
      title: "Atajos de Teclado y Solución de Problemas",
      lead: "Tabla completa verificada de atajos en AppSettings, correcciones OpenGL/Wayland y envío prellenado de Reporte de Errores.",
      meta: { menu: "Help → User Manual / Report a Bug...", shortcut: "F1", dock: "Preferences / Help" },
      sections: [
        {
          id: "p33-shortcuts",
          title: "Referencia Completa de Atajos Predeterminados",
          keywords: ["shortcuts", "atajos", "ctrl+n", "ctrl+z", "f2", "f3", "f4", "f5", "f6", "f7", "f9", "f12", "alt+1", "ctrl+t", "ctrl+d"],
          body: `
            <div class="table-wrap"><table class="manual-table">
              <thead><tr><th>Categoría</th><th>Atajo</th><th>Comando</th></tr></thead>
              <tbody>
                <tr><td>Archivo y Ayuda</td><td><kbd>Ctrl+N</kbd> / <kbd>Ctrl+O</kbd> / <kbd>Ctrl+S</kbd> / <kbd>Ctrl+Shift+S</kbd> / <kbd>Ctrl+P</kbd> / <kbd>Ctrl+Q</kbd> / <kbd>F1</kbd></td><td>Nuevo Modelo, Abrir, Guardar, Guardar Como, Imprimir, Salir, Manual</td></tr>
                <tr><td>Edición</td><td><kbd>Ctrl+Z</kbd> / <kbd>Ctrl+Y</kbd> (<kbd>Ctrl+Shift+Z</kbd>) / <kbd>Ctrl+X</kbd> / <kbd>Ctrl+C</kbd> / <kbd>Ctrl+V</kbd> / <kbd>Del</kbd> / <kbd>Ctrl+A</kbd> / <kbd>Ctrl+G</kbd> / <kbd>Ctrl+U</kbd> / <kbd>Ctrl+Shift+P</kbd></td><td>Deshacer, Rehacer, Cortar, Copiar, Pegar, Eliminar, Seleccionar Todo, Agrupar, Desagrupar, Preferencias</td></tr>
                <tr><td>Vista y Snap</td><td><kbd>F2</kbd> / <kbd>F3</kbd> / <kbd>F4</kbd> / <kbd>F5</kbd> / <kbd>F6</kbd> / <kbd>F7</kbd> / <kbd>F</kbd> / <kbd>Ctrl+B</kbd></td><td>Vista 2D, Vista 3D, Lado a Lado, Snap, Origen/Ejes 2D, Origen 3D, Encuadrar Bloque, Mostrar Puentes/Tabs</td></tr>
                <tr><td>Cámara 3D</td><td><kbd>Ctrl+8</kbd>/<kbd>2</kbd>/<kbd>5</kbd>/<kbd>0</kbd>/<kbd>4</kbd>/<kbd>6</kbd> y <kbd>Ctrl+1</kbd>/<kbd>3</kbd>/<kbd>7</kbd>/<kbd>9</kbd></td><td>Superior, Inferior, Frontal, Posterior, Izquierda, Derecha y 4 Vistas Isométricas</td></tr>
                <tr><td>Vectores</td><td><kbd>Shift+Q</kbd> Línea, <kbd>Q</kbd> Polilínea, <kbd>Shift+B</kbd> Bézier, <kbd>Shift+A</kbd> Arco, <kbd>Shift+R</kbd> Rect, <kbd>Shift+C</kbd> Círculo, <kbd>Shift+E</kbd> Elipse, <kbd>T</kbd> Transformar, <kbd>N</kbd> Edición de Nodos, <kbd>Shift+O</kbd> Offset, <kbd>Shift+X</kbd> Recortar, <kbd>Shift+S</kbd> Cortar, <kbd>F9</kbd> Centrar en Modelo, <kbd>Shift+F9</kbd> Alinear al Ancla</td><td>Creación, Edición y Alineación CAD 2D</td></tr>
                <tr><td>NodeEdit2D</td><td><kbd>S</kbd> Suave, <kbd>K</kbd> Esquina/Cúspide, <kbd>Y</kbd> Simétrico, <kbd>L</kbd>/<kbd>A</kbd>/<kbd>B</kbd> Línea/Arco/Bézier, <kbd>I</kbd> Insertar Nodo/Puente, <kbd>P</kbd> Punto Inicial, <kbd>C</kbd> Cortar Vector, <kbd>R</kbd> Quitar Tramo, <kbd>D</kbd> Eliminar</td><td>Activo dentro de Edición de Nodos (<kbd>N</kbd>)</td></tr>
                <tr><td>Relieve y Escultura</td><td><kbd>F12</kbd> Editor de Formas, <kbd>Shift+Del</kbd> Restablecer Relieve, <kbd>[</kbd> / <kbd>]</kbd> Radio Pincel - / +</td><td>Modelado 3D y Tamaño de Pincel</td></tr>
                <tr><td>CAM y Simulación</td><td><kbd>Z</kbd> Configurar Material, <kbd>Ctrl+D</kbd> Base Herramientas, <kbd>Ctrl+T</kbd> Guardar G-Code, <kbd>Ctrl+Shift+R</kbd> Recalcular, <kbd>Alt+1..6</kbd> Controles Sim</td><td>Material, Herramientas, Exportación y Simulación Dexel</td></tr>
              </tbody>
            </table></div>
          `
        },
        {
          id: "p33-troubleshoot",
          title: "Solución de Problemas y Reporte de Errores",
          keywords: ["opengl", "wayland", "xcb", "safety block", "bug report"],
          body: `
            <ul>
              <li><strong>Viewport 3D en blanco en Linux Wayland:</strong> Ejecute con <code>QT_QPA_PLATFORM=xcb</code> para forzar compatibilidad OpenGL por hardware en XWayland.</li>
              <li><strong>Bloqueo de Seguridad Pre-Exportación G-Code:</strong> Haga clic derecho en la trayectoria marcada y pulse <kbd>Ctrl+Shift+R</kbd> (<em>Recalculate Toolpath</em>) tras modificar vectores o relieves vinculados.</li>
              <li><strong>Help → Report a Bug...:</strong> Abre el formulario estructurado en GitHub prellenado con versión, sistema operativo, versión de Qt y resumen del adaptador OpenGL.</li>
            </ul>
          `
        }
      ]
    }
  ]
});
