registerDegMillManualModule("es", {
  id: "mod-2-model",
  num: "02",
  title: "Modelo, Material y Capas",
  pages: [
    {
      id: "p04-model-setup",
      title: "Configuración, Tamaño, Origen y Transformaciones",
      lead: "Cada campo individual en Nuevo Modelo, Definir Tamaño, Posición/Origen, Bordes y transformaciones globales.",
      meta: { menu: "Modelo → ...", shortcut: "Ctrl+N (Nuevo)", dock: "Cuadros de Modelo" },
      sections: [
        {
          id: "p04-dim-origin",
          title: "Dimensiones, Origen y Resolución",
          keywords: ["ancho", "alto", "unidades", "origen", "resolucion", "ancla", "ajustar modelo"],
          intro: "<p>En DegMill, la coordenada de referencia canónica <code>(X=0, Y=0)</code> al centrar o posicionar objetos es el <strong>centro de su Bounding Box combinada</strong> (salvo modo explícito de esquina).</p>",
          params: [
            { id: "p04-width", name: "Ancho (X)", unit: "mm / in", desc: "Longitud horizontal X del área de trabajo.", keywords: ["width", "ancho"] },
            { id: "p04-height", name: "Alto (Y)", unit: "mm / in", desc: "Altura vertical Y del tablero.", keywords: ["height", "alto"] },
            { id: "p04-units", name: "Unidades", unit: "Milímetros (mm) / Pulgadas (in)", desc: "Define unidad visual y de entrada del modelo actual.", keywords: ["units"] },
            { id: "p04-origin", name: "Punto de Origen (0, 0)", unit: "Inferior Izquierda / Centro / 3 Esquinas", desc: "Coloca (0,0) en el Centro o en cualquiera de las 4 esquinas.", keywords: ["origin", "bottom-left", "center"] },
            { id: "p04-res", name: "Resolución de Matriz de Relieve 3D", unit: "Píxeles (Ancho × Alto)", desc: "Define densidad de la malla de altura 3D en Nuevo Modelo / Ajustar Resolución.", keywords: ["resolution", "adjust resolution"] },
            { id: "p04-anchor", name: "Punto de Anclaje al Redimensionar", unit: "Definir Tamaño", desc: "Decide qué borde o centro permanece fijo al crecer o encoger el tablero.", keywords: ["set size", "anchor point"] },
            { id: "p04-fit-vec", name: "Ajustar Modelo a Vectores...", unit: "Menú Modelo", desc: "Adapta dimensiones del modelo exactamente alrededor de los vectores existentes.", keywords: ["fit model to vectors"] },
            { id: "p04-set-pos", name: "Definir Posición / Origen...", unit: "Menú Modelo", desc: "Desplaza el origen (0,0) tras crear geometría manteniendo todo sincronizado.", keywords: ["set position"] }
          ]
        },
        {
          id: "p04-borders-ops",
          title: "Añadir Borde, Reflejar, Rotar, Recortar e Invertir Z",
          keywords: ["borde", "simetrico", "individual", "reflejar", "rotar", "recortar", "invertir modelo z"],
          params: [
            { id: "p04-border-sym", name: "Borde Simétrico (Los 4 Lados)", unit: "mm / in", desc: "Añade margen idéntico en todos los lados en Modelo → Añadir Borde.", keywords: ["symmetrical border"] },
            { id: "p04-border-ind", name: "Bordes Individuales (Izquierda / Derecha / Inferior / Superior)", unit: "mm / in", desc: "Expande cada lado de manera independiente.", keywords: ["individual borders"] },
            { id: "p04-mirror-h", name: "Reflejar Horizontal (Voltear X)", unit: "Modelo → Reflejar", desc: "Invierte vectores, bitmaps y relieve horizontalmente.", keywords: ["flip x", "mirror horizontal"] },
            { id: "p04-mirror-v", name: "Reflejar Vertical (Voltear Y)", unit: "Modelo → Reflejar", desc: "Invierte todo el proyecto verticalmente.", keywords: ["flip y", "mirror vertical"] },
            { id: "p04-mirror-both", name: "Reflejar Ambos", unit: "Modelo → Reflejar", desc: "Invierte X e Y a la vez.", keywords: ["mirror both"] },
            { id: "p04-rot-90cw", name: "Rotar 90° Horario", unit: "Modelo → Rotar", desc: "Gira tablero y contenido 90° en sentido horario.", keywords: ["rotate clockwise"] },
            { id: "p04-rot-90ccw", name: "Rotar 90° Antihorario", unit: "Modelo → Rotar", desc: "Gira tablero y contenido 90° en sentido antihorario.", keywords: ["rotate counter-clockwise"] },
            { id: "p04-rot-180", name: "Rotar 180°", unit: "Modelo → Rotar", desc: "Gira todo el modelo 180°.", keywords: ["rotate 180"] },
            { id: "p04-crop", name: "Recortar Modelo", unit: "Menú Modelo", desc: "Recorta el tablero y la malla 3D al contorno cerrado seleccionado.", keywords: ["crop model"] },
            { id: "p04-invert-z", name: "Invertir Modelo Z", unit: "Menú Modelo", desc: "Invierte cotas Z (camafeo a molde hueco) con Deshacer.", keywords: ["invert model z"] }
          ]
        }
      ]
    },
    {
      id: "p05-material-setup",
      title: "Configuración del Material (Espesor Z y Alturas)",
      lead: "Cada control dentro de Trayectorias → Configuración del Material... (Atajo: Z).",
      meta: { menu: "Trayectorias → Configuración del Material...", shortcut: "Z", dock: "MaterialSetupDialog" },
      sections: [
        {
          id: "p05-mat-params",
          title: "Espesor, Cero Z y Alturas de Seguridad",
          keywords: ["espesor", "z cero", "parte superior", "mesa", "top offset", "bottom offset", "safe z", "home z"],
          params: [
            { id: "p05-thickness", name: "Espesor del Material (d)", unit: "mm / in", desc: "Grosor físico real de la pieza fijada en la mesa.", keywords: ["material thickness"] },
            { id: "p05-zzero-top", name: "Parte Superior del Material (Z = 0 Arriba)", unit: "Botón Radio", desc: "Fija Z=0 en la cara superior; cortes bajan en Z negativo.", keywords: ["top of material", "z zero"] },
            { id: "p05-zzero-bot", name: "Base del Material (Z = 0 en Mesa / Mártir)", unit: "Botón Radio", desc: "Fija Z=0 en el mártir protegiendo la mesa en recortes pasantes.", keywords: ["machine bed", "spoilboard"] },
            { id: "p05-top-offset", name: "Posición del Modelo: Margen Superior (Top Offset)", unit: "mm / in", desc: "Material por encima del pico más alto del relieve 3D.", keywords: ["top offset"] },
            { id: "p05-bot-offset", name: "Posición del Modelo: Margen Inferior (Bottom Offset)", unit: "mm / in", desc: "Base sólida restante debajo del punto más bajo hasta la mesa.", keywords: ["bottom offset"] },
            { id: "p05-safe-z", name: "Z Seguro (Safe Z)", unit: "mm / in", desc: "Altura libre sobre bridas y mordazas para desplazamientos rápidos G0.", keywords: ["safe z"] },
            { id: "p05-home-x", name: "Home X", unit: "mm / in", desc: "Coordenada X de estacionamiento.", keywords: ["home x"] },
            { id: "p05-home-y", name: "Home Y", unit: "mm / in", desc: "Coordenada Y de estacionamiento.", keywords: ["home y"] },
            { id: "p05-home-z", name: "Home Z", unit: "mm / in", desc: "Cota Z de estacionamiento (debe ser ≥ Safe Z).", keywords: ["home z"] }
          ]
        }
      ]
    },
    {
      id: "p06-layers",
      title: "Capas de Vectores, Relieve y Bitmap",
      lead: "Cada control individual en los tres paneles derechos de capas.",
      meta: { menu: "Ventana → Capas de Vectores/Relieve/Bitmap", shortcut: "—", dock: "Pestañas Derechas" },
      sections: [
        {
          id: "p06-vec-rel",
          title: "Controles de Capas de Vectores y Relieve",
          keywords: ["capas de vectores", "capas de relieve", "sumar", "fusionar alto", "restar", "fusionar bajo", "reemplazar"],
          params: [
            { id: "p06-vl-vis", name: "Visibilidad Vectorial (Vis)", unit: "Col 0 Ojo", desc: "Muestra u oculta todos los vectores de la capa.", keywords: ["visibility", "vector layer"] },
            { id: "p06-vl-lock", name: "Bloqueo de Capa (Lock)", unit: "Col 1 Candado", desc: "Impide editar o seleccionar vectores en capas bloqueadas.", keywords: ["lock"] },
            { id: "p06-vl-color", name: "Color y Ordenación", unit: "Col 2 / Col 3", desc: "Asigna color de trazo 2D y ordena A–Z / Z–A.", keywords: ["color", "sort"] },
            { id: "p06-rl-add", name: "Combinar Relieve: Sumar (+)", unit: "ReliefLayersDock", desc: "Suma alturas Z sobre las capas inferiores.", keywords: ["add", "relief combine"] },
            { id: "p06-rl-high", name: "Combinar Relieve: Fusionar Alto", unit: "ReliefLayersDock", desc: "Conserva la mayor altura Z píxel a píxel.", keywords: ["merge high"] },
            { id: "p06-rl-sub", name: "Combinar Relieve: Restar (-)", unit: "ReliefLayersDock", desc: "Resta alturas formando bajorrelieves.", keywords: ["subtract"] },
            { id: "p06-rl-low", name: "Combinar Relieve: Fusionar Bajo", unit: "ReliefLayersDock", desc: "Conserva la cota Z más baja píxel a píxel.", keywords: ["merge low"] },
            { id: "p06-rl-rep", name: "Combinar Relieve: Reemplazar", unit: "ReliefLayersDock", desc: "Sobrescribe capas inferiores donde existan datos no nulos.", keywords: ["replace"] }
          ]
        },
        {
          id: "p06-bmp-dock",
          title: "Controles de Capas de Bitmap",
          keywords: ["bitmap", "contraste", "opacidad", "x y ref", "centro", "esquina", "rot", "pivote", "1:1 dpi"],
          params: [
            { id: "p06-bl-contrast", name: "Contraste (Aclarado)", unit: "0 – 100 %", desc: "Aclara colores hacia blanco para facilitar el calco.", keywords: ["contrast"] },
            { id: "p06-bl-opacity", name: "Opacidad (Alfa)", unit: "0 – 100 %", desc: "Controla la transparencia del bitmap.", keywords: ["opacity"] },
            { id: "p06-bl-xyref", name: "Ref X, Y (Centro | Esquina)", unit: "Selector", desc: "Fija el centro (predeterminado) o la esquina al editar X/Y/W/H.", keywords: ["x y ref", "center", "corner"] },
            { id: "p06-bl-rot", name: "Rot (°), Paso y Restablecer Pivote", unit: "° + Botón", desc: "Gira numéricamente por incrementos o con pivote cian al desbloquear.", keywords: ["rot", "reset pivot"] },
            { id: "p06-bl-dpi", name: "1:1 DPI / Definir DPI... / Ajustar Modelo", unit: "3 Botones", desc: "Restaura tamaño físico de escáner, asigna DPI o encuadra en el tablero.", keywords: ["1:1 dpi", "set dpi", "fit model"] }
          ]
        }
      ]
    }
  ]
});
