registerDegMillManualModule("es", {
  id: "mod-1-start",
  num: "01",
  title: "Primeros Pasos y Espacio de Trabajo",
  pages: [
    {
      id: "p01-install",
      title: "Instalación y Primer Inicio",
      lead: "Requisitos de hardware, verificación SHA-256 y puesta en marcha en Linux, Windows y macOS.",
      meta: { menu: "Instalador Externo", shortcut: "—", dock: "Aplicación Desktop" },
      sections: [
        {
          id: "p01-requirements",
          title: "Requisitos de Hardware y Sistema",
          keywords: ["requisitos", "opengl", "ram", "cpu", "openmp", "requirements"],
          params: [
            { id: "p01-req-os", name: "Sistema Operativo", unit: "Escritorio 64-bit", desc: "Requiere Linux 64-bit (glibc 2.35+), Windows 10/11 64-bit o macOS 13+ (Apple Silicon — Experimental / Probado por la Comunidad). Funciona 100% sin conexión ni cuenta en la nube.", keywords: ["linux", "windows", "macos"] },
            { id: "p01-req-cpu", name: "Procesador (CPU)", unit: "x86_64 / ARM64", desc: "Procesador multinúcleo recomendado para CAM, escultura de relieve y simulación Dexel paralela OpenMP.", keywords: ["cpu", "openmp"] },
            { id: "p01-req-ram", name: "Memoria (RAM)", unit: "4 GB mín / 8+ GB rec", desc: "Relieves 3D densos y simulación Dexel Alta Calidad aprovechan 8–16 GB de RAM.", keywords: ["ram", "memory"] },
            { id: "p01-req-gpu", name: "Gráficos (GPU)", unit: "OpenGL 2.1 / 3.3+", desc: "Aceleración OpenGL por hardware necesaria para la vista 3D interactiva.", keywords: ["opengl", "gpu"] }
          ]
        },
        {
          id: "p01-platforms",
          title: "Verificación SHA-256 y Notas de Primer Inicio",
          keywords: ["sha256", "smartscreen", "gatekeeper", "deb", "apt", "xattr"],
          body: `
            <pre><code># Verificación SHA-256 en Linux / macOS
sha256sum -c SHA256SUMS.txt --ignore-missing

# Verificación SHA-256 en Windows PowerShell
Get-FileHash DegMill-1.0.1-windows-x64-setup.exe -Algorithm SHA256</code></pre>
            <ul>
              <li><strong>Linux:</strong> Instale mediante el repositorio APT firmado (<code>sudo apt install degmill</code>) o paquete <code>.deb</code> independiente, ejecute el <code>.AppImage</code> universal (cualquier distribución; marque como ejecutable y abra), o extraiga el paquete portátil <code>.tar.gz</code> (opcional <code>./install-desktop.sh</code> para menú y asociación de archivos <code>.deg</code>).</li>
              <li><strong>Windows:</strong> Ejecute el instalador guiado <code>-setup.exe</code> (crea accesos directos y asocia archivos <code>.deg</code>) o extraiga el <code>.zip</code> portátil. Compilaciones GPL sin certificado comercial EV pueden mostrar <em>"Windows protegió su PC"</em> en SmartScreen: compruebe SHA-256 y pulse <strong>Más información → Ejecutar de todas formas</strong>.</li>
              <li><strong>macOS Gatekeeper:</strong> (Experimental / Probado por la Comunidad — compilado y validado en CI.) Al abrir por primera vez un <code>.app</code> sin notarizar, haga Control+clic → <strong>Abrir</strong>, o ejecute <code>xattr -dr com.apple.quarantine DegMill.app</code> tras comprobar SHA-256.</li>
            </ul>
          `
        }
      ]
    },
    {
      id: "p02-workspace",
      title: "Vistas, Cámara 3D y Paneles",
      lead: "Cada control individual de cambio de vista, cámara 3D, capas visuales y disposición de paneles.",
      meta: { menu: "Ver / Ventana", shortcut: "F2 / F3 / F4", dock: "Ventana Principal y Paneles" },
      sections: [
        {
          id: "p02-views",
          title: "Controles de Vista y Zoom",
          keywords: ["ver", "vista 2d", "vista 3d", "lado a lado", "ajustar", "zoom"],
          params: [
            { id: "p02-v-2d", name: "Vista 2D", unit: "F2", desc: "Cambia al lienzo ortográfico 2D de vectores y bitmaps con reglas y snap.", keywords: ["2d view", "f2"] },
            { id: "p02-v-3d", name: "Vista 3D", unit: "F3", desc: "Cambia a la vista OpenGL 3D de relieves, trayectorias y simulación sólida.", keywords: ["3d view", "f3"] },
            { id: "p02-v-split", name: "Mosaico Lado a Lado (Side-by-Side)", unit: "F4", desc: "Muestra ambas vistas 2D y 3D simultáneamente sin reiniciar el contexto OpenGL.", keywords: ["side by side", "f4"] },
            { id: "p02-v-fit", name: "Ajustar Vista al Material", unit: "F", desc: "Encuadra exactamente los límites del material en la vista activa.", keywords: ["fit view", "stock", "f"] },
            { id: "p02-v-fitvec", name: "Ajustar Vista a Todos los Vectores", unit: "Ver → Zoom", desc: "Encuadra toda la geometría del documento incluso fuera del tablero.", keywords: ["fit vectors"] },
            { id: "p02-v-zoom1to1", name: "Zoom 1:1 (Escala Real)", unit: "Barra / Ver", desc: "Escala el lienzo 2D al tamaño físico real calibrado por DPI.", keywords: ["zoom 1:1"] },
            { id: "p02-v-zoomsel", name: "Zoom a Selección", unit: "Barra / Ver", desc: "Centra y acerca la vista sobre la selección actual.", keywords: ["zoom selection"] }
          ]
        },
        {
          id: "p02-overlays",
          title: "Conmutadores Individuales de Visibilidad 2D y 3D",
          keywords: ["cuadricula", "guias", "reglas", "snap", "origen", "plano cero", "bloque", "rapidos", "cortes", "espectro"],
          params: [
            { id: "p02-ov-snap", name: "Object Snap (O-Snap)", unit: "F5", desc: "Activa o desactiva la atracción magnética del cursor sobre extremos, medios, centros y guías.", keywords: ["snap", "f5"] },
            { id: "p02-ov-orig2d", name: "Mostrar Origen / Ejes Cartesianos (2D)", unit: "F6", desc: "Muestra ejes rojo +X y verde +Y cruzando en X=0, Y=0 en 2D.", keywords: ["origin 2d", "f6"] },
            { id: "p02-ov-orig3d", name: "Mostrar Origen 3D", unit: "F7", desc: "Muestra el trípode XYZ dentro de la escena 3D OpenGL.", keywords: ["origin 3d", "f7"] },
            { id: "p02-ov-grid", name: "Mostrar Cuadrícula", unit: "Menú Ver", desc: "Alterna la rejilla de fondo en el lienzo 2D.", keywords: ["grid"] },
            { id: "p02-ov-guides", name: "Mostrar Líneas Guía", unit: "Menú Ver", desc: "Muestra u oculta guías arrastradas desde las reglas.", keywords: ["guidelines"] },
            { id: "p02-ov-dir", name: "Mostrar Dirección de Vectores", unit: "Menú Ver", desc: "Dibuja flechas de sentido sobre los contornos 2D.", keywords: ["vector direction"] },
            { id: "p02-ov-relief2d", name: "Vista Previa Profundidad de Relieve (2D)", unit: "Barra / Ver", desc: "Renderiza sombreado grayscale de relieve bajo los vectores 2D.", keywords: ["relief depth preview"] },
            { id: "p02-ov-bridges", name: "Mostrar Puentes / Pestañas (Tabs)", unit: "Ctrl+B", desc: "Muestra marcas de puentes de sujeción en los contornos 2D.", keywords: ["ctrl+b", "bridges"] },
            { id: "p02-ov-zeroplane", name: "Mostrar Plano Cero (3D)", unit: "Barra 3D / Ver", desc: "Muestra lámina translúcida de referencia Z=0 en la vista 3D.", keywords: ["zero plane"] },
            { id: "p02-ov-stock", name: "Mostrar Bloque Bruto (Stock Block)", unit: "Barra 3D / Ver", desc: "Dibuja caja alámbrica del grosor físico del material.", keywords: ["stock block"] },
            { id: "p02-ov-vec3d", name: "Mostrar Vectores 3D", unit: "Barra 3D / Ver", desc: "Proyecta vectores 2D sobre la escena 3D.", keywords: ["vectors 3d"] },
            { id: "p02-ov-rapids", name: "Mostrar Movimientos Rápidos (G0)", unit: "Dibujo Trayectorias", desc: "Muestra rápidos G0 sin corte en Azul Real (#0033D9).", keywords: ["g0", "rapids", "azul real"] },
            { id: "p02-ov-feeds", name: "Mostrar Movimientos de Corte (G1)", unit: "Dibujo Trayectorias", desc: "Muestra cortes y bajadas coloreados por estrategia.", keywords: ["g1", "feeds"] },
            { id: "p02-ov-tp-arrows", name: "Mostrar Flechas de Dirección de Trayectoria", unit: "Dibujo Trayectorias", desc: "Dibuja flechas sobre trayectorias 2D para comprobar Concordante/Convencional.", keywords: ["toolpath direction"] },
            { id: "p02-ov-spectrum", name: "Análisis por Espectro de Altura", unit: "Barra 3D / Ver", desc: "Aplica mapa térmico arcoíris según cota Z en el relieve 3D.", keywords: ["height spectrum"] }
          ]
        },
        {
          id: "p02-camera-docks",
          title: "Cámara 3D y Gestión de Paneles",
          keywords: ["camara", "superior", "isometrica", "asistente", "configuracion", "trayectorias", "disposicion"],
          params: [
            { id: "p02-cam-ortho", name: "Vistas Ortográficas", unit: "Ctrl+8/2/5/0/4/6", desc: "Alinea cámara 3D a Superior Z+ (Ctrl+8), Inferior Z- (Ctrl+2), Frontal Y- (Ctrl+5), Posterior Y+ (Ctrl+0), Izquierda X- (Ctrl+4) y Derecha X+ (Ctrl+6).", keywords: ["ctrl+8", "superior", "frontal"] },
            { id: "p02-cam-iso", name: "Vistas Isométricas", unit: "Ctrl+1/3/7/9", desc: "Alinea a las 4 perspectivas isométricas (SW, SE, NW, NE).", keywords: ["isometric", "ctrl+1"] },
            { id: "p02-dock-toggle", name: "Alternar Paneles del Espacio", unit: "Menú Ventana", desc: "Muestra/oculta Asistente, Configuración de Herramienta, Trayectorias y Capas de Vectores/Relieve/Bitmap.", keywords: ["assistant", "tool settings", "toolpaths"] },
            { id: "p02-layout-save", name: "Guardar / Cargar / Restablecer Disposición", unit: "degmill_layout.json", desc: "Guarda posición de paneles a JSON, recarga disposiciones o restaura el diseño predeterminado.", keywords: ["save workspace layout", "reset workspace layout"] },
            { id: "p02-theme-toggle", name: "Selector Dark Studio / Modo Claro", unit: "Botón en Barra", desc: "Alterna interfaz, reglas, barras y paneles entre Dark Studio y Claro en <50 ms.", keywords: ["theme", "dark", "light"] }
          ]
        }
      ]
    },
    {
      id: "p03-preferences",
      title: "Referencia de Preferencias (Cada Control)",
      lead: "Cada ajuste individual en Editar → Preferencias... repartido por sus 6 pestañas.",
      meta: { menu: "Editar → Preferencias...", shortcut: "Ctrl+Shift+P", dock: "PreferencesDialog" },
      sections: [
        {
          id: "p03-tab-general",
          title: "Pestaña 1 — General y Unidades",
          keywords: ["unidades", "importacion", "proyectos recientes", "heredado art", "editor de formas", "idioma"],
          params: [
            { id: "p03-display-units", name: "Unidades de Visualización (2D, CAM, Herramientas y Relieve)", unit: "Milímetros (mm) / Pulgadas (in)", desc: "Define precisión visual (3 decimales en mm, 4 en in). Cálculos internos siempre operan en mm.", keywords: ["display units", "mm", "inches"] },
            { id: "p03-default-import-unit", name: "Unidad Predeterminada DXF / SVG", unit: "Milímetros / Pulgadas", desc: "Escala física asumida al importar DXF o SVG sin unidades explícitas.", keywords: ["default dxf", "svg unit"] },
            { id: "p03-max-recent", name: "Límite de Proyectos Recientes", unit: "Entero", desc: "Máximo de archivos .deg recientes listados en Inicio y Abrir Reciente.", keywords: ["recent projects limit"] },
            { id: "p03-legacy-art", name: "Habilitar Asistente de Importación Heredada .art", unit: "Casilla", desc: "Muestra guía de correspondencia de capas/vectores al abrir archivos .art.", keywords: ["legacy art assistant"] },
            { id: "p03-dblclick-f12", name: "Doble clic en vector cerrado abre Editor de Formas (F12)", unit: "Por defecto: Activado", desc: "Abre Editor de Formas (F12) con doble clic en cualquier vector cerrado.", keywords: ["double-click", "shape editor"] },
            { id: "p03-language", name: "Idioma de Interfaz", unit: "en_US / pt_BR / es_ES", desc: "Cambia idioma tras reiniciar. Todas las exportaciones numéricas usan punto decimal (.).", keywords: ["interface language", "idioma"] }
          ]
        },
        {
          id: "p03-tab-canvas",
          title: "Pestaña 2 — Lienzo 2D y Snap",
          keywords: ["snap", "hit-test", "extremos", "puntos medios", "centros", "guias", "nudge", "cuadricula"],
          params: [
            { id: "p03-snap-tol", name: "Tolerancia de Snap y Hit-Test (px)", unit: "6 – 16 px", desc: "Radio de captura en pantalla para seleccionar trazos/nodos y atraer cursor.", keywords: ["snap tolerance", "hit-test"] },
            { id: "p03-snap-end", name: "Puntos Finales (Nodos / Endpoints)", unit: "Casilla", desc: "Activa ajuste magnético a vértices iniciales, finales e intermedios.", keywords: ["endpoints"] },
            { id: "p03-snap-mid", name: "Puntos Medios (Midpoints)", unit: "Casilla", desc: "Activa ajuste al punto medio exacto de los tramos.", keywords: ["midpoints"] },
            { id: "p03-snap-cen", name: "Centros y Origen", unit: "Casilla", desc: "Activa ajuste a centros geométricos y origen (0,0).", keywords: ["centers"] },
            { id: "p03-snap-gui", name: "Guías y Ejes", unit: "Casilla", desc: "Activa ajuste sobre líneas guía y ejes cartesianos.", keywords: ["guidelines", "axes"] },
            { id: "p03-nudge-mode", name: "Modo de Desplazamiento con Flechas (Arrow Key Nudge)", unit: "Paso Físico Fijo / Relativo al Zoom", desc: "Elige paso físico fijo en mm/in o paso proporcional al zoom.", keywords: ["nudge mode"] },
            { id: "p03-nudge-steps", name: "Pasos Normal / Fino (Ctrl/Alt) / Grueso (Shift)", unit: "mm / px", desc: "Fija distancia exacta de desplazamiento al pulsar flechas simples, con Ctrl/Alt o Shift.", keywords: ["fine step", "coarse step"] },
            { id: "p03-grid-spacing", name: "Espaciado de Cuadrícula 2D", unit: "Auto / 1 mm / 5 mm / 10 mm", desc: "Subdivisión adaptativa al zoom o cuadrícula física fija.", keywords: ["grid spacing"] }
          ]
        },
        {
          id: "p03-tab-backup-3d",
          title: "Pestañas 3 y 4 — Copias/Deshacer y Vista 3D/Simulación",
          keywords: ["autoguardado", "deshacer", "export settings", "material 3d", "calidad simulacion", "sculpt display", "openmp"],
          params: [
            { id: "p03-autosave", name: "Intervalo de Autoguardado (Auto-Save)", unit: "Apagado / 2 / 5 / 10 min", desc: "Graba borradores en AppDataLocation/autosave y los elimina al guardar/salir limpiamente.", keywords: ["auto-save"] },
            { id: "p03-vec-undo", name: "Máx. Pasos Deshacer Vectores 2D", unit: "Entero", desc: "Profundidad máxima del historial Deshacer/Rehacer vectorial.", keywords: ["vector undo"] },
            { id: "p03-rel-undo", name: "Máx. Pasos Deshacer Relieve 3D", unit: "Entero", desc: "Profundidad máxima de instantáneas 3D en RAM.", keywords: ["relief undo"] },
            { id: "p03-settings-json", name: "Exportar / Importar Ajustes (JSON)", unit: ".json", desc: "Copia de seguridad y traslado portátil de todas las Preferencias.", keywords: ["export settings", "json"] },
            { id: "p03-3d-mat", name: "Material 3D Predeterminado", unit: "5 Shaders", desc: "Madera Clara, Oro/Latón, Plata CAD, Resina/Cera o Espectro de Altura.", keywords: ["3d material preset"] },
            { id: "p03-sim-qual", name: "Calidad de Simulación Predeterminada", unit: "Rápida ~0,250 / Estándar ~0,124 / Alta ~0,062 mm", desc: "Densidad predeterminada de vóxeles Dexel en simulaciones 3D.", keywords: ["default simulation quality"] },
            { id: "p03-sculpt-disp", name: "Visualización de Escultura Predeterminada", unit: "Nativa 1:1 / 1024px / 512px", desc: "Submuestreo visual para esculpir a 60 Hz; cálculos internos siempre operan en 1:1.", keywords: ["sculpt display"] },
            { id: "p03-omp-threads", name: "Hilos OpenMP de CPU", unit: "Auto / Explícito N", desc: "Regula concurrencia de CPU en CAM, relieves y Dexel.", keywords: ["openmp", "threads"] }
          ]
        },
        {
          id: "p03-tab-cam-keys",
          title: "Pestañas 5 y 6 — CAM/Posprocesador y Atajos",
          keywords: ["safe z", "home z", "rapid rate", "aceleracion", "look-ahead", "posprocesador", "seguridad", "m7", "m8", "g4", "m0", "g64", "atajos"],
          params: [
            { id: "p03-def-safez", name: "Z Seguro Predeterminado (Default Safe Z)", unit: "mm / in", desc: "Altura libre inicial aplicada en trayectorias nuevas.", keywords: ["default safe z"] },
            { id: "p03-def-homez", name: "Z Inicial Predeterminado (Default Home Z)", unit: "mm / in", desc: "Cota inicial/reposo predeterminada en trayectorias nuevas.", keywords: ["default home z"] },
            { id: "p03-def-rapid", name: "Avance Rápido (Resumen)", unit: "mm/min", desc: "Velocidad G0 utilizada al estimar duración en Resumen.", keywords: ["rapid rate"] },
            { id: "p03-kinematic-chk", name: "Límites de Aceleración de Máquina (Look-Ahead)", unit: "Casilla + Acel X/Y/Z", desc: "Aplica aceleraciones por eje X/Y/Z en las estimaciones cinemáticas.", keywords: ["acceleration limits", "look-ahead"] },
            { id: "p03-def-post", name: "Posprocesador Predeterminado", unit: "Recordar Último / .degpost Fijo", desc: "Preselecciona el posprocesador favorito en Guardar Trayectorias.", keywords: ["default post-processor"] },
            { id: "p03-gcode-dir", name: "Política de Carpeta G-Code", unit: "Recordar última / Carpeta Fija", desc: "Usa siempre una carpeta fija o recuerda la anterior.", keywords: ["folder policy"] },
            { id: "p03-safety-mode", name: "Verificación de Seguridad Previa a Exportación", unit: "Aviso Inteligente / Bloqueo Estricto / Apagado", desc: "Audita trayectorias desactualizadas o violaciones Z antes de exportar.", keywords: ["pre-export safety check"] },
            { id: "p03-def-save-opts", name: "Opciones de Guardado por Defecto (Separados / Detalles / Home)", unit: "3 Casillas", desc: "Inicializa división de archivos, sufijos técnicos y retorno Home final.", keywords: ["separate files", "append details", "home move"] },
            { id: "p03-def-mach-ctrl", name: "Controles de Máquina por Defecto (M7 / M8 / G4 / M0 / G64)", unit: "5 Interruptores", desc: "Valores iniciales de Aire/Neblina (M7), Refrigerante (M8), Espera Husillo (G4), Pausa Cambio (M0) y Velocidad Constante (G64).", keywords: ["m7", "m8", "g4", "m0", "g64"] },
            { id: "p03-key-bindings", name: "Editor de Atajos de Teclado", unit: "Categoría + Filtro + Asignar", desc: "Personaliza atajos en Global, NodeEdit2D y Sculpt3D con aviso de colisiones.", keywords: ["keyboard shortcuts", "atajos"] }
          ]
        }
      ]
    }
  ]
});
