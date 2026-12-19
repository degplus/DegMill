registerDegMillManualModule("es", {
  id: "mod-4-relief",
  num: "04",
  title: "Bitmap y Modelado 3D de Relieve",
  pages: [
    {
      id: "p14-bitmap-vectorize",
      title: "Importación Bitmap y Vectorizar Imagen",
      lead: "Cada modo de escala, umbral Otsu, paleta cromática, filtro de motas, suavizado y esquinas.",
      meta: { menu: "Bitmap → Importar Imagen / Vectorizar", shortcut: "—", dock: "BitmapImportDialog y Panel" },
      sections: [
        {
          id: "p14-bmp-imp",
          title: "Controles de Importación de Bitmap",
          keywords: ["tamano fisico original", "ajustar al modelo", "dpi personalizado", "centrar bitmap"],
          params: [
            { id: "p14-bi-1to1", name: "Tamaño Físico Original (1:1 Escáner)", unit: "Botón Radio", desc: "Respeta el tamaño físico según los metadatos DPI del archivo.", keywords: ["1:1 scanner"] },
            { id: "p14-bi-fit", name: "Ajustar a Límites del Modelo (Proporcional)", unit: "Botón Radio", desc: "Escala proporcionalmente para encajar en el tablero.", keywords: ["fit to model bounds"] },
            { id: "p14-bi-cdpi", name: "Anular DPI Personalizado", unit: "Radio + DPI", desc: "Permite indicar explícitamente los DPI.", keywords: ["custom dpi"] },
            { id: "p14-bi-cen", name: "Centrar bitmap importado en el modelo", unit: "Casilla", desc: "Coloca la imagen centrada en el modelo.", keywords: ["center imported bitmap"] }
          ]
        },
        {
          id: "p14-vectorize",
          title: "Parámetros Individuales de Vectorizar Bitmap",
          keywords: ["origen", "otsu", "umbral", "threshold", "reducir colores", "speckle", "ruido", "suavizar", "esquinas"],
          params: [
            { id: "p14-vz-src", name: "Origen (Source)", unit: "Capa Activa / Todas Visibles Combinadas", desc: "Traza la capa activa o fusiona capas visibles.", keywords: ["active bitmap layer"] },
            { id: "p14-vz-otsu", name: "Umbral Automático (Otsu)", unit: "Casilla", desc: "Calcula automáticamente el corte B/N óptimo por histograma.", keywords: ["otsu"] },
            { id: "p14-vz-thresh", name: "Umbral (Threshold)", unit: "0 – 255", desc: "Corte manual de grises con Otsu desactivado.", keywords: ["threshold"] },
            { id: "p14-vz-colors", name: "Reducir Colores (Paleta)", unit: "2 – 16 Muestras", desc: "Cuantiza imágenes en color a 2–16 tonos seleccionables.", keywords: ["reduce colors", "colors"] },
            { id: "p14-vz-speckle", name: "Filtro de Ruido (Speckle)", unit: "0 – 100 px", desc: "Descarta motas menores al área indicada en píxeles.", keywords: ["speckle"] },
            { id: "p14-vz-smooth", name: "Suavidad (Smooth)", unit: "0,00 – 1,00", desc: "Peso de suavizado Bézier en contornos curvos.", keywords: ["smooth"] },
            { id: "p14-vz-corners", name: "Esquinas (Corners)", unit: "0,00 – 1,33", desc: "Sensibilidad de detección de vértices agudos.", keywords: ["corners"] }
          ]
        }
      ]
    },
    {
      id: "p15-relief-image-edit",
      title: "Imagen a Relieve y Edición de Relieve 3D",
      lead: "Cada deslizador y casilla de Imagen a Relieve, Suavizar, Escalar Z, Desfase, Poner a Cero y Transformar.",
      meta: { menu: "Bitmap → Imagen a Relieve / Relieve → Editar", shortcut: "Shift+Del (Reiniciar)", dock: "Configuración de Herramienta" },
      sections: [
        {
          id: "p15-rel-img",
          title: "Controles Individuales de Imagen a Relieve",
          keywords: ["canal", "luminancia", "z maximo", "z base", "gamma", "presuavizado", "bajorrelieve", "invertir profundidad", "cero fondo"],
          params: [
            { id: "p15-ri-src", name: "Origen y Canal", unit: "Luminancia / R / G / B / Alfa", desc: "Canal de imagen empleado para generar elevaciones Z.", keywords: ["luminance", "channel"] },
            { id: "p15-ri-maxz", name: "Z Máximo (Max Z)", unit: "mm / in", desc: "Altura máxima del relieve para píxeles claros.", keywords: ["max z"] },
            { id: "p15-ri-basez", name: "Z Base (Base Z)", unit: "mm / in", desc: "Zócalo base plano añadido bajo el relieve.", keywords: ["base z"] },
            { id: "p15-ri-gamma", name: "Gamma", unit: "0,20 – 3,00", desc: "Curva tonal de tonos medios y volumen.", keywords: ["gamma"] },
            { id: "p15-ri-presm", name: "Presuavizado (Pre-Smooth)", unit: "0,0 – 5,0 px", desc: "Desenfoque previo para eliminar escalones de compresión JPG.", keywords: ["pre-smooth"] },
            { id: "p15-ri-bas", name: "Bajorrelieve (Bas-Relief)", unit: "0 – 100 %", desc: "Comprime rango macro conservando detalles finos tipo medalla.", keywords: ["bas-relief"] },
            { id: "p15-ri-inv", name: "Invertir Profundidad (Oscuro Alto)", unit: "Casilla", desc: "Eleva trazos oscuros y hunde tonos claros.", keywords: ["invert depth"] },
            { id: "p15-ri-zbg", name: "Poner a Cero Fondo Puro + Umbral %", unit: "Casilla + 0–30%", desc: "Fuerza a Z=0 fondos planos evitando rugosidad.", keywords: ["zero pure background"] }
          ]
        },
        {
          id: "p15-rel-edit",
          title: "Suavizar, Escalar Z, Desfase, Cero y Transformar Relieve",
          keywords: ["radio", "pasadas", "edge guard", "feather edge", "factor escala", "altura objetivo", "solo z vertical", "poner a cero"],
          params: [
            { id: "p15-sm-rad", name: "Suavizar: Radio / Pasadas / Protección Bordes (Edge Guard) / Difuminado", unit: "0,2–15 mm / 1–10 / 0–100% / mm", desc: "Suaviza ruido protegiendo crestas (Edge Guard %) y bordes de máscara.", keywords: ["edge guard", "feather edge"] },
            { id: "p15-sc-fac", name: "Escalar Relieve: Factor de Escala", unit: "0,001 – 100,0 x", desc: "Multiplica alturas Z de la capa activa con vista previa en vivo.", keywords: ["scale factor"] },
            { id: "p15-sc-tgt", name: "Escalar Relieve: Altura Objetivo (Target Height) y Recortar Vectores", unit: "mm + Casilla", desc: "Escala proporcionalmente hasta alcanzar el pico máximo exacto.", keywords: ["target height"] },
            { id: "p15-of-val", name: "Desfase de Relieve (Cáscara 3D) + Solo Desplazamiento Z Vertical", unit: "±mm + Casilla", desc: "Dilata (+) o erosiona (-) normales 3D o exclusivamente en Z.", keywords: ["vertical z shift"] },
            { id: "p15-ze-inout", name: "Poner a Cero Interior / Exterior de Vector(es) + Feather Edge", unit: "mm Transición", desc: "Borra alturas dentro o fuera de contornos cerrados con difuminado.", keywords: ["zero inside", "zero outside"] },
            { id: "p15-tr-rel", name: "Transformar Relieve: W/H/Z, Aspecto, Origen, dX/dY, Ángulo, Combinar", unit: "Capa Activa", desc: "Escala, mueve, rota y fusiona el relieve en 5 modos.", keywords: ["transform relief", "z range"] }
          ]
        }
      ]
    },
    {
      id: "p16-shape-editor",
      title: "Editor de Formas (F12)",
      lead: "Cada perfil paramétrico, ángulo, altura límite y modo de combinación del Editor de Formas.",
      meta: { menu: "Relieve → Crear → Editor de Formas...", shortcut: "F12", dock: "Configuración de Herramienta" },
      sections: [
        {
          id: "p16-params",
          title: "Parámetros Individuales del Editor de Formas",
          keywords: ["editor de formas", "f12", "cupula", "piramide", "cono", "plano", "angulo", "altura cono", "altura inicial", "draft angle", "radio automatico", "apice", "limit height", "combinar"],
          params: [
            { id: "p16-prof", name: "Perfil de Forma", unit: "Cúpula / Pirámide / Cono / Plano", desc: "Cúpula genera curvatura suave; Pirámide y Cono pendientes rectas; Plano eleva paredes verticales.", keywords: ["dome", "pyramid", "cone", "flat"] },
            { id: "p16-ang", name: "Ángulo", unit: "0,1 – 89,9°", desc: "Ángulo de ataque en bordes para Cúpula y Pirámide.", keywords: ["shape angle"] },
            { id: "p16-coneh", name: "Altura de Cono (Cone Height)", unit: "0,1 – 100,0 mm", desc: "Altura del ápice en perfil Cono.", keywords: ["cone height"] },
            { id: "p16-starth", name: "Altura Inicial (Start Height)", unit: "-50,0 – 100,0 mm", desc: "Zócalo vertical añadido bajo el contorno.", keywords: ["start height"] },
            { id: "p16-draft", name: "Ángulo de Desmoldeo (Draft Angle)", unit: "0,0 – 45,0°", desc: "Inclinación cónica sobre las paredes de Altura Inicial.", keywords: ["draft angle"] },
            { id: "p16-autorad", name: "Radio Automático y Ápice Automático", unit: "Casillas", desc: "Calcula radio y ápice geométrico automáticamente o habilita coordenadas manuales.", keywords: ["auto radius", "auto apex"] },
            { id: "p16-limh", name: "Modo Límite y Altura Límite (Limit Height)", unit: "Sin Límite / Limitar / Escalar", desc: "Aplana techos excedentes o reescala el pico hasta el límite.", keywords: ["limit height"] },
            { id: "p16-comb", name: "Modo de Combinación (6 Modos)", unit: "Sumar / Restar / Fusionar Alto / Fusionar Bajo / Multiplicar / Reemplazar", desc: "Mezcla la forma sobre la capa de relieve activa.", keywords: ["combine mode", "merge high", "multiply"] }
          ]
        }
      ]
    },
    {
      id: "p17-extrude-tworail",
      title: "Extruir Relieve y Barrido por Dos Rieles",
      lead: "Cada control de rieles guía, costura cerrada, perfiles transversales, escala y fusión.",
      meta: { menu: "Relieve → Crear → Extruir / Barrido Dos Rieles", shortcut: "—", dock: "Configuración de Herramienta" },
      sections: [
        {
          id: "p17-extrude",
          title: "Parámetros Individuales de Extruir Relieve",
          keywords: ["extruir", "vector guia", "perfil transversal", "reflejar medio perfil", "escala altura", "desfase z base"],
          params: [
            { id: "p17-ex-drive", name: "Vector Guía (Drive) y Perfil Transversal", unit: "Ranuras + Invertir", desc: "Barre la sección abierta por el trayecto elegido (admite Invertir Sentido).", keywords: ["drive vector"] },
            { id: "p17-ex-mir", name: "Reflejar Medio Perfil (Simétrico)", unit: "Casilla", desc: "Completa simétricamente un medio perfil sobre el eje.", keywords: ["mirror half-profile"] },
            { id: "p17-ex-sc", name: "Escala de Altura (Height Scale)", unit: "0,10 – 5,00 x", desc: "Multiplica elevación Z extruida.", keywords: ["height scale"] },
            { id: "p17-ex-zoff", name: "Desfase Z Base", unit: "-50,0 – 100,0 mm", desc: "Desplaza verticalmente la extrusión antes de combinar.", keywords: ["base z offset"] }
          ]
        },
        {
          id: "p17-tworail",
          title: "Parámetros Individuales de Barrido por Dos Rieles",
          keywords: ["dos rieles", "intercambiar rieles", "autoalinear costura cerrada", "seam shift", "pos", "entre tramos", "mezcla suave"],
          params: [
            { id: "p17-2r-r12", name: "Rieles Guía 1 y 2 (Invertir / Intercambiar Rieles 1 ↔ 2)", unit: "2 Ranuras", desc: "Define guías; Invertir corrige sentido e Intercambiar permuta Riel 1 y 2.", keywords: ["swap rails"] },
            { id: "p17-2r-seam", name: "Autoalinear Costura Cerrada", unit: "Casilla", desc: "Alinea automáticamente inicios en bucles cerrados evitando torsión.", keywords: ["auto-align closed seam"] },
            { id: "p17-2r-shift", name: "Desplazamiento de Costura (Seam Shift)", unit: "-50,0 – 50,0 %", desc: "Ajusta manualmente fase porcentual de unión cerrada.", keywords: ["seam shift"] },
            { id: "p17-2r-sec", name: "Perfiles Transversales (+ Pos %)", unit: "Lista Multisección", desc: "Coloca una o varias secciones en posiciones 0–100% del recorrido.", keywords: ["cross section profiles"] },
            { id: "p17-2r-span", name: "Barrer Entre Tramos (Nodo a Nodo)", unit: "Casilla", desc: "Sincroniza el barrido estrictamente con los índices de nodo.", keywords: ["sweep between spans"] },
            { id: "p17-2r-cos", name: "Mezcla Suave de Secciones (Coseno)", unit: "Casilla", desc: "Transición cossenoidal fluida entre secciones sucesivas.", keywords: ["smooth section blend"] },
            { id: "p17-2r-hs", name: "Escala de Altura y Modo de Combinación", unit: "0,10–5,00x + 5 Modos", desc: "Escala altura y define fusión en capa activa.", keywords: ["two-rail height scale"] }
          ]
        }
      ]
    },
    {
      id: "p18-spin-weave-texture",
      title: "Girar/Tornear, Entrelazado, Textura y Repujado",
      lead: "Cada ángulo de revolución, holgura de cruce, paso de textura y compresión Emboss.",
      meta: { menu: "Relieve → Crear / Editar → Girar / Entrelazado / Textura / Repujado", shortcut: "—", dock: "Configuración de Herramienta" },
      sections: [
        {
          id: "p18-spin-weave",
          title: "Controles de Girar/Tornear y Entrelazado",
          keywords: ["girar", "tornear", "reflejar mitad", "angulo inicial", "barrido", "escala z", "desfase z", "entrelazado", "ancho cinta", "holgura cruce"],
          params: [
            { id: "p18-sp-half", name: "Girar/Tornear: Reflejar Medio Perfil", unit: "Casilla", desc: "Genera formas torneadas simétricas desde medio perfil.", keywords: ["mirror half-profile"] },
            { id: "p18-sp-ang", name: "Girar/Tornear: Ángulo Inicial y Ángulo de Barrido", unit: "0–360° / 1–360°", desc: "Revoluciona sectores parciales o giros completos 360°.", keywords: ["start angle", "sweep angle"] },
            { id: "p18-sp-z", name: "Girar/Tornear: Escala Z y Desfase Z", unit: "0,10–5,00x / ±mm", desc: "Escala o desplaza altura revolucionada.", keywords: ["z scale", "z offset"] },
            { id: "p18-wv-wh", name: "Entrelazado: Ancho y Altura de Cinta", unit: "0,5–50 / 0,1–30 mm", desc: "Anchura transversal y altura de cada cinta.", keywords: ["ribbon width", "ribbon height"] },
            { id: "p18-wv-gap", name: "Entrelazado: Holgura de Cruce y Desfase Z", unit: "0–20 mm / ±mm", desc: "Holgura vertical automática al cruzarse cintas por arriba y abajo.", keywords: ["crossing gap"] }
          ]
        },
        {
          id: "p18-tex-emb",
          title: "Controles de Textura y Repujado (Emboss)",
          keywords: ["textura", "recortar vectores", "hoyuelos concavos", "paso x", "paso y", "amplitud", "angulo", "emboss"],
          params: [
            { id: "p18-tx-clip", name: "Textura: Recortar a Vectores Cerrados Seleccionados", unit: "Casilla", desc: "Aplica texturas procedurales solo dentro de los vectores elegidos.", keywords: ["clip to selected"] },
            { id: "p18-tx-dimp", name: "Textura: Hoyuelos Cóncavos (Stipple)", unit: "Casilla", desc: "Invierte cúpulas creando acabado martillado cóncavo.", keywords: ["concave dimples", "stipple"] },
            { id: "p18-tx-pitch", name: "Textura: Paso X (Pitch X) y Paso Y (Pitch Y)", unit: "0,5 – 50,0 mm", desc: "Espaciado periódico en ejes X e Y.", keywords: ["pitch x", "pitch y"] },
            { id: "p18-tx-amp", name: "Textura: Amplitud, Ángulo y Desfase Z", unit: "0,05–20 mm / ±180°", desc: "Amplitud vertical, giro del patrón y altura base.", keywords: ["amplitude", "texture angle"] },
            { id: "p18-em-tgt", name: "Repujado (Emboss): Altura Objetivo y Recorte Vectorial", unit: "mm + Casilla", desc: "Comprime macro-alturas manteniendo nítidos los detalles finos.", keywords: ["emboss", "target height"] }
          ]
        }
      ]
    },
    {
      id: "p19-sculpting",
      title: "Pinceles Interactivos de Escultura 3D",
      lead: "Cada pincel, curva de atenuación, radio, fuerza, radio de filtro, Z negativo y visualización.",
      meta: { menu: "Relieve → Esculpir → ...", shortcut: "[ / ] (Radio)", dock: "Configuración de Herramienta y 3D" },
      sections: [
        {
          id: "p19-params",
          title: "Parámetros Individuales de Escultura 3D",
          keywords: ["suavizar", "depositar", "tallar", "difuminar", "borrador", "falloff", "hermite", "radio", "fuerza", "tasa maxima", "filter radius", "espaciado", "z negativo", "baseline", "sculpt display"],
          params: [
            { id: "p19-mode-sm", name: "Pincel: Suavizar (Smooth)", unit: "Botón Pincel", desc: "Alisa crestas bruscas y uniones de malla.", keywords: ["smooth brush"] },
            { id: "p19-mode-dep", name: "Pincel: Depositar (Deposit)", unit: "Botón Pincel", desc: "Añade volumen suavemente hacia arriba.", keywords: ["deposit brush"] },
            { id: "p19-mode-carve", name: "Pincel: Tallar (Carve)", unit: "Botón Pincel", desc: "Rebaja material hacia abajo siguiendo el trazo.", keywords: ["carve brush"] },
            { id: "p19-mode-smudge", name: "Pincel: Difuminar / Arrastrar (Smudge)", unit: "Botón Pincel", desc: "Empuja lateralmente el relieve en dirección del ratón.", keywords: ["smudge brush"] },
            { id: "p19-mode-erase", name: "Pincel: Borrador (Eraser)", unit: "Botón Pincel", desc: "Restaura progresivamente hacia la línea base guardada.", keywords: ["eraser brush"] },
            { id: "p19-falloff", name: "Curva de Atenuación (Falloff Curve)", unit: "Hermite / Coseno / Esférica / Lineal / Gaussiana / Plana", desc: "Perfil de caída mostrado en vivo en el cursor doble 3D (#D97724 exterior, #38BDF8 núcleo).", keywords: ["falloff curve", "hermite", "gaussian"] },
            { id: "p19-radius", name: "Radio (Radius)", unit: "0,5–9999 mm ([ / ] o Shift+Rueda)", desc: "Diámetro del pincel ajustable en directo con [ y ].", keywords: ["brush radius", "[", "]"] },
            { id: "p19-strength", name: "Fuerza (Strength)", unit: "1 – 100 %", desc: "Intensidad aplicada por pasada.", keywords: ["strength"] },
            { id: "p19-maxrate", name: "Tasa Máxima (Max Rate)", unit: "0,05 – 9999 mm", desc: "Tope máximo acumulado por trazo continuo.", keywords: ["max rate"] },
            { id: "p19-filter", name: "Radio de Filtro / Filter Radius (Solo Smooth)", unit: "0,5 – 9999 mm", desc: "Ancho de suavizado espacial; deshabilitado en otros pinceles.", keywords: ["filter radius"] },
            { id: "p19-spacing", name: "Espaciado del Trazo (Stroke Spacing)", unit: "5 – 50 %", desc: "Distancia en % del radio entre aplicaciones sucesivas.", keywords: ["stroke spacing"] },
            { id: "p19-negz", name: "Permitir Z Negativo (Bajo Plano Cero)", unit: "Casilla", desc: "Permite esculpir por debajo de Z=0; desmarcado limita a Z=0.", keywords: ["allow negative z"] },
            { id: "p19-clipmask", name: "Recortar por Vectores y Reiniciar Baseline", unit: "Casilla + Botón", desc: "Limita escultura a contornos cerrados o guarda línea base del Borrador.", keywords: ["reset baseline", "clip mask"] },
            { id: "p19-disp", name: "Material 3D y Visualización de Escultura (Sculpt Display)", unit: "Nativa 1:1 / 1024px / 512px", desc: "Elige densidad visual preservando cálculos 1:1 exactos.", keywords: ["sculpt display"] }
          ]
        }
      ]
    },
    {
      id: "p20-paste-3d",
      title: "Pegar / Importar Modelo 3D (STL/OBJ/IGES/STEP)",
      lead: "Cada control de posición, rotación, reflejo, conversión de metros, escala y fusión en Pegar Modelo 3D.",
      meta: { menu: "Relieve → Importar → Modelo 3D...", shortcut: "—", dock: "Paste3DModelDialog" },
      sections: [
        {
          id: "p20-params",
          title: "Controles Individuales de Pegar Modelo 3D",
          keywords: ["posicion", "centrar", "rotar", "tumbar en cama", "reflejar", "metros a mm", "ajustar al material", "enlazar", "modo combinacion"],
          params: [
            { id: "p20-pos-xyz", name: "Posición X / Y / Z y Centrar", unit: "mm + Botón", desc: "Coloca ancla en X/Y y sube/baja el plano de corte Z.", keywords: ["position z", "center"] },
            { id: "p20-rot-xyz", name: "Rotar X / Y / Z y Reflejar X / Y / Z", unit: "° + Casillas", desc: "Orienta por los 3 ejes o refleja en espejo.", keywords: ["rotate", "mirror"] },
            { id: "p20-orient-flat", name: "Tumbar en Cama (Orient Flat)", unit: "Botón", desc: "Apoya la cara plana mayor nivelada sobre Z=0.", keywords: ["orient flat"] },
            { id: "p20-unit-conv", name: "Metros → mm (×1000) y Ajustar al Material", unit: "Botones", desc: "Corrige mallas en metros (×1000) o adapta dimensiones al tablero.", keywords: ["meters to mm", "fit to material"] },
            { id: "p20-scale-xyz", name: "Tamaño y Escala X / Y / Z + Enlazar X/Y/Z", unit: "mm / Factor + Enlaces", desc: "Bloquea escala uniforme o ajusta Z independiente.", keywords: ["link z", "scale"] },
            { id: "p20-comb-mode", name: "Modo de Combinación", unit: "Fusionar Alto / Sumar / Reemplazar / Fusionar Bajo", desc: "Proyecta la malla sobre la capa activa.", keywords: ["combine mode", "merge high"] }
          ]
        }
      ]
    }
  ]
});
